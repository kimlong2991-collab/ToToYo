// The part of a match that talks with other phones.
#include <algorithm>
#include <cmath>

#include "game/match.h"
#include "scenes/dances.h"

namespace totoyo {
namespace {

constexpr float kStatesEach = 1.0f / 13.0f;  // seconds between two frames with places
constexpr double kWorldStep = 0.05;          // the zone and the stars move in steps that are the same on all phones

Vec3 lookOf(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

float yawOf(Vec3 way) { return std::atan2(way.x, -way.z); }
float pitchOf(Vec3 way) { return std::asin(std::clamp(way.y, -1.0f, 1.0f)); }

}  // namespace

void Match::startOnline(NetPlay* net) {
    begin(net->seed(), net);
    for (Bot& bot : bots_.list()) {
        if (bot.human) {
            const auto fighter = static_cast<int>(&bot - bots_.list().data()) + 1;
            bot.look = MatchModels::lookFor(net_->seats()[static_cast<std::size_t>(net_->slotOf(fighter))].look);
        }
    }
    worldClock_ = 0.0;
    sendIn_ = 0.0f;
    winner_ = false;
    setOwners();
}

void Match::setOwners() {
    std::vector<char> owned(NetPlay::kSlots, 0);
    for (int i = 0; i < NetPlay::kSlots; ++i) {
        owned[static_cast<std::size_t>(i)] = net_->owns(i) ? 1 : 0;
    }
    battle_.setOwned(std::move(owned));
    auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const bool mine = net_->owns(static_cast<int>(i) + 1);
        if (list[i].remote && mine && list[i].alive) {
            bots_.takeOver(i);
        }
        list[i].remote = !mine;
    }
}

void Match::netDown(int fighter, int by, int gun, int flags) {
    NetEvent e;
    e.kind = NetEvent::kDown;
    e.a = net_->slotOf(fighter);
    e.b = by >= 0 ? net_->slotOf(by) : by == -2 ? NetEvent::kByZone : NetEvent::kByNobody;
    e.gun = std::max(0, gun);
    e.flags = flags;
    net_->send(e);
}

void Match::sendHit(const Hit& hit) {
    NetEvent e;
    e.kind = NetEvent::kHit;
    e.a = net_->slotOf(hit.by);
    e.b = net_->slotOf(hit.victim);
    // Bots do less damage to people, and fights between bots take a little longer.
    const bool byBot = hit.by != 0;
    const bool toHuman = bots_.list()[static_cast<std::size_t>(hit.victim - 1)].human;
    e.damage = hit.damage * (!byBot ? 1.0f : toHuman ? battle_.botDamage() : 0.6f);
    e.gun = std::max(0, hit.gun);
    e.flags = (hit.head ? NetEvent::kHead : 0) | (hit.grenade ? NetEvent::kGrenade : 0) | (hit.vehicle ? NetEvent::kVehicle : 0);
    e.place = hit.place;
    net_->send(e);
}

void Match::happened(const NetEvent& e) {
    const int who = e.a < NetPlay::kSlots ? net_->fighterOf(e.a) : -1;
    auto& list = bots_.list();
    const auto bot = [&](int fighter) -> Bot* { return fighter > 0 && fighter <= static_cast<int>(list.size()) ? &list[static_cast<std::size_t>(fighter - 1)] : nullptr; };
    switch (e.kind) {
        case NetEvent::kBegin:
            net_->setBegun();
            break;
        case NetEvent::kHost:
            net_->setHost(e.a);
            setOwners();
            break;
        case NetEvent::kShot:
            if (Bot* b = bot(who); b != nullptr && b->alive) {
                const bool melee = gunOf(e.gun).fire == Fire::kMelee;
                const Vec3 way = lookOf(e.yaw, e.pitch);
                battle_.shoot(here(), who, e.gun, e.place, way, e.place, cues_);
                bots_.noteShot(static_cast<std::size_t>(who - 1), melee, false);
                if (!melee && phase_ == Phase::kPlaying) {
                    bots_.hear(e.place, who);
                }
            }
            break;
        case NetEvent::kThrow:
            if (bot(who) != nullptr) {
                battle_.throwGrenade(who, e.place, lookOf(e.yaw, e.pitch), cues_, e.power);
                bots_.noteShot(static_cast<std::size_t>(who - 1), false, true);
            }
            break;
        case NetEvent::kHit: {
            const int victim = net_->fighterOf(e.b);
            if (phase_ != Phase::kPlaying || !net_->owns(victim)) {
                break;
            }
            Hit hit;
            hit.by = who;
            hit.victim = victim;
            hit.damage = e.damage;
            hit.head = (e.flags & NetEvent::kHead) != 0;
            hit.grenade = (e.flags & NetEvent::kGrenade) != 0;
            hit.vehicle = (e.flags & NetEvent::kVehicle) != 0;
            hit.gun = e.gun;
            hit.place = e.place;
            if (victim == 0) {
                if (!finished()) {
                    battle_.hurtBy(hit, cues_);
                }
            } else {
                takeHit(hit, 1.0f);
            }
            break;
        }
        case NetEvent::kDown: {
            const int by = e.b < NetPlay::kSlots ? net_->fighterOf(e.b) : -1;
            const std::string name = by >= 0 ? nameOf(by) : e.b == NetEvent::kByZone ? "Zone" : e.b == NetEvent::kByLeft ? "Left" : "";
            if (who == 0) {
                // The server took this player out, for example because no friend is left who could help.
                if (!finished()) {
                    playerOut(by > 0 ? by : e.b == NetEvent::kByZone ? -2 : -1, e.gun, e.flags, false);
                }
                break;
            }
            Bot* b = bot(who);
            if (b == nullptr || !b->alive) {
                break;
            }
            if (!b->remote) {
                Bots::leaveThings(b->bag, b->body.position(), here(), battle_);
            }
            bots_.setDown(static_cast<std::size_t>(who - 1));
            const Vec3 place = b->body.position() + Vec3{0.0f, 1.0f, 0.0f};
            if (by == 0) {
                countKnockout(b->name, (e.flags & NetEvent::kHead) != 0);
                burst(place, dropStyle_, 14, 3.5f);
            }
            cues_.push_back({Sound::kTargetDown, 1.0f, true, place});
            feed_.push_back({name, b->name, iconFor(e.gun, (e.flags & NetEvent::kGrenade) != 0, (e.flags & NetEvent::kVehicle) != 0), by == 0 ? 1 : 0, 0.0f, (e.flags & NetEvent::kHead) != 0});
            break;
        }
        case NetEvent::kKnock:
        case NetEvent::kHelp:
        case NetEvent::kUp: takeKnock(e); break;
        case NetEvent::kDance:
            if (Bot* b = bot(who); b != nullptr && b->remote && b->alive) {
                bots_.dance(static_cast<std::size_t>(who - 1), std::min(e.amount, static_cast<int>(kDanceCount)) - 1, 0.0f, 9.0f);
            }
            break;
        case NetEvent::kMark: takeTarget(e); break;
        case NetEvent::kFollow: takeFollow(e); break;
        case NetEvent::kChat:
            if (talk_ != nullptr) {
                talk_->hear(e.a, e.flags != 0, e.text);
            }
            break;
        case NetEvent::kLoot:
            if (phase_ == Phase::kPlaying) {
                battle_.setLoot({e.loot, e.amount, e.place, e.taken, e.gun, e.id});
            }
            break;
        case NetEvent::kOpen:
            airdrops_.openedByOther(static_cast<std::size_t>(e.a));
            break;
        case NetEvent::kDoor:
            if (phase_ == Phase::kPlaying && e.id < static_cast<int>(here().doors().size())) {
                changeDoor(static_cast<std::size_t>(e.id), static_cast<DoorState>(e.flags), {}, false);
            }
            break;
        case NetEvent::kHeal:
            if (who == 0 && !finished()) {
                battle_.bag().heal(e.damage);
            } else if (Bot* b = bot(who); b != nullptr && !b->remote) {
                b->bag.heal(e.damage);
            }
            break;
        case NetEvent::kCar:
            if (e.a < static_cast<int>(vehicles_.size()) && e.a != driving_) {
                netCars_.resize(vehicles_.size());
                netCars_[static_cast<std::size_t>(e.a)] = {net_->clock(), e.place, e.yaw, e.speed, e.steer};
            }
            break;
        case NetEvent::kWin:
            // Counted in the seats of the server, where the own team is not always the first.
            winner_ = net_->teamOf(e.a * net_->teamSize()) == 0;
            overForAll_ = true;
            break;
        default: break;
    }
}

// The way that a match of others goes on, before the own step.
void Match::updateNet(float stepSeconds) {
    net_->tick(stepSeconds);
    NetEvent event;
    while (net_->takeEvent(&event)) {
        // Hits and shots before the plane belong to the waiting island.
        happened(event);
    }
    if (net_->takeRefresh()) {
        refreshSeats();
    }
    // A lost "is out" message would leave somebody alive on the server, and then it never names a winner.
    // So this phone says it again for its own, one every quarter second. The server ignores what it knows.
    repeatDown_ -= stepSeconds;
    if (phase_ == Phase::kPlaying && repeatDown_ <= 0.0f) {
        repeatDown_ = 0.25f;
        const int all = static_cast<int>(bots_.list().size()) + 1;
        for (int i = 0; i < all; ++i) {
            repeatAt_ = (repeatAt_ + 1) % all;
            const bool out = repeatAt_ == 0 ? eliminated_
                                            : !bots_.list()[static_cast<std::size_t>(repeatAt_ - 1)].alive && !bots_.list()[static_cast<std::size_t>(repeatAt_ - 1)].remote &&
                                                  net_->owns(repeatAt_);
            if (out) {
                netDown(repeatAt_, -1, 0, 0);
                break;
            }
        }
    }
    auto& list = bots_.list();
    NetRecord record;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const int slot = net_->slotOf(static_cast<int>(i) + 1);
        if (!list[i].remote || !list[i].alive) {
            continue;
        }
        if (net_->sample(slot, &record)) {
            // Places from the waiting island mean nothing on the big one.
            if (phase_ == Phase::kPlaying && net_->clock() - net_->silentFor(slot) < 0.0) {
                continue;
            }
            bots_.mirror(i, record, stepSeconds);
        } else if (phase_ == Phase::kWaiting) {
            list[i].there = false;
        }
    }
}

