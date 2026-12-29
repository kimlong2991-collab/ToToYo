#include "game/online.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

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
    return {j["id"].number(), j["name"].text(), j["on"].number(), j["points"].number(), j["seen"].large(), j["common"].number()};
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

void Online::step() {
    const bool open = host_.netStatus().state == NetStatus::State::kOpen;
    if (open != open_) {
        open_ = open;
        in_ = waiting_ = false;
        party_.clear();
        if (open && !token_.empty()) {
            waiting_ = send(Json::object().set("t", "resume").set("token", token_));
        }
    }
    for (std::string& text : host_.netTake()) {
        if (!text.empty() && static_cast<unsigned char>(text[0]) < 32) {
            if (frames_.size() < 600) {
                frames_.push_back(std::move(text));
            }
            continue;
        }
        Json m = Json::parse(text);
        const std::string& kind = m["t"].text();
        if (kind == "cfg") {
            cfg_ = m;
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
        } else if (kind == "suggest") {
            suggested_ = persons(m["list"]);
            continue;
        } else if (kind == "orders") {
            orders_ = m["list"].list();
            continue;
        } else if (kind == "no" && m["for"].text() == "login") {
            waiting_ = false;
        }
        if (messages_.size() < 200) {
            messages_.push_back(std::move(m));
        }
    }
}

}  // namespace totoyo
