#pragma once

#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "core/json.h"
#include "game/host.h"

namespace totoyo {

// The game's side of the server: who is logged in, friends, prices and events. Money and prizes are always
// decided by the server; this class only asks and remembers the answers.
class Online {
public:
    struct Person {
        int id = 0;
        std::string name;
        int on = 0;  // 0 offline, 1 online, 2 in a match
        int points = 0;
        int64_t seen = 0;
        int common = 0;  // friends that both have
    };

    explicit Online(Host& host);

    // Reads what came in. Answers that somebody must act on wait in take().
    void step();
    bool take(Json* message);

    // There is a server for this game at all.
    bool exists() const { return host_.netStatus().state != NetStatus::State::kNone; }
    bool connected() const { return host_.netStatus().state == NetStatus::State::kOpen && !cfg_.empty(); }
    int ping() const { return host_.netStatus().ping; }
    int people() const { return people_; }
    // An account is in use. It stays so when the connection is lost for a while.
    bool account() const { return !me_.empty(); }
    bool loggedIn() const { return account() && in_ && connected(); }
    // This phone knows the account and is on its way in.
    bool knowsMe() const { return !token_.empty(); }
    bool waiting() const { return waiting_; }

    const Json& cfg() const { return cfg_; }
    const Json& me() const { return me_; }
    int id() const { return me_["id"].number(); }
    const std::string& name() const { return me_["name"].text(); }
    const std::vector<Person>& friends() const { return friends_; }
    const std::vector<Person>& asks() const { return asks_; }
    const std::vector<Person>& asked() const { return asked_; }
    const std::vector<Person>& party() const { return party_; }
    int partyLeader() const { return partyLeader_; }
    // Players that the server recommends.
    const std::vector<Person>& suggested() const { return suggested_; }
    // Frames of a match, for NetPlay.
    std::vector<std::string> takeFrames() { return std::exchange(frames_, {}); }
    const std::vector<Json>& orders() const { return orders_; }
    int friendsOnline() const;
    int mostFriends() const { return mostFriends_; }

    // The answer to checkName, for the name it belongs to.
    const std::string& checkedName() const { return checkedName_; }
    bool nameIsFree() const { return nameIsFree_; }
    const std::string& nameAnswer() const { return nameAnswer_; }

    void login(const std::string& name, const std::string& password, bool fresh);
    void logout();
    void checkName(const std::string& name);
    void ask(const char* kind) { send(Json::object().set("t", kind)); }
    void ask(const char* kind, const char* key, int value) { send(Json::object().set("t", kind).set(key, value)); }
    void ask(const char* kind, const char* key, const std::string& value) { send(Json::object().set("t", kind).set(key, value)); }
    // False without a connection.
    bool send(const Json& message);

private:
    void saveToken(const std::string& token);
    static Person person(const Json& j);
    static std::vector<Person> persons(const Json& j);

    Host& host_;
    std::string token_;
    bool open_ = false;
    bool in_ = false;
    bool waiting_ = false;
    int people_ = 0;
    Json cfg_;
    Json me_;
    std::vector<Person> friends_, asks_, asked_, party_, suggested_;
    std::vector<std::string> frames_;
    int partyLeader_ = 0;
    int mostFriends_ = 300;
    std::vector<Json> orders_;
    std::string checkedName_;
    std::string nameAnswer_;
    bool nameIsFree_ = false;
    std::deque<Json> messages_;
};

}  // namespace totoyo
