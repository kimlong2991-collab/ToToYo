// The player on the server: what comes from there goes into the save, and what costs something is asked there.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/log.h"
#include "game/game.h"

namespace totoyo {
namespace {

bool starts(const std::string& line, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return line.rfind(w, 0) == 0; });
}

// Only the lines of a save that begin like this.
std::string linesOf(const std::string& text, std::initializer_list<const char*> words) {
    std::istringstream lines(text);
    std::string out;
    for (std::string line; std::getline(lines, line);) {
        if (starts(line, words)) {
            out += line + "\n";
        }
    }
    return out;
}

std::string lookOf(const SaveData& save) { return linesOf(save.toText(), {"body=", "warrior=", "wear=", "skin=", "charm=", "hold="}); }

// 1.2.3 as one number. Words like "test" are always new enough.
int versionOf(const std::string& text) {
    int a = 0, b = 0, c = 0;
    return std::sscanf(text.c_str(), "%d.%d.%d", &a, &b, &c) < 2 ? 1 << 30 : a * 1000000 + b * 1000 + c;
}

template <class T>
void setPrice(T* thing, std::pair<int, int> base, const Json& change) {
    thing->price = base.first;
    thing->diamonds = base.second;
    thing->closed = false;
    thing->until = 0;
    thing->was = 0;
    if (!change.empty()) {
        thing->price = std::clamp(change["p"].number(), 0, 99999);
        thing->diamonds = std::clamp(change["d"].number(), 0, 99999);
        thing->closed = !change["on"].yes();
        thing->until = change["until"].large();
        thing->was = change["was"].number();
    }
}

// Calls this with the key and the thing for everything that has a price.
template <class F>
void forAll(const F& f) {
    Shelfful<Item>* const shelves[kShelfCount] = {&kOutfits, &kBlades, &kPets, &kSkies, &kPacks, &kDrops, &kHairs};
    for (std::size_t s = 0; s < kShelfCount; ++s) {
        for (std::size_t i = 0; i < shelves[s]->size(); ++i) {
            f(itemKey(static_cast<Shelf>(s), i), &shelves[s]->edit(i));
        }
    }
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        f(finishKey(i), &kFinishes.edit(i));
    }
    for (std::size_t i = 0; i < kCharms.size(); ++i) {
        f(charmKey(i), &kCharms.edit(i));
    }
}

}  // namespace

void Game::rememberPrices() {
    kCharms.reset();
    prices_.clear();
    forAll([this](const std::string& key, auto* thing) { prices_[key] = {thing->price, thing->diamonds}; });
}

void Game::applyPrices() {
    std::map<std::string, const Json*> changes;
    if (account()) {
        for (const Json& j : online_.cfg()["shop"].list()) {
            changes[j["k"].text()] = &j;
        }
        const Json& s = online_.cfg()["season"];
        setSeasons({{s["number"].number(), s["name"].text(), s["first"].large(), s["last"].large()}});
    }
    static const Json none;
    forAll([&](const std::string& key, auto* thing) {
        const auto found = changes.find(key);
        setPrice(thing, prices_[key], found == changes.end() ? none : *found->second);
    });
    LuckyDraw::refresh();
}

DrawRules Game::rules(bool gems) const {
    if (!account()) {
        return LuckyDraw::rules(gems);
    }
    const Json& j = online_.cfg()[gems ? "lucky1" : "lucky0"];
    DrawRules r{j["on"].yes(), j["one"].number(), j["ten"].number(), std::max(1, j["sure"].number()), {}, j["until"].large()};
    for (std::size_t i = 0; i < std::min<std::size_t>(4, j["chances"].list().size()); ++i) {
        r.chances[i] = j["chances"].list()[i].number();
    }
    return r;
}

bool Game::canAsk() {
    if (online_.loggedIn()) {
        return true;
    }
    mixer_.play(Sound::kError);
    toast("No connection to the server right now");
    return false;
}

