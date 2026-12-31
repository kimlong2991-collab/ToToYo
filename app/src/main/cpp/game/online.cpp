#include "game/online.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include "core/sha256.h"

namespace totoyo {

Online::Online(Host& host) : host_(host) {
    std::ifstream file(host_.saveFile() + ".token");
    std::getline(file, token_);
}

void Online::saveToken(const std::string& token) {
    token_ = token;
    const std::string path = host_.saveFile() + ".token";
    if (token.empty()) {
        std::remove(path.c_str());
    } else {
        std::ofstream(path, std::ios::trunc) << token << '\n';
    }
}

Online::Person Online::person(const Json& j) {
    return {j["id"].number(), j["name"].text(), j["on"].number(), j["points"].number(), j["seen"].large(), j["common"].number(), j["kills"].number(), j["mate"].yes(), j["look"].text().substr(0, 4000)};
}

std::vector<Online::Person> Online::persons(const Json& j) {
    std::vector<Person> out;
    for (const Json& p : j.list()) {
        out.push_back(person(p));
    }
    return out;
}

int Online::friendsOnline() const {
    return static_cast<int>(std::count_if(friends_.begin(), friends_.end(), [](const Person& p) { return p.on > 0; }));
}

bool Online::send(const Json& message) {
    return host_.netStatus().state == NetStatus::State::kOpen && host_.netSend(message.write());
}

void Online::login(const std::string& name, const std::string& password, bool fresh) {
    waiting_ = send(Json::object().set("t", fresh ? "register" : "login").set("name", name).set("pass", password));
}

void Online::logout() {
    send(Json::object().set("t", "logout").set("token", token_));
    saveToken("");
    me_ = {};
    in_ = false;
    friends_.clear();
    asks_.clear();
    asked_.clear();
    party_.clear();
    suggested_.clear();
    blocked_.clear();
    last_ = {};
    orders_.clear();
}

void Online::checkName(const std::string& name) {
    nameAnswer_.clear();
    checkedName_ = name;
    ask("check", "name", name);
}

bool Online::take(Json* message) {
    if (messages_.empty()) {
        return false;
    }
    *message = std::move(messages_.front());
    messages_.pop_front();
    return true;
}

// Everything that belongs to one connection begins again.
void Online::newLine() {
    in_ = waiting_ = resumed_ = turnedAway_ = false;
    party_.clear();
    nonce_.clear();
    openTime_ = clockTime_ = 0.0f;
}

void Online::resume() {
    resumed_ = true;
    sinceResume_ = 0.0f;
    if (!token_.empty()) {
        waiting_ = send(Json::object().set("t", "resume").set("token", token_));
    }
}

// The answer to the question of the server, see server/src/guard.rs.
void Online::sayWhoWeAre() {
    if (nonce_.empty()) {
        return;
    }
    const std::string key = host_.appKey();
    sentBits_ = host_.guardBits();
    const std::string proof = sha256(nonce_ + "|" + key + "|" + std::to_string(sentBits_) + "|ToToYo guard 1");
    send(Json::object().set("t", "app").set("key", key).set("bits", sentBits_).set("proof", proof));
}

void Online::step(float seconds) {
    const bool open = host_.netStatus().state == NetStatus::State::kOpen;
    if (open != open_) {
        open_ = open;
        if (!open) {
            newLine();
        }
    }
    sinceResume_ += seconds;
    if (open) {
        // The server asks first who speaks ("hi"), then comes "cfg". An older server says nothing, or only "cfg".
        openTime_ += seconds;
        if (!resumed_ && openTime_ > 1.5f) {
            resume();
        }
        if (turnedAway_) {
            awayTime_ += seconds;
            if (awayTime_ > 8.0f && !serverFull()) {
                turnedAway_ = false;
                resume();
            }
        }
        clockTime_ += seconds;
        if (clockTime_ > 15.0f && in_) {
            clockTime_ = 0.0f;
            if (const int64_t now = host_.clock(); now > 0) {
                send(Json::object().set("t", "clock").set("c", static_cast<int>(now % 2000000000)));
            }
            if (host_.guardBits() != sentBits_) {
                sayWhoWeAre();
            }
        }
    }
    std::vector<std::string> texts = host_.netTake();
    // While the app is away, lines can close and open again without anybody looking. Each one begins with "hi", and only
    // the last one still lives.
    constexpr std::string_view kHi = R"({"t":"hi")";
    std::size_t last = 0;
    for (std::size_t i = 0; i < texts.size(); ++i) {
        last = texts[i].compare(0, kHi.size(), kHi) == 0 ? i : last;
    }
    for (std::size_t i = 0; i < texts.size(); ++i) {
        std::string& text = texts[i];
        if (!text.empty() && static_cast<unsigned char>(text[0]) < 32) {
            if (frames_.size() < 600) {
                frames_.push_back(std::move(text));
            }
            continue;
        }
        Json m = Json::parse(text);
        const std::string& kind = m["t"].text();
        if (i < last && (kind == "hi" || kind == "cfg")) {
            continue;  // of a line that is gone
        }
        if (kind == "hi") {
            // Nobody is logged in on a new line, also when the game did not see the old one end.
            newLine();
            nonce_ = m["nonce"].text();
            sayWhoWeAre();
            continue;
        }
        if (kind == "cfg") {
            cfg_ = m;
            if (!resumed_) {
                resume();
            }
        } else if (kind == "n") {
            people_ = m["n"].number();
            continue;
        } else if (kind == "check") {
            if (m["name"].text() == checkedName_) {
                nameIsFree_ = m["ok"].yes();
                nameAnswer_ = m["why"].text();
            }
            continue;
        } else if (kind == "in") {
            in_ = true;
            waiting_ = false;
            if (m.has("token")) {
                saveToken(m["token"].text());
            }
        } else if (kind == "token") {
            saveToken(m["token"].text());
            continue;
        } else if (kind == "out") {
            saveToken("");
            me_ = {};
            in_ = waiting_ = false;
        } else if (kind == "me") {
            me_ = m;
        } else if (kind == "friends") {
            friends_ = persons(m["list"]);
            asks_ = persons(m["asks"]);
            asked_ = persons(m["asked"]);
            blocked_ = persons(m["blocked"]);
            mostFriends_ = m["max"].number();
            continue;
        } else if (kind == "friend") {
            const Person who = person(m["who"]);
            for (Person& f : friends_) {
                f = f.id == who.id ? who : f;
            }
            std::stable_sort(friends_.begin(), friends_.end(), [](const Person& a, const Person& b) { return (a.on > 0) > (b.on > 0); });
            continue;
        } else if (kind == "party") {
            party_ = persons(m["list"]);
            partyLeader_ = m["leader"].number();
            continue;
        } else if (kind == "last") {
            last_ = {m["at"].large(), m["map"].text(), m["rank"].number(), m["teams"].number(), m["kills"].number(), persons(m["list"])};
            continue;
        } else if (kind == "suggest") {
            suggested_ = persons(m["list"]);
            continue;
        } else if (kind == "orders") {
            orders_ = m["list"].list();
            continue;
        } else if (kind == "no" && m["for"].text() == "full") {
            waiting_ = false;
            turnedAway_ = true;
            awayTime_ = 0.0f;
        } else if (kind == "no" && m["for"].text() == "login") {
            waiting_ = false;
        } else if (kind == "no" && !token_.empty() && (m["for"].text() == "session" || m["why"].text() == "Please log in first.")) {
            // The server forgot this phone, but the phone still has its key: logs in again by itself.
            in_ = false;
            if (sinceResume_ > 3.0f) {
                resume();
            }
            continue;
        }
        if (messages_.size() < 200) {
            messages_.push_back(std::move(m));
        }
    }
}

}  // namespace totoyo
