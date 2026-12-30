#include "game/net_play.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace totoyo {
namespace {

constexpr float kTurn = 6.2831853f;

void put8(std::string* to, int value) { to->push_back(static_cast<char>(static_cast<uint8_t>(value))); }
void put16(std::string* to, int value) {
    put8(to, value & 0xFF);
    put8(to, (value >> 8) & 0xFF);
}
int limited(float value, float least, float most) {
    return static_cast<int>(std::lround(std::isfinite(value) ? std::clamp(value, least, most) : 0.0f));
}
void putPlace(std::string* to, Vec3 at) {
    put16(to, limited(at.x * 32.0f, -32767.0f, 32767.0f));
    put16(to, limited(at.y * 64.0f, -32767.0f, 32767.0f));
    put16(to, limited(at.z * 32.0f, -32767.0f, 32767.0f));
}
void putAngle(std::string* to, float angle) { put16(to, limited(std::remainder(angle, kTurn) * 10000.0f, -32767.0f, 32767.0f)); }

int read16(const uint8_t* from) { return static_cast<int16_t>(static_cast<uint16_t>(from[0] | (from[1] << 8))); }
Vec3 readPlace(const uint8_t* from) {
    return {static_cast<float>(read16(from)) / 32.0f, static_cast<float>(read16(from + 2)) / 64.0f, static_cast<float>(read16(from + 4)) / 32.0f};
}
float readAngle(const uint8_t* from) { return static_cast<float>(read16(from)) / 10000.0f; }
float readSmall(uint8_t value, float parts) { return static_cast<float>(static_cast<int8_t>(value)) / parts; }
int gunIn(int value) { return value >= 0 && value < static_cast<int>(kGunCount) ? value : 0; }

}  // namespace

void NetRecord::write(std::string* to) const {
    put8(to, slot);
    put8(to, static_cast<int>(travel) | (static_cast<int>(stance) << 3) | (aiming || onBoat ? 32 : 0) | (sprinting ? 64 : 0) | (reloading ? 128 : 0));
    put8(to, (healing & 3) | ((pack & 3) << 2) | (there ? 16 : 0) | (onMotorcycle ? 32 : 0) | (static_cast<int>(held) << 6));
    put8(to, gun);
    put8(to, back < 0 ? 255 : back);
    put8(to, limited(std::ceil(health), 0.0f, 255.0f));
    putPlace(to, place);
    put8(to, limited(velocity.x * 2.0f, -127.0f, 127.0f));
    put8(to, limited(velocity.y * 2.0f, -127.0f, 127.0f));
    put8(to, limited(velocity.z * 2.0f, -127.0f, 127.0f));
    putAngle(to, yaw);
    put8(to, limited(pitch * 80.0f, -127.0f, 127.0f));
    put8(to, static_cast<int>(std::lround(std::remainder(heading, kTurn) / kTurn * 256.0f)) & 0xFF);
    put8(to, melee);
    put8(to, packDesign);
}

NetRecord NetRecord::read(const uint8_t* b) {
    NetRecord r;
    r.slot = b[0];
    r.travel = static_cast<Travel>(std::min(b[1] & 7, static_cast<int>(Travel::kDriving)));
    r.stance = static_cast<Stance>(std::min((b[1] >> 3) & 3, static_cast<int>(Stance::kProne)));
    r.aiming = (b[1] & 32) != 0;
    r.sprinting = (b[1] & 64) != 0;
    r.reloading = (b[1] & 128) != 0;
    r.healing = std::min(b[2] & 3, 2);
    r.pack = (b[2] >> 2) & 3;
    r.there = (b[2] & 16) != 0;
    r.onMotorcycle = (b[2] & 32) != 0;
    // Nobody aims while driving, so that place tells of a boat.
    r.onBoat = r.travel == Travel::kDriving && r.aiming;
    r.aiming = r.aiming && !r.onBoat;
    r.held = static_cast<Slot>(b[2] >> 6);
    r.gun = gunIn(b[3]);
    r.back = b[4] == 255 ? -1 : gunIn(b[4]);
    r.health = b[5];
    r.place = readPlace(b + 6);
    r.velocity = {readSmall(b[12], 2.0f), readSmall(b[13], 2.0f), readSmall(b[14], 2.0f)};
    r.yaw = readAngle(b + 15);
    r.pitch = readSmall(b[17], 80.0f);
    r.heading = std::remainder(static_cast<float>(b[18]) / 256.0f * kTurn, kTurn);
    r.melee = gunIn(b[19]);
    r.packDesign = b[20];
    return r;
}

