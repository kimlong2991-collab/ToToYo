#include "platform/content_store.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>
#include <utility>

#include "core/sha256.h"

namespace totoyo {
namespace {

namespace fs = std::filesystem;
using State = DownloadStatus::State;

// The same limits as in game/content.cpp and ContentDownloader.kt.
constexpr std::size_t kMostFiles = 400;
constexpr int64_t kLargestFile = 64LL * 1024 * 1024;
constexpr std::size_t kLongestList = 256 * 1024;
constexpr int64_t kSpareBytes = 20LL * 1024 * 1024;
constexpr auto kRetry = std::chrono::milliseconds(1000);

int64_t sizeOf(const std::string& path) {
    std::error_code error;
    const auto size = fs::file_size(path, error);
    return error ? 0 : static_cast<int64_t>(size);
}

bool isSum(const std::string& text) {
    return text.size() == 64 && std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// -1 if it is no number.
int64_t numberOf(const std::string& text) {
    if (text.empty() || text.size() > 15 || !std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        return -1;
    }
    return std::strtoll(text.c_str(), nullptr, 10);
}

std::string sumOf(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    Sha256 sum;
    std::vector<char> buffer(64 * 1024);
    while (file.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || file.gcount() > 0) {
        sum.add(buffer.data(), static_cast<std::size_t>(file.gcount()));
    }
    return sum.text();
}

bool writeFile(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
    file.close();
    return !file.fail();
}

// One step, so there is never half a file. It takes the place of an older one.
bool move(const std::string& from, const std::string& to) {
    std::error_code error;
    fs::rename(from, to, error);
    return !error;
}

void remove(const std::string& path) {
    std::error_code error;
    fs::remove(path, error);
}

}  // namespace

int64_t ContentStore::Listing::total() const {
    int64_t all = 0;
    for (const Item& item : items) {
        all += item.size;
    }
    return all;
}

ContentStore::ContentStore(std::string folder, std::string url, std::set<std::string> needed, WebGet get)
    : folder_(std::move(folder)), url_(std::move(url)), needed_(std::move(needed)), get_(std::move(get)) {}

ContentStore::~ContentStore() {
    pause();
    finish();
}

void ContentStore::finish() {
    std::shared_ptr<Job> job;
    {
        const std::lock_guard<std::mutex> guard(jobLock_);
        job = std::exchange(job_, nullptr);
    }
    if (job && job->thread.joinable()) {
        job->thread.join();
    }
}

void ContentStore::refresh() {
    const auto list = installed();
    if (list && complete(*list)) {
        set(State::kReady, list->total(), list->total(), list->revision);
    } else {
        set(State::kIdle, 0, 0, 0);
    }
    run(false);
}

void ContentStore::look() {
    {
        const std::lock_guard<std::mutex> guard(jobLock_);
        if (job_ && !job_->done) {
            return;
        }
    }
    run(false);
}

void ContentStore::pause() {
    const std::lock_guard<std::mutex> guard(jobLock_);
    if (job_) {
        job_->stop = true;
    }
}

DownloadStatus ContentStore::status() const {
    const std::lock_guard<std::mutex> guard(statusLock_);
    return status_;
}

void ContentStore::set(State state, int64_t done, int64_t total, int revision) {
    const std::lock_guard<std::mutex> guard(statusLock_);
    status_ = {state, done, total, revision};
}

void ContentStore::run(bool download) {
    const std::lock_guard<std::mutex> guard(jobLock_);
    if (job_ && !job_->done && !job_->stop && job_->download == download) {
        return;
    }
    // The last one must end first, because both write to the same files. Its own thread waits for that, not the game.
    std::shared_ptr<Job> before = std::move(job_);
    if (before && !before->done && before->download != download) {
        // Looking is over soon. A download that nobody stopped is not ended by it.
        if (!download) {
            job_ = std::move(before);
            return;
        }
    }
    job_ = std::make_shared<Job>(download);
    Job* job = job_.get();
    job->thread = std::thread([this, job, before] {
        if (before && before->thread.joinable()) {
            before->thread.join();
        }
        work(*job);
        job->done = true;
    });
}

std::unique_ptr<ContentStore::Listing> ContentStore::parse(const std::string& text) {
    std::istringstream lines(text);
    auto list = std::make_unique<Listing>();
    list->text = text;
    bool first = true;
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (first) {
            if (line != "totoyo-content=1") {
                return nullptr;
            }
            first = false;
        } else if (line.rfind("revision=", 0) == 0) {
            const int64_t number = numberOf(line.substr(9));
            if (number < 1 || number > 2000000000) {
                return nullptr;
            }
            list->revision = static_cast<int>(number);
        } else if (line.rfind("file=", 0) == 0) {
            const std::size_t a = line.find(' ');
            const std::size_t b = a == std::string::npos ? a : line.find(' ', a + 1);
            if (b == std::string::npos) {
                return nullptr;
            }
            Item item{line.substr(5, a - 5), numberOf(line.substr(a + 1, b - a - 1))};
            // The sum becomes a file name, so nothing else than a sum may be in it.
            if (!isSum(item.sum) || item.size < 1 || item.size > kLargestFile) {
                return nullptr;
            }
            list->names.insert(line.substr(b + 1));
            if (std::find(list->items.begin(), list->items.end(), item) == list->items.end()) {
                list->items.push_back(std::move(item));
            }
        }
    }
    return list->revision < 1 || list->items.empty() || list->items.size() > kMostFiles ? nullptr : std::move(list);
}

std::unique_ptr<ContentStore::Listing> ContentStore::read(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    return file ? parse({std::istreambuf_iterator<char>(file), {}}) : nullptr;
}

bool ContentStore::isThere(const Item& item) const { return sizeOf(ready(item)) == item.size; }

std::unique_ptr<ContentStore::Listing> ContentStore::installed() const {
    auto list = read(folder_ + "/installed.txt");
    const bool all = list && std::all_of(list->items.begin(), list->items.end(), [this](const Item& item) { return isThere(item); });
    return all ? std::move(list) : nullptr;
}

bool ContentStore::complete(const Listing& list) const {
    return std::includes(list.names.begin(), list.names.end(), needed_.begin(), needed_.end());
}

int64_t ContentStore::done(const Job& job) const {
    int64_t all = 0;
    for (const Item& item : job.missing) {
        all += isThere(item) ? item.size : std::min(sizeOf(part(item)), item.size);
    }
    return all;
}

void ContentStore::tell(const Job& job, State state) {
    if (!job.known) {
        tellInstalled();
    } else if (state == State::kReady) {
        set(State::kReady, job.known->total(), job.known->total(), job.known->revision);
    } else {
        set(job.stop && state != State::kIdle ? State::kPaused : state, done(job), job.total, job.known->revision);
    }
}

void ContentStore::tellInstalled() {
    const auto list = installed();
    if (list && complete(*list)) {
        set(State::kReady, list->total(), list->total(), list->revision);
    } else {
        set(State::kIdle, 0, 0, 0);
    }
}

void ContentStore::work(Job& job) {
    std::error_code error;
    fs::create_directories(folder_, error);
    lookFor(job);
    if (!job.known) {
        tellInstalled();
    } else if (job.download && !job.stop) {
        tell(job, fetchAll(job));
    } else if (job.missing.empty() && !job.stop) {
        // Only small changes without new files need no question.
        tell(job, install(job));
    } else {
        tell(job, done(job) > 0 ? State::kPaused : State::kIdle);
    }
}

std::string ContentStore::fetchText(const std::string& url, const std::atomic<bool>& stop) const {
    std::string text;
    WebRequest request;
    request.url = url;
    request.begin = [](int code, const std::string&) { return code == 200; };
    request.data = [&text](const char* bytes, std::size_t size) {
        text.append(bytes, size);
        return text.size() <= kLongestList;
    };
    return get_(request, stop) && text.size() <= kLongestList ? text : std::string();
}

// Finds the newest list that is not installed yet: from the server, or the one from last time.
void ContentStore::lookFor(Job& job) {
    const std::string available = folder_ + "/available.txt";
    const auto now = installed();
    auto newest = parse(fetchText(url_ + "/content-1.txt", job.stop));
    if (newest && complete(*newest)) {
        writeFile(available, newest->text);
    } else {
        newest = read(available);
        if (newest && !complete(*newest)) {
            newest.reset();
        }
    }
    if (!newest || (now && complete(*now) && newest->revision <= now->revision)) {
        cleanUp({now.get()});
        return;
    }
    for (const Item& item : newest->items) {
        if (!isThere(item)) {
            job.missing.push_back(item);
            job.total += item.size;
        }
    }
    job.known = std::move(newest);
    cleanUp({now.get(), job.known.get()});
}

// Files of older updates only take room.
void ContentStore::cleanUp(const std::vector<const Listing*>& used) const {
    std::set<std::string> keep{"installed.txt", "available.txt"};
    for (const Listing* list : used) {
        if (list != nullptr) {
            for (const Item& item : list->items) {
                keep.insert(item.sum + ".bin");
                keep.insert(item.sum + ".part");
            }
        }
    }
    std::error_code error;
    std::vector<fs::path> old;
    for (fs::directory_iterator at(folder_, error), end; !error && at != end; at.increment(error)) {
        if (keep.count(at->path().filename().string()) == 0) {
            old.push_back(at->path());
        }
    }
    for (const fs::path& path : old) {
        remove(path.string());
    }
}

State ContentStore::fetchAll(Job& job) {
    set(State::kRunning, done(job), job.total, job.known->revision);
    std::error_code error;
    const auto space = fs::space(folder_, error);
    if (!error && static_cast<int64_t>(std::min<std::uintmax_t>(space.available, 1ull << 60)) < job.total - done(job) + kSpareBytes) {
        return State::kFailed;
    }
    for (const Item& item : job.missing) {
        int triesLeft = 4;
        while (!isThere(item)) {
            const int64_t before = sizeOf(part(item));
            // A weak signal is normal on phones: it is tried again as long as it moves on.
            if (before < item.size) {
                fetch(job, item);
            }
            if (job.stop) {
                return State::kPaused;
            }
            const int64_t now = sizeOf(part(item));
            if (now >= item.size) {
                if (now == item.size && sumOf(part(item)) == item.sum && move(part(item), ready(item))) {
                    break;
                }
                remove(part(item));
                triesLeft = std::min(triesLeft, 2);
            }
            triesLeft = sizeOf(part(item)) > before ? 4 : triesLeft - 1;
            if (triesLeft <= 0) {
                return State::kFailed;
            }
            for (auto waited = std::chrono::milliseconds(0); waited < kRetry && !job.stop; waited += std::chrono::milliseconds(50)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    }
    set(State::kChecking, job.total, job.total, job.known->revision);
    return install(job);
}

bool ContentStore::fetch(Job& job, const Item& item) {
    const std::string path = part(item);
    const int64_t have = sizeOf(path);
    const int64_t others = done(job) - have;
    int64_t got = 0;
    std::ofstream file;
    WebRequest request;
    request.url = url_ + "/files/" + item.sum + ".bin";
    request.from = have;
    request.begin = [&](int code, const std::string& range) {
        if (code != 200 && code != 206) {
            return false;
        }
        // A server that cannot continue sends the whole file again.
        const bool goesOn = code == 206 && range.rfind("bytes " + std::to_string(have) + "-", 0) == 0;
        if (code == 206 && !goesOn) {
            return false;
        }
        got = goesOn ? have : 0;
        file.open(path, std::ios::binary | (goesOn ? std::ios::app : std::ios::trunc));
        return file.is_open();
    };
    bool tooLong = false;
    request.data = [&](const char* bytes, std::size_t size) {
        if (got + static_cast<int64_t>(size) > item.size) {
            tooLong = true;
            return false;
        }
        file.write(bytes, static_cast<std::streamsize>(size));
        got += static_cast<int64_t>(size);
        set(State::kRunning, others + got, job.total, job.known->revision);
        return file.good() && !job.stop;
    };
    const bool good = get_(request, job.stop);
    file.close();
    if (tooLong) {
        remove(path);
    }
    return good;
}

State ContentStore::install(const Job& job) {
    if (!std::all_of(job.known->items.begin(), job.known->items.end(), [this](const Item& item) { return isThere(item); })) {
        return State::kFailed;
    }
    const std::string next = folder_ + "/installed.new";
    return writeFile(next, job.known->text) && move(next, folder_ + "/installed.txt") ? State::kReady : State::kFailed;
}

}  // namespace totoyo
