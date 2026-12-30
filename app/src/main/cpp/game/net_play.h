#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "core/json.h"
#include "core/vec3.h"
#include "game/inventory.h"
#include "world/player.h"

namespace totoyo {

// How a fighter looks to the others at one moment. 21 bytes on the line, the same as in server/src/room.rs.
struct NetRecord {
    static constexpr std::size_t kBytes = 21;

    int slot = 0;
    Travel travel = Travel::kGround;
    Stance stance = Stance::kStand;
    bool aiming = false;
    bool sprinting = false;
    bool reloading = false;
    bool there = true;
    bool onMotorcycle = false;
    bool onBoat = false;
    int healing = 0;  // 1 medkit, 2 drink
    int pack = 0;
    Slot held = Slot::kMelee;
    int gun = 0;
    int back = -1;
    int melee = 0;
    int packDesign = 0;
    float health = 200.0f;
    Vec3 place;
    Vec3 velocity;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float heading = 0.0f;

    void write(std::string* to) const;
    static NetRecord read(const uint8_t* from);
};

struct NetEvent {
    // Same numbers as in server/src/room.rs.
    enum Kind : uint8_t {
        kShot = 1, kThrow = 2, kHit = 3, kDown = 4, kLoot = 5, kOpen = 6, kHeal = 7, kCar = 8, kDoor = 9, kReady = 10,
        kDance = 11, kChat = 12, kMark = 13, kKnock = 14, kHelp = 15, kUp = 16,
        kHost = 17, kFollow = 18, kWin = 19, kBegin = 20
    };
    static constexpr int kByZone = 254;
    static constexpr int kByLeft = 253;
    static constexpr int kByNobody = 255;
    static constexpr int kHead = 1;
    static constexpr int kGrenade = 2;
    static constexpr int kVehicle = 4;

    uint8_t kind = 0;
    int a = 0;      // who did it. kDown: who is out. kCar: which one
    int b = 0;      // kHit: who was hit. kDown: by whom. kCar: who drives
    int gun = 0;
    // kKnock is like kDown, but friends can still help. kHelp: a lies there, b helps, flags 1 begins and 0 ends.
    // kUp: a stands again, thanks to b. kFollow: a drops together with b, or with nobody if both are the same.
    int flags = 0;  // kDoor: a DoorState
    int id = 0;     // of loot or a door
    int amount = 0;
    Loot loot = Loot::kMedkit;
    bool taken = false;
    float damage = 0.0f;
    float power = 0.65f;  // of a throw
    Vec3 place;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float speed = 0.0f;
    float steer = 0.0f;
    std::string text;     // kChat. flags: 1 for all, 0 for the team. kDance: amount is the style + 1, 0 ends it

    std::string write() const;
    // False if it is damaged.
    static bool read(const uint8_t* data, std::size_t size, NetEvent* to);
};

// One match with other people. It knows who sits where, what arrived and what has to be sent. It does not
// know the rules of the match. "Slot" is the number of a fighter for everybody; on this phone the own one is
// always fighter 0.
class NetPlay {
public:
    static constexpr int kSlots = 32;
    // Others are shown this long after they were there, so that the next step is already known.
    static constexpr double kBehind = 0.13;

    struct Seat {
        bool human = false;
        std::string name;
        std::string look;
        int points = 0;
        int id = 0;
    };

    void begin(const Json& room);
    // The list of players changed, or this phone came back into the match.
    void refresh(const Json& room);
    void end() { on_ = false; }
    bool on() const { return on_; }

    int room() const { return room_; }
    uint32_t seed() const { return seed_; }
    int teamSize() const { return teamSize_; }
    int level() const { return level_; }
    const std::string& map() const { return map_; }
    int mySlot() const { return mySlot_; }
    int host() const { return host_; }
    void setHost(int slot) { host_ = slot; }
    // This phone moves the bots.
    bool hosting() const { return host_ == mySlot_; }
    bool begun() const { return begun_; }
    void setBegun() { begun_ = true; }
    const std::array<Seat, kSlots>& seats() const { return seats_; }
    int humans() const;
    const std::vector<int>& dead() const { return dead_; }
    // Who lies on the ground and can be helped: slot, and by whom.
    const std::vector<std::pair<int, int>>& low() const { return low_; }
    bool takeRefresh() { const bool was = refreshed_; refreshed_ = false; return was; }

    int fighterOf(int slot) const { return slot == mySlot_ ? 0 : slot < mySlot_ ? slot + 1 : slot; }
    int slotOf(int fighter) const { return fighter == 0 ? mySlot_ : fighter <= mySlot_ ? fighter - 1 : fighter; }
    // This phone decides about this fighter.
    bool owns(int fighter) const { return fighter == 0 || (hosting() && !seats_[static_cast<std::size_t>(slotOf(fighter))].human); }
    // The own team is always 0 on this phone.
    int teamOf(int slot) const;

    // Everything below runs on the clock of the match.
    void tick(float stepSeconds) { now_ += stepSeconds; }
    // Seconds since the plane started. Below 0 while everybody waits.
    double clock() const { return now_ + offset_; }

    // A frame of the server. False if it was none of a match.
    bool feed(const std::string& frame);
    bool takeEvent(NetEvent* event);
    // Where somebody is right now. False if nothing is known.
    bool sample(int slot, NetRecord* to) const;
    double silentFor(int slot) const;

    // Pieces of voice, see audio/voice.h.
    struct Voice {
        int slot = 0;
        bool all = false;
        std::string sound;
    };
    void sendVoice(bool all, uint8_t count, const std::string& sound);
    bool takeVoice(Voice* voice);

    void send(const NetEvent& event) { out_.push_back(event.write()); }
    void send(const std::vector<NetRecord>& records);
    std::vector<std::string> takeOut() { return std::exchange(out_, {}); }
    // A number for something new on the ground that no other phone uses.
    int newLootId() { return 4096 + mySlot_ * 1024 + (nextLoot_++ % 1024); }

private:
    struct Shot {
        double time = 0.0;
        NetRecord record;
    };

    bool on_ = false;
    bool begun_ = false;
    bool refreshed_ = false;
    int room_ = 0;
    uint32_t seed_ = 1;
    int teamSize_ = 1;
    int level_ = 0;
    std::string map_;
    int mySlot_ = 0;
    int host_ = 0;
    int nextLoot_ = 0;
    std::array<Seat, kSlots> seats_;
    std::vector<int> dead_;
    std::vector<std::pair<int, int>> low_;
    double now_ = 0.0;
    double offset_ = 0.0;
    bool timed_ = false;
    std::array<std::deque<Shot>, kSlots> shots_;
    std::deque<NetEvent> events_;
    std::deque<Voice> voices_;
    std::array<int, kSlots> lastVoice_{};
    std::vector<std::string> out_;
};

}  // namespace totoyo
