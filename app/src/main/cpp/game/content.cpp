#include "game/content.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <sstream>

#include "core/log.h"
#include "game/catalog.h"
#include "game/finishes.h"
#include "game/lucky.h"
#include "game/rank.h"
#include "game/weapons.h"

namespace totoyo {
namespace {

constexpr std::size_t kMostFiles = 400;
constexpr uint64_t kLargestFile = 64u * 1024u * 1024u;

// Names in the lists are plain pointers. The texts behind them stay here until the app ends.
const char* keep(const std::string& text) {
    static std::set<std::string> all;
    return all.insert(text).first->c_str();
}

bool goodName(const std::string& name) {
    if (name.empty() || name.size() > 80 || name.front() == '/' || name.find("..") != std::string::npos) {
        return false;
    }
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '/';
    });
}

bool goodSum(const std::string& sum) {
    return sum.size() == 64 && std::all_of(sum.begin(), sum.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool goodId(const std::string& id) {
    return !id.empty() && id.size() <= 24 && std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); });
}

void trim(std::string* line) {
    while (!line->empty() && (line->back() == '\r' || line->back() == ' ' || line->back() == '\t')) {
        line->pop_back();
    }
}

// One [section] of the catalog.
struct Entry {
    std::string kind;
    std::map<std::string, std::string> values;

    std::string text(const char* key, std::size_t most = 40) const {
        const auto found = values.find(key);
        return found == values.end() ? std::string() : found->second.substr(0, most);
    }
    int number(const char* key, int usual, int low, int high) const {
        const std::string value = text(key);
        return value.empty() ? usual : static_cast<int>(std::clamp(std::strtol(value.c_str(), nullptr, 10), static_cast<long>(low), static_cast<long>(high)));
    }
    float real(const char* key, float usual, float low, float high) const {
        const std::string value = text(key);
        const float n = value.empty() ? usual : std::strtof(value.c_str(), nullptr);
        return n >= low && n <= high ? n : usual;
    }
    Color color(const char* key, Color usual) const {
        const std::string value = text(key);
        unsigned hex = 0;
        return value.size() == 7 && std::sscanf(value.c_str(), "#%6x", &hex) == 1 ? rgb(hex) : usual;
    }
};

// The place of a word in a list, or -1.
template <std::size_t N>
int placeOf(const std::array<const char*, N>& words, const std::string& word) {
    for (std::size_t i = 0; i < N; ++i) {
        if (word == words[i]) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool addFinish(const Entry& e, const std::function<bool(const std::string&)>& has) {
    constexpr std::array<const char*, 15> kPatterns{"none", "paint", "camo", "tiger", "scales", "carbon", "metal", "marble", "galaxy", "lava", "circuit", "petals", "ice", "picture", "code"};
    constexpr std::array<const char*, 4> kGrades{"rare", "epic", "legendary", "mythic"};
    const int pattern = placeOf(kPatterns, e.text("pattern"));
    const int grade = placeOf(kGrades, e.text("quality"));
    // The first one must stay the look from the factory.
    if (pattern < 1 || grade < 0 || e.text("id") == kFinishes[0].id) {
        return false;
    }
    Finish f{keep(e.text("id")), keep(e.text("name", 24)), static_cast<Quality>(grade), e.number("price", 500, 0, 99999), static_cast<Pattern>(pattern),
             e.color("dark", rgb(0x101010)), e.color("main", rgb(0x808080)), e.color("light", rgb(0xF0F0F0)), e.real("size", 8.0f, 0.5f, 80.0f), e.real("metal", 0.4f, 0.0f, 1.0f)};
    if (f.pattern == Pattern::kPicture) {
        const std::string file = e.text("picture");
        if (!has(file)) {
            return false;
        }
        f.picture = keep(file);
    }
    if (const std::string effect = e.text("effect"); goodId(effect) && has("effects/" + effect + ".txt")) {
        f.effect = keep(effect);
    } else if (f.pattern == Pattern::kCode) {
        return false;
    }
    f.dragon = e.number("dragon", 0, 0, 1) == 1;
    f.body = e.number("body", 0, 0, kFileBody);
    if (const std::string model = e.text("model"); !model.empty()) {
        // A weapon of its own from a file.
        if (!goodId(model) || !has("models/" + model + ".glb")) {
            return false;
        }
        f.body = kFileBody;
        f.model = keep(model);
        f.fits = 0;
        std::istringstream words(e.text("fits", 60));
        for (std::string word; words >> word;) {
            for (std::size_t i = 0; i < kSectionCount; ++i) {
                std::string name = kSectionNames[i];
                std::transform(name.begin(), name.end(), name.begin(), [](char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); });
                f.fits |= word == name || word == "all" ? 1u << i : 0u;
            }
        }
        f.fits = f.fits == 0 ? 1u : f.fits;
        float box[4] = {};
        if (std::sscanf(e.text("fire", 60).c_str(), "%f %f %f %f", &box[0], &box[1], &box[2], &box[3]) == 4 && box[0] > 0.05f && box[0] < 4.0f && box[1] > 0.02f && box[1] < 4.0f &&
            std::fabs(box[2]) < 2.0f && std::fabs(box[3]) < 2.0f && has("models/" + model + "-fire.png")) {
            f.flames = true;
            std::copy(std::begin(box), std::end(box), std::begin(f.fire));
        }
    }
    f.drawOnly = e.number("draw_only", 0, 0, 1) == 1;
    // Something that costs nothing can always be owned.
    f.diamonds = e.number("diamonds", 0, 0, 99999);
    if (f.diamonds > 0) {
        f.price = std::max(f.price, 1000);
    }
    if (f.onlyDrawn()) {
        f.price = std::max(f.price, 1000);
    }
    return kFinishes.put(f);
}

}  // namespace