bool Game::askToBuy(const std::string& key, int price, int diamonds) {
    const int cost = diamonds > 0 ? diamonds : price;
    const int purse = diamonds > 0 ? save_.diamonds : save_.coins;
    if (purse < cost) {
        mixer_.play(Sound::kError);
        toast("You need " + std::to_string(cost - purse) + (diamonds > 0 ? " more diamonds" : " more coins"));
        return false;
    }
    return canAsk() && online_.send(Json::object().set("t", "buy").set("key", key).set("p", price).set("d", diamonds));
}

void Game::applyMe(const Json& me) {
    save_.coins = me["coins"].number();
    save_.diamonds = me["diamonds"].number();
    save_.season = me["season"].number();
    save_.points = me["points"].number();
    save_.seasonBest = std::clamp(me["best"].number(), 0, kLevels - 1);
    save_.seasonMatches = me["matches"].number();
    save_.seasonWins = me["wins"].number();
    save_.seasonKills = me["kills"].number();
    save_.wins = me["allWins"].number();
    save_.lastGiftDay = me["giftDay"].large();
    save_.lastFreeDraw = me["freeDay"].large();
    save_.drawsSinceBest = me["since0"].number();
    save_.diamondDraws = me["since1"].number();
    save_.past.clear();
    for (const auto& [number, best] : me["past"].fields()) {
        save_.past[std::atoi(number.c_str())] = std::clamp(best.number(), 0, kLevels - 1);
    }
    std::set<std::string> owned;
    for (const Json& j : me["owned"].list()) {
        owned.insert(j.text());
    }
    const bool other = owned != save_.bought;
    save_.bought = std::move(owned);
    if (other && gpu_ && gpu_->sceneReady && screen_ != Screen::kLoading) {
        refreshPictures();
    }
}

void Game::useAccount(const Json& me) {
    store();
    const int id = me["id"].number();
    savePath_ = host_.saveFile() + "." + std::to_string(id);
    std::string settings = linesOf(save_.toText(), {"version=", "graphics=", "frameRate=", "lookSpeed=", "bots=", "music=", "reload=", "hold=", "ad=", "aimHelp=", "smartPick=", "listen=", "sense=", "viewFar=", "viewWide=", "sound=", "effects=", "netLine=", "team=", "map=", "offered=", "control="});
    std::ifstream file(savePath_, std::ios::binary);
    if (file) {
        std::ostringstream text;
        text << file.rdbuf();
        settings = text.str();
        if (!look_.empty()) {
            // The newest clothes may come from another phone.
            settings = linesOf(settings, {"version=", "player=", "graphics=", "frameRate=", "lookSpeed=", "bots=", "music=", "reload=", "hold=", "ad=", "aimHelp=", "smartPick=", "listen=", "sense=", "viewFar=", "viewWide=", "sound=", "effects=", "netLine=", "team=", "map=", "offered=", "control="});
        }
    }
    accountId_ = id;
    applyPrices();
    std::string text = settings + (look_.empty() ? "body=" + std::to_string(save_.woman ? 1 : 0) + "\nwarrior=1\n" : look_);
    for (const Json& j : me["owned"].list()) {
        text += "own=" + j.text() + "\n";
    }
    save_ = SaveData::fromText(text);
    applyMe(me);
    sentLook_ = lookOf(save_);
    wardrobe_ = Wardrobe::kClosed;
    item_ = finish_ = 0;
    if (gpu_ && gpu_->sceneReady && screen_ != Screen::kLoading) {
        applyLook();
        applySky();
        refreshPictures();
    }
    store();
}

void Game::useGuest() {
    if (!account()) {
        return;
    }
    store();
    accountId_ = 0;
    report_ = {};
    resultWaits_ = false;
    look_.clear();
    savePath_ = host_.saveFile();
    applyPrices();
    content_.apply();  // the seasons of the download count again
    rememberPrices();
    save_ = readSave(savePath_);
    wardrobe_ = Wardrobe::kClosed;
    item_ = finish_ = 0;
    wins_.clear();
    if (gpu_ && gpu_->sceneReady && screen_ != Screen::kLoading) {
        applyLook();
        applySky();
        refreshPictures();
    }
}