void Match::refreshSeats() {
    auto& list = bots_.list();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const int slot = net_->slotOf(static_cast<int>(i) + 1);
        const NetPlay::Seat& seat = net_->seats()[static_cast<std::size_t>(slot)];
        Bot& bot = list[i];
        if (seat.human && !bot.human) {
            bot.name = seat.name;
            bot.human = true;
            bot.there = false;
            bot.look = MatchModels::lookFor(seat.look);
        } else if (!seat.human && bot.human && phase_ == Phase::kWaiting) {
            bot.human = false;  // went away before the match, a bot sits there again
        }
    }
    for (const int slot : net_->dead()) {
        const int fighter = net_->fighterOf(std::clamp(slot, 0, NetPlay::kSlots - 1));
        if (fighter == 0 && !finished() && phase_ == Phase::kPlaying) {
            giveUp();
        }
        if (fighter > 0 && list[static_cast<std::size_t>(fighter - 1)].alive) {
            bots_.setDown(static_cast<std::size_t>(fighter - 1));
        }
    }
    if (phase_ == Phase::kPlaying) {
        refreshKnocks();
    }
    setOwners();
}

NetRecord Match::recordOf(int fighter) const {
    NetRecord r;
    r.slot = net_->slotOf(fighter);
    const Bot* bot = fighter > 0 ? &bots_.list()[static_cast<std::size_t>(fighter - 1)] : nullptr;
    const Player& body = bot != nullptr ? bot->body : player_;
    const Inventory& bag = bot != nullptr ? bot->bag : battle_.bag();
    r.travel = body.travel();
    r.stance = body.stance();
    r.sprinting = body.sprinting();
    r.place = body.position();
    r.velocity = body.velocity();
    r.heading = body.heading();
    r.yaw = bot != nullptr ? bot->yaw : yaw_;
    r.pitch = bot != nullptr ? bot->pitch : pitch_;
    r.aiming = bot != nullptr ? bot->pose.ready > 0.5f : pose_.ready > 0.5f;
    r.there = bot == nullptr || bot->there;
    r.reloading = bag.reloading();
    const bool helps = bot != nullptr ? bot->helping >= 0 : this->helps() >= 0;
    r.healing = helps ? 1 : !bag.healing() ? 0 : bag.healingWith() == Loot::kMedkit ? 1 : 2;
    r.pack = bag.packLevel();
    r.held = bag.current();
    r.gun = bag.gun();
    r.back = bag.backGun();
    r.melee = bag.gun(Slot::kMelee);
    r.packDesign = static_cast<int>(bot != nullptr ? bot->packDesign : packDesign_);
    r.health = bag.health();
    r.onBoat = bot == nullptr && driving() != nullptr && driving()->kind() == Vehicle::Kind::kBoat;
    return r;
}