bool Content::readList(const std::string& text, List* list) {
    List found;
    std::istringstream lines(text);
    std::string line;
    if (!std::getline(lines, line)) {
        return false;
    }
    trim(&line);
    if (line != "totoyo-content=" + std::to_string(kFormat)) {
        return false;
    }
    while (std::getline(lines, line)) {
        trim(&line);
        const std::size_t split = line.find('=');
        if (split == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (key == "revision") {
            found.revision = static_cast<int>(std::clamp(std::strtol(value.c_str(), nullptr, 10), 0L, 1000000L));
        } else if (key == "title") {
            found.title = value.substr(0, 40);
        } else if (key == "news" && found.news.size() < 4) {
            found.news.push_back(value.substr(0, 64));
        } else if (key == "file") {
            File file;
            std::istringstream in(value);
            if (!(in >> file.sum >> file.size >> file.name) || !goodSum(file.sum) || !goodName(file.name) || file.size == 0 || file.size > kLargestFile ||
                found.files.size() >= kMostFiles) {
                return false;
            }
            found.files.push_back(file);
        }
    }
    if (found.revision < 1 || found.files.empty()) {
        return false;
    }
    *list = std::move(found);
    return true;
}

bool Content::open(const std::string& folder) {
    folder_ = folder;
    list_ = {};
    if (folder.empty()) {
        return false;
    }
    std::ifstream file(folder + "/installed.txt", std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    return readList(text, &list_);
}

const Content::File* Content::find(const std::string& name) const {
    if (!only_.empty() && std::find(only_.begin(), only_.end(), name) == only_.end()) {
        return nullptr;
    }
    const auto found = std::find_if(list_.files.begin(), list_.files.end(), [&](const File& f) { return f.name == name; });
    return found == list_.files.end() ? nullptr : &*found;
}

bool Content::has(const std::string& name) const { return find(name) != nullptr; }

std::vector<uint8_t> Content::load(const std::string& name) const {
    const File* found = find(name);
    if (found == nullptr) {
        return {};
    }
    std::ifstream file(folder_ + "/" + found->sum + ".bin", std::ios::binary);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(found->size));
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return file ? bytes : std::vector<uint8_t>{};
}

int Content::apply() {
    kFinishes.reset();
    for (Shelfful<Item>* shelf : {&kOutfits, &kBlades, &kPets, &kSkies, &kPacks, &kDrops, &kHairs}) {
        shelf->reset();
    }
    maps_ = ownMaps_;
    setSeasons({});
    int bad = 0;
    if (isOpen() && only_.empty()) {
        // The large list first, then smaller ones like catalog-mine.txt. Later ones can change earlier things.
        std::vector<uint8_t> catalog = load("catalog.txt");
        for (const File& file : list_.files) {
            if (file.name.rfind("catalog-", 0) == 0 && file.name.size() > 12 && file.name.compare(file.name.size() - 4, 4, ".txt") == 0) {
                const std::vector<uint8_t> more = load(file.name);
                catalog.push_back('\n');
                catalog.insert(catalog.end(), more.begin(), more.end());
            }
        }
        bad = applyCatalog({catalog.begin(), catalog.end()});
        for (const File& file : list_.files) {
            const bool map = file.name.rfind("maps/", 0) == 0 && file.name.size() > 9 && file.name.compare(file.name.size() - 4, 4, ".txt") == 0;
            if (!map || maps_.size() >= 24 || !has(file.name)) {
                continue;
            }
            const std::vector<uint8_t> text = load(file.name);
            MapPlan plan;
            if (!MapPlan::parse({text.begin(), text.end()}, &plan) || !goodId(plan.id)) {
                LOG_ERROR("%s is not a map", file.name.c_str());
                ++bad;
                continue;
            }
            const auto same = std::find_if(maps_.begin(), maps_.end(), [&](const MapPlan& m) { return m.id == plan.id; });
            if (same != maps_.end()) {
                *same = std::move(plan);
            } else {
                maps_.push_back(std::move(plan));
            }
        }
    }
    LuckyDraw::refresh();
    return bad;
}

void Content::addOwnMap(const std::vector<uint8_t>& text) {
    MapPlan plan;
    if (MapPlan::parse({text.begin(), text.end()}, &plan) && goodId(plan.id)) {
        ownMaps_.push_back(std::move(plan));
    } else {
        LOG_ERROR("A map inside the app is damaged");
    }
}

int Content::applyCatalog(const std::string& text) {
    std::vector<Entry> entries;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        trim(&line);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        const std::size_t split = line.find('=');
        if (line.front() == '[' && line.back() == ']') {
            entries.push_back({line.substr(1, line.size() - 2), {}});
        } else if (!entries.empty() && split != std::string::npos) {
            std::string value = line.substr(split + 1);
            value.erase(0, value.find_first_not_of(' '));
            std::string key = line.substr(0, split);
            trim(&key);
            entries.back().values[key] = value;
        }
    }
    int bad = 0;
    std::vector<Season> seasons;
    // Finishes first: clothes may wear one of them.
    std::stable_partition(entries.begin(), entries.end(), [](const Entry& e) { return e.kind == "finish"; });
    for (const Entry& e : entries) {
        const auto refuse = [&](const char* why) {
            LOG_ERROR("catalog: [%s] %s: %s", e.kind.c_str(), e.text("id").c_str(), why);
            ++bad;
        };
        if (!goodId(e.text("id")) || e.text("name").empty()) {
            refuse("needs an id (small letters and numbers) and a name");
            continue;
        }
        if (e.kind == "finish") {
            if (!addFinish(e, [this](const std::string& name) { return has(name); })) {
                refuse("needs a known pattern and quality, and a picture or an effect that is there for the patterns picture and code");
            }
            continue;
        }
        if (e.kind == "season") {
            Season season{e.number("number", 0, 0, 9999), e.text("name", 24), dayOf(e.text("first")), dayOf(e.text("last"))};
            if (season.number < 1 || season.first < 0 || season.last < season.first) {
                refuse("needs number=, first= and last= like 2027-02-28");
                continue;
            }
            seasons.push_back(std::move(season));
            continue;
        }
        Shelfful<Item>* shelf = e.kind == "clothes" ? &kOutfits : e.kind == "blade" ? &kBlades : e.kind == "pet" ? &kPets : e.kind == "sky" ? &kSkies
                                : e.kind == "pack" ? &kPacks : e.kind == "drop" ? &kDrops : e.kind == "hair" ? &kHairs : nullptr;
        if (shelf == nullptr) {
            refuse("is a kind that this version does not know");
            continue;
        }
        Item item{keep(e.text("id")), keep(e.text("name", 24)), e.number("price", 0, 0, 99999), {}, {}};
        const std::string like = e.text("like");
        const std::size_t known = like.empty() ? shelf->find(item.id) : shelf->find(like.c_str());
        if (known >= shelf->size() && (e.kind == "clothes" || e.kind == "pet" || e.kind == "pack")) {
            refuse("needs like=, the id of something whose shape it has");
            continue;
        }
        const Item base = known < shelf->size() ? (*shelf)[known] : Item{};
        item.like = base.id != nullptr && std::string(base.shape()) != item.id ? base.shape() : nullptr;
        item.main = e.color("main", base.main);
        item.accent = e.color("accent", base.accent);
        item.diamonds = e.number("diamonds", 0, 0, 99999);
        if (item.diamonds > 0) {
            item.price = std::max(item.price, 1000);
        }
        if (e.kind == "clothes") {
            const std::string body = e.text("body");
            item.woman = body.empty() ? base.woman : body == "woman";
            const std::string model = e.text("model");
            item.model = base.model;
            if (!model.empty()) {
                // One of the download, or one that is inside the app.
                const bool there = std::any_of(kFirstOutfits.begin(), kFirstOutfits.end(), [&](const Item& i) { return i.model != nullptr && model == i.model; });
                if (!goodName(model) || (!there && !has("characters/" + model + ".glb"))) {
                    refuse("has a model that is not in the download");
                    continue;
                }
                item.model = keep(model);
            }
            item.power = keep(e.text("power", 30));
            item.lines = {keep(e.text("line1", 32)), keep(e.text("line2", 32)), keep(e.text("line3", 32))};
            const std::string dress = e.text("dress");
            item.dress = !dress.empty() && kFinishes.find(dress.c_str()) < kFinishes.size() ? keep(dress) : nullptr;
        } else if (e.kind == "sky") {
            const std::string file = e.text("picture");
            if (!has(file)) {
                refuse("needs picture=, a file of the download");
                continue;
            }
            item.needsGameData = true;
            item.file = keep(file);
        }
        if (!shelf->put(item)) {
            refuse("has no room any more");
        }
    }
    setSeasons(std::move(seasons));
    return bad;
}

}  // namespace totoyo