void Game::reportMatch(int rank, bool left) {
    rankResult_ = {};
    rankResult_.pointsBefore = rankResult_.pointsAfter = save_.points;
    rankResult_.levelBefore = rankResult_.levelAfter = levelFor(save_.points);
    rankTime_ = seconds_;
    resultWaits_ = true;
    report_ = Json::object();
    report_.set("t", "match").set("rank", rank).set("teams", match_.teamsAtStart()).set("kills", match_.kills()).set("won", !left && match_.won()).set("bots", save_.bots).set("left", left);
    if (online_.loggedIn() && online_.send(report_)) {
        report_ = {};
    }
}

void Game::showResult(const Json& m) {
    // The friends of an earlier match are done while the player is somewhere else already.
    const bool here = !m.has("room") || (screen_ == Screen::kMatch && net_.on() && net_.room() == m["room"].number());
    if (!here) {
        const int change = m["after"].number() - m["before"].number();
        toast((m["rank"].number() == 1 ? std::string("Your team has won!") : "Your team came to place " + std::to_string(m["rank"].number())) + "  Rank points " + (change >= 0 ? "+" : "") + std::to_string(change));
        mixer_.play(m["rank"].number() == 1 ? Sound::kMatchFound : Sound::kCoin);
        return;
    }
    teamPoints_.clear();
    for (const Json& t : m["team"].list()) {
        teamPoints_.push_back({t["s"].number(), t["id"].number(), t["k"].number(), t.has("b") ? t["b"].number() : -1, t.has("a") ? t["a"].number() : -1});
    }
    resultWaits_ = false;
    RankResult& r = rankResult_;
    r.pointsBefore = m["before"].number();
    r.pointsAfter = m["after"].number();
    r.levelBefore = levelFor(r.pointsBefore);
    r.levelAfter = levelFor(r.pointsAfter);
    r.points = {m["place"].number(), m["kills"].number(), m["win"].number(), m["bots"].number(), m["entry"].number(), m["event"].number()};
    // All coins together stand in reward_, so nothing is counted twice.
    reward_ = m["coins"].number();
    r.coins = 0;
    r.diamonds = m["diamonds"].number();
    r.titles.clear();
    for (const Json& t : m["titles"].list()) {
        if (t.number() >= 0 && t.number() < static_cast<int>(kTitles.size())) {
            r.titles.push_back(static_cast<std::size_t>(t.number()));
        }
    }
    rankTime_ = seconds_;
    if (popup_ != Popup::kOut) {
        const int change = r.pointsAfter - r.pointsBefore;
        toast("Rank points: " + std::string(change >= 0 ? "+" : "") + std::to_string(change));
    }
}

Color Game::colorText(const std::string& text, Color usual) {
    unsigned hex = 0;
    return text.size() == 7 && std::sscanf(text.c_str(), "#%6x", &hex) == 1 ? rgb(hex) : usual;
}

Prize Game::prizeOf(const std::string& key, int count) {
    if (key == "diamonds") {
        return {Prize::Kind::kDiamonds, Shelf::kOutfit, 0, count, Quality::kLegendary};
    }
    for (std::size_t i = 1; i < kFinishes.size(); ++i) {
        if (finishKey(i) == key) {
            return {Prize::Kind::kFinish, Shelf::kOutfit, i, kFinishes[i].price, kFinishes[i].quality, kFinishes[i].diamonds};
        }
    }
    for (std::size_t i = 1; i < kCharms.size(); ++i) {
        if (charmKey(i) == key) {
            return {Prize::Kind::kCharm, Shelf::kOutfit, i, kCharms[i].price, kCharms[i].quality};
        }
    }
    for (std::size_t s = 0; s < kShelfCount; ++s) {
        const auto shelf = static_cast<Shelf>(s);
        const auto& items = itemsOn(shelf).items;
        for (std::size_t i = 0; i < itemsOn(shelf).count; ++i) {
            if (itemKey(shelf, i) == key) {
                return {Prize::Kind::kItem, shelf, i, items[i].price, LuckyDraw::qualityOf(items[i].price), items[i].diamonds};
            }
        }
    }
    return {Prize::Kind::kCoins, Shelf::kOutfit, 0, count, Quality::kRare};
}

