// Finding a match of real players, and the red dots at everything that is new.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "game/game.h"

namespace totoyo {
namespace {

constexpr int kProtocol = 1;     // the same as in server/src/room.rs
constexpr int kWorldRules = 25;  // changes when the same plan would give another island or other things on it

class Sum {
public:
    void add(const void* data, std::size_t size) {
        const auto* b = static_cast<const uint8_t*>(data);
        for (std::size_t i = 0; i < size; ++i) {
            value_ = (value_ ^ b[i]) * 1099511628211ull;
        }
    }
    void add(float f) { add(&f, sizeof(f)); }
    void add(int i) { add(&i, sizeof(i)); }
    std::string text() const {
        char out[20];
        std::snprintf(out, sizeof(out), "%016llx", static_cast<unsigned long long>(value_));
        return out;
    }

private:
    uint64_t value_ = 14695981039346656037ull;
};

// Two phones play together only if their island is exactly the same.
std::string sumOf(const MapPlan& p) {
    Sum s;
    s.add(kWorldRules);
    s.add(static_cast<int>(p.seed));
    for (const float f : p.coast) {
        s.add(f);
    }
    for (const float f : {p.scale, p.hillBase, p.hillMost, p.hillFrom, p.forest, p.pinesFrom, p.blossom, p.flowers, p.palms, p.sugarPalms}) {
        s.add(f);
    }
    for (const int i : {p.lonelyHouses, p.trees, p.bushes, p.wildTulips}) {
        s.add(i);
    }
    for (const MapPlan::Spot& spot : p.spots) {
        s.add(static_cast<int>(spot.kind));
        s.add(spot.x);
        s.add(spot.z);
        s.add(spot.radius);
        s.add(spot.height);
        s.add(spot.houses);
        s.add(spot.storeys);
    }
    for (const MapPlan::Road& r : p.roads) {
        s.add(&r, sizeof(r));
    }
    for (const MapPlan::Lake& l : p.lakes) {
        s.add(&l, sizeof(l));
    }
    for (const MapPlan::Avenue& a : p.avenues) {
        s.add(static_cast<int>(a.tree));
        s.add(&a.along, sizeof(a.along));
    }
    for (const MapPlan::Point& r : p.rings) {
        s.add(&r, sizeof(r));
    }
    return s.text();
}

}  // namespace

bool Game::playsOnline() const { return online_.loggedIn(); }

void Game::startSearch() {
    mixer_.play(Sound::kConfirm);
    if (!playsOnline()) {
        matchmaking_.start(host_.randomSeed());
        return;
    }
    const auto& party = online_.party();
    if (party.size() > 1 && online_.partyLeader() != online_.id()) {
        toast("The leader of your party starts the match");
        return;
    }
    if (static_cast<int>(party.size()) > save_.teamSize) {
        // The party decides how large the team is.
        save_.teamSize = party.size() > 2 ? 4 : 2;
        store();
    }
    const MapPlan& map = chosenMap();
    online_.send(Json::object().set("t", "find").set("v", kProtocol).set("team", save_.teamSize).set("map", map.id).set("sum", sumOf(map)).set("wears", kOutfits[save_.wornOn(Shelf::kOutfit)].id));
    searchTime_ = 0.0f;
    finding_ = true;
}

void Game::cancelSearch() {
    matchmaking_.cancel();
    finding_ = false;
}

// The server found a match, or its list of players changed.
void Game::takeRoom(const Json& m) {
    const int id = m["id"].number();
    if (net_.on() && net_.room() == id) {
        net_.refresh(m);
        return;
    }
    const bool free = screen_ == Screen::kLobby && nextScreen_ == Screen::kLobby;
    const auto& maps = content_.maps();
    const bool known = std::any_of(maps.begin(), maps.end(), [&](const MapPlan& p) { return p.id == m["map"].text(); });
    if (!free || !known || m["again"].yes()) {
        if (!known) {
            toast("Your party plays on a map that you do not have. Open UPDATE first.");
        }
        online_.ask("lobby");
        return;
    }
    finding_ = false;
    matchmaking_.cancel();
    net_.begin(m);
    popup_ = Popup::kNone;
    openWardrobe(Wardrobe::kClosed);
    mixer_.play(Sound::kMatchFound);
    go(Screen::kMatchLoading);
}

void Game::stepPlay(float stepSeconds) {
    if (finding_) {
        searchTime_ += stepSeconds;
        if (!online_.connected() || searchTime_ > 8.0f) {
            finding_ = false;
            toast("The server does not answer. You play with bots.");
            matchmaking_.start(host_.randomSeed());
        }
    }
    for (const std::string& frame : online_.takeFrames()) {
        net_.feed(frame);
    }
    if (searchAgain_ && screen_ == Screen::kLobby && nextScreen_ == Screen::kLobby && popup_ == Popup::kNone && fade_ <= 0.0f) {
        searchAgain_ = false;
        startSearch();
    }
    if (!net_.on()) {
        return;
    }
    if (screen_ == Screen::kMatch) {
        match_.setConnection(online_.ping(), online_.connected());
        for (const std::string& frame : net_.takeOut()) {
            host_.netSend(frame);
        }
        // Away for too long, or the server began again and knows nothing of this match.
        lostTime_ = online_.loggedIn() ? 0.0f : lostTime_ + stepSeconds;
        if (lostTime_ > 32.0f && !match_.finished()) {
            match_.giveUp();
        }
    } else if (screen_ == Screen::kMatchLoading || nextScreen_ == Screen::kMatchLoading) {
        net_.tick(stepSeconds);
    } else if (nextScreen_ == screen_) {
        net_.end();
    }
}

// ---------------------------------------------------------------- What is new

std::string Game::seenFile() const { return host_.saveFile() + ".seen"; }

std::string Game::pageKeyOf(Wardrobe page) {
    constexpr const char* kKeys[] = {"", "outfit/", "hair/", "finish/", "blade/", "ride/", "pack/", "drop/", "sky/"};
    return kKeys[static_cast<int>(page)];
}

void Game::readSeen() {
    seen_.clear();
    std::ifstream file(seenFile());
    for (std::string line; std::getline(file, line) && seen_.size() < 3000;) {
        if (!line.empty() && line.size() < 90) {
            seen_.insert(line);
        }
    }
    if (seen_.empty()) {
        // The first start with this list: nothing that is there now is new.
        for (const std::string& key : everything()) {
            seen_.insert(key);
        }
        writeSeen();
    }
    lookForNews();
}

void Game::writeSeen() const {
    std::ofstream file(seenFile(), std::ios::trunc);
    for (const std::string& key : seen_) {
        file << key << '\n';
    }
}

// Names of all things that could be new one day.
std::vector<std::string> Game::everything() const {
    std::vector<std::string> all{"list"};
    for (std::size_t s = 0; s < kShelfCount; ++s) {
        const auto shelf = static_cast<Shelf>(s);
        if (shelf == Shelf::kPet) {
            continue;
        }
        for (std::size_t i = 0; i < itemsOn(shelf).count; ++i) {
            if (!itemsOn(shelf).items[i].closed) {
                all.push_back(itemKey(shelf, i));
            }
        }
    }
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        if (!kFinishes[i].closed) {
            all.push_back(finishKey(i));
        }
    }
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        all.push_back(charmKey(i));
    }
    for (const MapPlan& map : content_.maps()) {
        all.push_back("map/" + map.id);
    }
    return all;
}