std::string NetEvent::write() const {
    std::string to;
    put8(&to, 2);
    put8(&to, kind);
    switch (kind) {
        case kShot:
        case kThrow:
            put8(&to, a);
            put8(&to, kind == kShot ? gun : limited(power * 255.0f, 0.0f, 255.0f));
            putPlace(&to, place);
            putAngle(&to, yaw);
            putAngle(&to, pitch);
            break;
        case kHit:
            put8(&to, a);
            put8(&to, b);
            put16(&to, limited(damage * 8.0f, 1.0f, 65535.0f));
            put8(&to, flags);
            put8(&to, gun);
            putPlace(&to, place);
            break;
        case kHelp:
            put8(&to, a);
            put8(&to, b);
            put8(&to, flags);
            break;
        case kFollow:
            put8(&to, a);
            put8(&to, b);
            break;
        case kKnock:
        case kDown:
            put8(&to, a);
            put8(&to, b);
            put8(&to, gun);
            put8(&to, flags);
            break;
        case kLoot:
            put16(&to, id);
            put8(&to, static_cast<int>(loot));
            put8(&to, taken ? 1 : 0);
            put16(&to, amount);
            put8(&to, gun < 0 ? 255 : gun);
            putPlace(&to, place);
            break;
        case kOpen: put8(&to, a); break;
        case kDoor:
            put16(&to, id);
            put8(&to, flags);
            break;
        case kDance:
            put8(&to, a);
            put8(&to, amount);
            break;
        case kMark:
            put8(&to, a);
            put8(&to, flags);
            putPlace(&to, place);
            break;
        case kChat:
            put8(&to, flags);
            to += text;
            break;
        case kHeal:
            put8(&to, a);
            put8(&to, limited(damage, 0.0f, 40.0f));
            break;
        case kCar:
            put8(&to, a);
            put8(&to, b);
            putPlace(&to, place);
            putAngle(&to, yaw);
            put8(&to, limited(speed * 2.0f, -127.0f, 127.0f));
            put8(&to, limited(steer * 100.0f, -127.0f, 127.0f));
            break;
        default: break;
    }
    return to;
}