std::string Game::prizeName(const Prize& prize, int count) {
    return prize.kind == Prize::Kind::kCoins ? std::to_string(count) + " coins" : prize.kind == Prize::Kind::kDiamonds ? std::to_string(count) + " diamonds" : prize.name();
}

void Game::showWins(const Json& m) {
    wins_.clear();
    for (const Json& j : m["list"].list()) {
        Win win;
        win.coins = j["c"].number();
        win.fresh = j["f"].yes();
        win.prize = prizeOf(j["k"].text(), win.coins);
        wins_.push_back(win);
    }
    luckyTime_ = 0.0f;
    luckyFlash_ = false;
    wheelTurn_ = -1.0f;
    asked_ = 0.0f;
    if (m.has("slot") && !wins_.empty()) {
        // The wheel turns first and stops at what the server has chosen.
        wheelTurn_ = 0.0f;
        wheelFrom_ = std::fmod(wheelAt_, 1.0f);
        const auto count = static_cast<float>(std::max<std::size_t>(1, online_.cfg()["wheel"]["prizes"].list().size()));
        wheelTo_ = 6.0f - (static_cast<float>(m["slot"].number()) + 0.5f) / count;
        luckyTime_ = 1.9f;
        luckyFlash_ = true;
        return;
    }
    if (!wins_.empty()) {
        mixer_.play(Sound::kStarFall, 1.0f, 0.0f, 1.3f);
    }
}