void Game::lookForNews() {
    news_.clear();
    for (const std::string& key : everything()) {
        if (seen_.count(key) == 0) {
            news_.insert(key);
            // A new thing can also be bought or drawn.
            if (key.rfind("map/", 0) != 0 && key != "list") {
                news_.insert("lucky/things");
            }
        }
    }
    if (account()) {
        for (const Json& e : online_.cfg()["events"].list()) {
            const std::string key = "event/" + e["id"].text().substr(0, 40);
            if (seen_.count(key) == 0) {
                news_.insert(key);
                if (e["kind"].text() == "sale") {
                    news_.insert("shop/sale");
                }
            }
        }
        for (const char* draw : {"lucky0", "lucky1"}) {
            // Another price or chance is a new draw.
            const Json& l = online_.cfg()[draw];
            std::string key = std::string("lucky/") + draw + "-" + std::to_string(l["one"].number()) + "-" + std::to_string(l["ten"].number()) + "-" + std::to_string(l["sure"].number());
            for (const Json& c : l["chances"].list()) {
                key += "-" + std::to_string(c.number());
            }
            if (l["on"].yes() && seen_.count(key) == 0) {
                news_.insert(key);
            }
        }
    }
}

bool Game::isNew(std::string_view start) const {
    const auto at = news_.lower_bound(start);
    return at != news_.end() && at->compare(0, start.size(), start) == 0;
}

void Game::markSeen(std::string_view start) {
    bool changed = false;
    for (auto at = news_.lower_bound(start); at != news_.end() && at->compare(0, start.size(), start) == 0;) {
        // These two only point to others.
        if (*at != "lucky/things" && *at != "shop/sale") {
            seen_.insert(*at);
        }
        at = news_.erase(at);
        changed = true;
    }
    if (changed) {
        writeSeen();
    }
}

}  // namespace totoyo