bool NetEvent::read(const uint8_t* data, std::size_t size, NetEvent* to) {
    if (size < 1) {
        return false;
    }
    NetEvent e;
    e.kind = data[0];
    const uint8_t* b = data + 1;
    constexpr int kSlots = NetPlay::kSlots;
    const auto has = [size](std::size_t bytes) { return size == bytes + 1; };
    switch (e.kind) {
        case kShot:
            if (!has(12) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.gun = gunIn(b[1]);
            e.place = readPlace(b + 2);
            e.yaw = readAngle(b + 8);
            e.pitch = readAngle(b + 10);
            break;
        case kThrow:
            if (!has(12) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.power = static_cast<float>(b[1]) / 255.0f;
            e.place = readPlace(b + 2);
            e.yaw = readAngle(b + 8);
            e.pitch = readAngle(b + 10);
            break;
        case kHit:
            if (!has(12) || b[0] >= kSlots || b[1] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.b = b[1];
            e.damage = static_cast<float>(b[2] | (b[3] << 8)) / 8.0f;
            e.flags = b[4];
            e.gun = gunIn(b[5]);
            e.place = readPlace(b + 6);
            break;
        case kHelp:
        case kFollow:
        case kUp:
            if (!has(e.kind == kHelp ? 3 : 2) || b[0] >= kSlots || b[1] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.b = b[1];
            e.flags = e.kind == kHelp ? b[2] : 0;
            break;
        case kKnock:
        case kDown:
            if (!has(4) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.b = b[1];
            e.gun = gunIn(b[2]);
            e.flags = b[3];
            break;
        case kLoot:
            if (!has(13) || b[2] >= kLootCount) {
                return false;
            }
            e.id = b[0] | (b[1] << 8);
            e.loot = static_cast<Loot>(b[2]);
            e.taken = b[3] != 0;
            e.amount = std::min(read16(b + 4), 999);
            e.gun = b[6] == 255 ? -1 : gunIn(b[6]);
            e.place = readPlace(b + 7);
            if (e.amount < 0 || (isGun(e.loot) && lootOf(gunOf(e.gun < 0 ? firstGunOf(e.loot) : e.gun).slot) != e.loot)) {
                return false;
            }
            break;
        case kOpen:
            if (!has(1)) {
                return false;
            }
            e.a = b[0];
            break;
        case kDance:
            if (!has(2) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.amount = b[1];
            break;
        case kMark:
            if (!has(8) || b[0] >= kSlots || b[1] > 1) {
                return false;
            }
            e.a = b[0];
            e.flags = b[1];
            e.place = readPlace(b + 2);
            break;
        case kChat:
            if (size < 4 || size > 100 || b[0] > 1 || b[1] >= kSlots) {
                return false;
            }
            e.flags = b[0];
            e.a = b[1];
            for (std::size_t i = 3; i < size; ++i) {
                e.text += data[i] >= 32 && data[i] < 127 ? static_cast<char>(data[i]) : ' ';
            }
            break;
        case kDoor:
            if (!has(3) || b[2] > 2) {
                return false;
            }
            e.id = b[0] | (b[1] << 8);
            e.flags = b[2];
            break;
        case kHeal:
            if (!has(2) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.damage = b[1];
            break;
        case kCar:
            if (!has(12) || b[1] >= kSlots) {
                return false;
            }
            e.a = b[0];
            e.b = b[1];
            e.place = readPlace(b + 2);
            e.yaw = readAngle(b + 8);
            e.speed = readSmall(b[10], 2.0f);
            e.steer = readSmall(b[11], 100.0f);
            break;
        case kHost:
        case kWin:
            if (!has(1) || b[0] >= kSlots) {
                return false;
            }
            e.a = b[0];
            break;
        case kBegin: break;
        default: return false;
    }
    *to = e;
    return true;
}

void NetPlay::begin(const Json& room) {
    *this = NetPlay();
    on_ = true;
    room_ = room["id"].number();
    seed_ = static_cast<uint32_t>(std::max(1, room["seed"].number()));
    const int team = room["team"].number();
    teamSize_ = team == 2 || team == 4 ? team : 1;
    level_ = std::clamp(room["level"].number(), 0, 2);
    map_ = room["map"].text();
    mySlot_ = std::clamp(room["slot"].number(), 0, kSlots - 1);
    offset_ = static_cast<double>(room["time"].number()) / 1000.0;
    lastVoice_.fill(-1);
    refresh(room);
    refreshed_ = false;
}

void NetPlay::refresh(const Json& room) {
    host_ = std::clamp(room["host"].number(), 0, kSlots - 1);
    begun_ = begun_ || room["begun"].yes();
    seats_ = {};
    for (const Json& who : room["who"].list()) {
        const int slot = who["s"].number();
        if (slot >= 0 && slot < kSlots) {
            seats_[static_cast<std::size_t>(slot)] = {true, who["n"].text().substr(0, 16), who["l"].text(), who["p"].number(), who["id"].number()};
        }
    }
    dead_.clear();
    for (const Json& slot : room["dead"].list()) {
        dead_.push_back(slot.number());
    }
    low_.clear();
    for (const Json& who : room["low"].list()) {
        low_.emplace_back(who["s"].number(), who["by"].number());
    }
    refreshed_ = true;
}

int NetPlay::humans() const {
    return static_cast<int>(std::count_if(seats_.begin(), seats_.end(), [](const Seat& s) { return s.human; }));
}

int NetPlay::teamOf(int slot) const {
    const int mine = mySlot_ / teamSize_;
    const int team = slot / teamSize_;
    return team == mine ? 0 : team == 0 ? mine : team;
}

bool NetPlay::feed(const std::string& frame) {
    const auto* b = reinterpret_cast<const uint8_t*>(frame.data());
    if (frame.size() < 2 || b[0] > 3) {
        return false;
    }
    if (!on_) {
        return true;
    }
    if (b[0] == 3) {
        // Who may hear it, who speaks, a counter and the sound.
        if (frame.size() > 4 && b[1] <= 1 && b[2] < kSlots && b[2] != mySlot_) {
            int& last = lastVoice_[b[2]];
            if (last != b[3] && voices_.size() < 60) {
                last = b[3];
                voices_.push_back({b[2], b[1] == 1, frame.substr(4)});
            }
        }
        return true;
    }
    if (b[0] == 2) {
        NetEvent event;
        if (events_.size() < 2000 && NetEvent::read(b + 1, frame.size() - 1, &event)) {
            events_.push_back(event);
        }
        return true;
    }
    if (frame.size() < 6 || frame.size() < 6 + b[5] * NetRecord::kBytes) {
        return true;
    }
    const auto millis = static_cast<int32_t>(static_cast<uint32_t>(b[1]) | (static_cast<uint32_t>(b[2]) << 8) | (static_cast<uint32_t>(b[3]) << 16) | (static_cast<uint32_t>(b[4]) << 24));
    const double time = static_cast<double>(millis) / 1000.0;
    // The fastest frames tell the time best. Slow ones only move it a little.
    const double offset = time - now_;
    offset_ = !timed_ || offset > offset_ || offset < offset_ - 3.0 ? offset : offset_ + (offset - offset_) * 0.01;
    timed_ = true;
    for (int i = 0; i < b[5]; ++i) {
        const NetRecord record = NetRecord::read(b + 6 + static_cast<std::size_t>(i) * NetRecord::kBytes);
        if (record.slot >= kSlots || record.slot == mySlot_) {
            continue;
        }
        std::deque<Shot>& list = shots_[static_cast<std::size_t>(record.slot)];
        if (!list.empty() && time < list.back().time) {
            list.clear();  // the clock began again
        }
        list.push_back({time, record});
        while (list.size() > 14) {
            list.pop_front();
        }
    }
    return true;
}

void NetPlay::sendVoice(bool all, uint8_t count, const std::string& sound) {
    std::string to;
    put8(&to, 3);
    put8(&to, all ? 1 : 0);
    put8(&to, count);
    out_.push_back(to + sound);
}

bool NetPlay::takeVoice(Voice* voice) {
    if (voices_.empty()) {
        return false;
    }
    *voice = std::move(voices_.front());
    voices_.pop_front();
    return true;
}

bool NetPlay::takeEvent(NetEvent* event) {
    if (events_.empty()) {
        return false;
    }
    *event = events_.front();
    events_.pop_front();
    return true;
}

double NetPlay::silentFor(int slot) const {
    const std::deque<Shot>& list = shots_[static_cast<std::size_t>(slot)];
    return list.empty() ? 1e9 : clock() - list.back().time;
}

bool NetPlay::sample(int slot, NetRecord* to) const {
    const std::deque<Shot>& list = shots_[static_cast<std::size_t>(slot)];
    if (list.empty()) {
        return false;
    }
    const double at = clock() - kBehind;
    if (at >= list.back().time || list.size() == 1) {
        // Nothing new yet: go on the same way for a short time.
        *to = list.back().record;
        const auto ahead = static_cast<float>(std::clamp(at - list.back().time, 0.0, 0.25));
        const Vec3 way = to->velocity * ahead;
        to->place = to->place + (to->travel == Travel::kGround || to->travel == Travel::kSwimming ? Vec3{way.x, 0.0f, way.z} : way);
        return true;
    }
    std::size_t i = list.size() - 1;
    while (i > 0 && list[i - 1].time > at) {
        --i;
    }
    if (i == 0) {
        *to = list.front().record;
        return true;
    }
    const Shot& a = list[i - 1];
    const Shot& b = list[i];
    const auto t = static_cast<float>(std::clamp((at - a.time) / std::max(0.001, b.time - a.time), 0.0, 1.0));
    *to = t < 0.5f ? a.record : b.record;
    const Vec3 gap = b.record.place - a.record.place;
    // Far jumps, like getting out of a car, are shown at once.
    if (length(gap) < 9.0f + 60.0f * static_cast<float>(b.time - a.time)) {
        to->place = a.record.place + gap * t;
    }
    const auto turn = [t](float from, float end) { return std::remainder(from + std::remainder(end - from, kTurn) * t, kTurn); };
    to->yaw = turn(a.record.yaw, b.record.yaw);
    to->heading = turn(a.record.heading, b.record.heading);
    to->pitch = a.record.pitch + (b.record.pitch - a.record.pitch) * t;
    to->velocity = a.record.velocity + (b.record.velocity - a.record.velocity) * t;
    return true;
}

void NetPlay::send(const std::vector<NetRecord>& records) {
    std::string frame;
    put8(&frame, 1);
    put8(&frame, static_cast<int>(records.size()));
    for (const NetRecord& r : records) {
        r.write(&frame);
    }
    out_.push_back(std::move(frame));
}

}  // namespace totoyo