void Game::stepOnline() {
    online_.step(stepSeconds_);
    inviteLeft_ = std::max(0.0f, inviteLeft_ - stepSeconds_);
    sureLeft_ = std::max(0.0f, sureLeft_ - stepSeconds_);
    if (sureLeft_ <= 0.0f) {
        sure_.clear();
    }
    // During the loading screen things wait, because clothes and pictures are being made.
    if (screen_ == Screen::kLoading) {
        return;
    }
    Json m;
    while (online_.take(&m)) {
        const std::string& kind = m["t"].text();
        if (kind == "cfg") {
            applyPrices();
            lookForNews();
            if (m["revision"].number() > std::max(host_.downloadStatus().revision, content_.revision())) {
                host_.lookForUpdate();
            }
            if (m["app"].text() != appStamp_) {
                // The admin has put a new version of the app on the server, or has taken it back.
                // The first time it is what the phone has asked for at its start already.
                appOffered_ = appOffered_ && appStamp_ == "?";
                appStamp_ = m["app"].text();
                host_.lookForApp();
            }
        } else if (kind == "in") {
            look_ = m["look"].text();
            typedPassword_.clear();
            typedAgain_.clear();
            accountNote_.clear();
        } else if (kind == "me") {
            if (accountId_ != m["id"].number()) {
                useAccount(m);
                if (popup_ == Popup::kAccount) {
                    typing_ = nullptr;
                    popup_ = Popup::kNone;
                    go(Screen::kLobby);
                }
                toast("Welcome, " + online_.name() + "!");
            } else {
                applyMe(m);
            }
            if (!report_.empty() && online_.send(report_)) {
                report_ = {};
            }
            if (screen_ == Screen::kMatch && !match_.online() && match_.phase() == Match::Phase::kPlaying && !match_.finished()) {
                online_.ask("busy");
            }
        } else if (kind == "out") {
            const std::string why = m["why"].text();
            useGuest();
            typing_ = nullptr;
            if (screen_ != Screen::kTitle) {
                go(Screen::kTitle);
            }
            popup_ = Popup::kNone;
            if (!why.empty()) {
                notice_ = why;
                openPopup(Popup::kNotice);
            }
        } else if (kind == "no") {
            const std::string& what = m["for"].text();
            mixer_.play(Sound::kError);
            if (popup_ == Popup::kAccount || what == "login") {
                accountNote_ = m["why"].text();
                accountGood_ = false;
            } else {
                toast(m["why"].text());
            }
            if (what == "find") {
                cancelSearch();
            }
            if (what == "match") {
                resultWaits_ = false;
                reward_ = 0;
            }
        } else if (kind == "bought") {
            mixer_.play(Sound::kCoin);
            const std::string& key = m["key"].text();
            Shelf shelf{};
            SkinKind page{};
            const bool onShelf = pageShelf(&shelf);
            const bool hasFinish = pageKind(&page);
            if (onShelf && itemKey(shelf, item_) == key) {
                save_.wear(shelf, item_);
                toast(std::string(itemsOn(shelf).items[item_].name) + " is yours");
            } else if (hasFinish && !ornaments_ && finishKey(finish_) == key) {
                save_.setFinish(page, item_, finish_);
                toast(std::string(kFinishes[finish_].name) + " is yours");
            } else if (ornaments_ && charmKey(charm_) == key) {
                save_.charm = charm_;
                toast(std::string(kCharms[charm_].name) + " is yours");
            }
            store();
            refreshPictures();
            newCards_ = true;
        } else if (kind == "wins") {
            showWins(m);
        } else if (kind == "room") {
            takeRoom(m);
        } else if (kind == "result") {
            showResult(m);
        } else if (kind == "gift") {
            mixer_.play(Sound::kCoin);
            toast("+" + std::to_string(m["coins"].number()) + " coins, +" + std::to_string(m["diamonds"].number()) + " diamonds");
        } else if (kind == "say") {
            if (popup_ == Popup::kAccount) {
                accountNote_ = m["text"].text();
                accountGood_ = true;
                typedPassword_.clear();
                typedAgain_.clear();
            }
            toast(m["text"].text());
        } else if (kind == "season") {
            seasonEnd_ = {true, m["number"].number(), std::clamp(m["best"].number(), 0, kLevels - 1), m["diamonds"].number()};
            if (screen_ == Screen::kLobby || nextScreen_ == Screen::kLobby) {
                openPopup(Popup::kSeasonEnd);
            }
        } else if (kind == "order") {
            orderCode_ = m["code"].text();
        } else if (kind == "invited") {
            invitedBy_ = m["id"].number();
            inviter_ = m["name"].text();
            inviteLeft_ = 20.0f;
            mixer_.play(Sound::kMatchFound);
        }
    }
    // A match begins or ends.
    const bool match = screen_ == Screen::kMatch;
    if (match != wasMatch_ && account() && !(match && match_.online())) {
        // A match with others was started by the server.
        online_.ask(match ? "start" : "lobby");
    }
    wasMatch_ = match;
    // What the player wears goes to the server a moment after the last change.
    lookTime_ += stepSeconds_;
    if (lookTime_ > 2.0f && online_.loggedIn()) {
        lookTime_ = 0.0f;
        const std::string look = lookOf(save_);
        if (look != sentLook_) {
            sentLook_ = look;
            online_.ask("look", "look", look);
        }
    }
    tooOld_ = account() && versionOf(TOTOYO_VERSION) < versionOf(online_.cfg()["min"].text());
    // With an update at hand its own screen comes up, see update_screen.cpp.
    if (screen_ == Screen::kLobby && tooOld_ && app_.state == AppUpdate::State::kNone && popup_ == Popup::kNone) {
        host_.lookForApp();
        notice_ = "This version is too old for the server. Please install the newest version of the game.";
        go(Screen::kTitle);
        openPopup(Popup::kNotice);
    }
}

}  // namespace totoyo