// After the own step: what the others have to know.
void Match::sendNet(float stepSeconds) {
    for (const Battle::Deed& deed : battle_.takeDeeds()) {
        NetEvent e;
        e.kind = deed.gun < 0 ? NetEvent::kThrow : NetEvent::kShot;
        e.a = net_->slotOf(deed.by);
        e.gun = std::max(0, deed.gun);
        e.power = deed.power;
        e.place = deed.from;
        e.yaw = yawOf(deed.way);
        e.pitch = pitchOf(deed.way);
        net_->send(e);
    }
    for (const std::size_t place : battle_.takeLootChanges()) {
        if (phase_ != Phase::kPlaying || place >= battle_.loot().size()) {
            continue;
        }
        LootItem& item = battle_.lootAt(place);
        if (item.id < 0) {
            item.id = net_->newLootId();
        }
        NetEvent e;
        e.kind = NetEvent::kLoot;
        e.id = item.id;
        e.loot = item.loot;
        e.amount = std::max(0, item.amount);
        e.taken = item.taken;
        e.gun = item.gun;
        e.place = item.place;
        net_->send(e);
    }
    sendIn_ -= stepSeconds;
    if (sendIn_ > 0.0f) {
        return;
    }
    sendIn_ = std::max(sendIn_ + kStatesEach, 0.0f);
    std::vector<NetRecord> records;
    if (!eliminated_) {
        records.push_back(recordOf(0));
    }
    ++sent_;
    for (std::size_t i = 0; i < bots_.list().size(); ++i) {
        const Bot& bot = bots_.list()[i];
        if (!bot.remote && bot.alive && net_->owns(static_cast<int>(i) + 1)) {
            // Bots that no human is near to need fewer frames.
            bool near = false;
            for (const Bot& other : bots_.list()) {
                near = near || (other.human && other.alive && length(other.body.position() - bot.body.position()) < 180.0f);
            }
            if (near || (sent_ + static_cast<int>(i)) % 4 == 0) {
                records.push_back(recordOf(static_cast<int>(i) + 1));
            }
        }
    }
    if (!records.empty()) {
        net_->send(records);
    }
    if (const Vehicle* vehicle = driving(); vehicle != nullptr && phase_ == Phase::kPlaying) {
        NetEvent e;
        e.kind = NetEvent::kCar;
        e.a = driving_;
        e.b = net_->mySlot();
        e.place = vehicle->position();
        e.yaw = vehicle->heading();
        e.speed = vehicle->speed();
        e.steer = vehicle->steer();
        net_->send(e);
    }
}

void Match::giveUp() {
    if (!finished()) {
        endedBy_ = "a lost connection";
        finish(false);
    }
}

bool Match::drivenByOther(std::size_t vehicle) const {
    return net_ != nullptr && vehicle < netCars_.size() && netCars_[vehicle].time > -1e8 && net_->clock() - netCars_[vehicle].time < 0.8;
}

float Match::worldSteps() {
    // How many steps the zone has to go so that it is where it is on all phones.
    const double behind = net_->clock() - worldClock_;
    return behind < kWorldStep ? 0.0f : static_cast<float>(std::floor(behind / kWorldStep));
}

}  // namespace totoyo
