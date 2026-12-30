#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "game/host.h"

namespace totoyo {

// Gets one address from the web. from: the first byte that is wanted, 0 for all. begin hears the status and the
// header Content-Range before the first data; if it says false nothing more is read. data gets the pieces; it says
// false to end early. stop turns true when nobody wants the answer any more. True if everything arrived.
struct WebRequest {
    std::string url;
    int64_t from = 0;
    std::function<bool(int code, const std::string& range)> begin;
    std::function<bool(const char* bytes, std::size_t size)> data;
};
using WebGet = std::function<bool(const WebRequest& request, const std::atomic<bool>& stop)>;

// Keeps the skins, maps and pictures of the game up to date without a new version of the app. It does the same as
// ContentDownloader.kt on Android: a small list names every file with its size and SHA-256, only files that are
// not here yet are downloaded, a download goes on where it stopped, and the new list is used only after every file
// was checked. It works with files of the C++ library only, so it is tested on a computer.
class ContentStore {
public:
    // needed: files without which the game cannot start. A list without them is not used.
    ContentStore(std::string folder, std::string url, std::set<std::string> needed, WebGet get);
    ~ContentStore();
    ContentStore(const ContentStore&) = delete;
    ContentStore& operator=(const ContentStore&) = delete;

    // Shows what is here, then asks the server for news. Call it once at the start.
    void refresh();
    // Downloads the newest update, or looks for one if none is known.
    void start() { run(true); }
    // Looks for something new without downloading it. A running download is not disturbed.
    void look();
    void pause();
    DownloadStatus status() const;
    // Waits until nothing is done any more, for tests.
    void finish();

private:
    struct Item {
        std::string sum;
        int64_t size = 0;
        bool operator==(const Item& other) const { return sum == other.sum && size == other.size; }
    };
    struct Listing {
        std::string text;
        int revision = 0;
        std::vector<Item> items;
        std::set<std::string> names;
        int64_t total() const;
    };
    struct Job {
        explicit Job(bool wantsAll) : download(wantsAll) {}
        const bool download;
        std::atomic<bool> stop{false};
        std::atomic<bool> done{false};
        std::thread thread;
        std::unique_ptr<Listing> known;
        std::vector<Item> missing;
        int64_t total = 0;
    };

    static std::unique_ptr<Listing> parse(const std::string& text);
    std::unique_ptr<Listing> read(const std::string& path) const;
    std::unique_ptr<Listing> installed() const;
    bool complete(const Listing& list) const;
    std::string ready(const Item& item) const { return folder_ + "/" + item.sum + ".bin"; }
    std::string part(const Item& item) const { return folder_ + "/" + item.sum + ".part"; }
    bool isThere(const Item& item) const;

    void run(bool download);
    void work(Job& job);
    void lookFor(Job& job);
    std::string fetchText(const std::string& url, const std::atomic<bool>& stop) const;
    DownloadStatus::State fetchAll(Job& job);
    bool fetch(Job& job, const Item& item);
    DownloadStatus::State install(const Job& job);
    int64_t done(const Job& job) const;
    void tell(const Job& job, DownloadStatus::State state);
    void tellInstalled();
    void set(DownloadStatus::State state, int64_t done, int64_t total, int revision);
    void cleanUp(const std::vector<const Listing*>& used) const;

    const std::string folder_;
    const std::string url_;
    const std::set<std::string> needed_;
    const WebGet get_;
    mutable std::mutex statusLock_;
    DownloadStatus status_;
    std::mutex jobLock_;
    std::shared_ptr<Job> job_;
};

}  // namespace totoyo
