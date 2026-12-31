#include "game/inventory.h"

#include <algorithm>

namespace totoyo {

int Inventory::count(Loot loot) const {
    switch (loot) {
        case Loot::kMainGun: return (owns(Slot::kMain) ? 1 : 0) + (owns(Slot::kSecond) ? 1 : 0);
        case Loot::kSideGun: return owns(Slot::kSide) ? 1 : 0;
        case Loot::kMeleeGun: return gun(Slot::kMelee) != kFistsId ? 1 : 0;
        case Loot::kGrenade: return grenades_;
        case Loot::kMedkit: return medkits_;
        case Loot::kDrink: return drinks_;
        case Loot::kBackpack: return pack_;
        case Loot::kScope: {
            int sum = 0;
            for (int i = 0; i <= kBestScope; ++i) {
                sum += scopes(i);
            }
            return sum;
        }
        default: return spareOf(ammoOf(loot));
    }
}

int Inventory::used() const {
    int sum = 0;
    for (std::size_t i = 0; i < kLootCount; ++i) {
        const auto loot = static_cast<Loot>(i);
        sum += count(loot) * spaceOf(loot);
    }
    return sum;
}

int Inventory::room(Loot loot, int amount, int gun) const {
    if (isGun(loot)) {
        const int wanted = gun < 0 ? firstGunOf(loot) : gun;
        if (loot == Loot::kMainGun) {
            return (owns(Slot::kMain) && this->gun(Slot::kMain) == wanted) || (owns(Slot::kSecond) && this->gun(Slot::kSecond) == wanted) ? 0 : 1;
        }
        return count(loot) == 0 || gun_[index(slotOf(loot))] != wanted ? 1 : 0;
    }
    if (loot == Loot::kBackpack) {
        return amount > pack_ ? 1 : 0;
    }
    if (loot == Loot::kScope) {
        return scopes(scopeOf(amount)) < kMostSame ? 1 : 0;
    }
    return std::clamp((space() - used()) / spaceOf(loot), 0, amount);
}

bool Inventory::canSight(int sight) const {
    if (!isLarge(current_) || !owns(current_) || !scopeFits(gun(), sight)) {
        return false;
    }
    return mounted_[index(current_)] == sight || builtIn(gun()) == sight || loose_[static_cast<std::size_t>(sight)] > 0;
}

int Inventory::sightCount() const {
    int sum = 0;
    for (int i = 0; i <= kBestScope; ++i) {
        sum += canSight(i) ? 1 : 0;
    }
    return sum;
}

bool Inventory::mount(Slot slot, int scope) {
    if (!isLarge(slot) || !owns(slot) || !scopeFits(gun(slot), scope)) {
        return false;
    }
    if (mounted_[index(slot)] == scope) {
        return true;
    }
    int& have = loose_[static_cast<std::size_t>(scope)];
    if (have == 0) {
        // The other gun has it. It comes over, and that one gives nothing back.
        const Slot other = slot == Slot::kMain ? Slot::kSecond : Slot::kMain;
        if (mounted_[index(other)] != scope) {
            return false;
        }
        unmount(other);
    }
    unmount(slot);
    --have;
    mounted_[index(slot)] = scope;
    return true;
}

void Inventory::unmount(Slot slot) {
    if (isLarge(slot) && mounted_[index(slot)] != kNoSight) {
        ++loose_[static_cast<std::size_t>(mounted_[index(slot)])];
        mounted_[index(slot)] = kNoSight;
    }
}

void Inventory::setSight(int sight) {
    if (!canSight(sight)) {
        return;
    }
    if (loose_[static_cast<std::size_t>(sight)] == 0 && mounted_[index(current_)] != sight) {
        unmount(current_);  // back to the one that is built in
    } else {
        mount(current_, sight);
    }
}

void Inventory::nextSight() {
    for (int i = 1; i <= kBestScope + 1; ++i) {
        const int next = (sight() + i) % (kBestScope + 1);
        if (canSight(next)) {
            setSight(next);
            return;
        }
    }
}

// The strongest scope that a gun gets by itself. On a rifle that is x4, or nobody would find an enemy.
static int usualSight(int gun) { return mostSight(gun) == Inventory::kBestScope ? Inventory::kBestScope : std::min(mostSight(gun), 3); }

// A new gun gets the best scope from the bag.
void Inventory::fitSight(Slot slot) {
    const int id = gun(slot);
    if (!takesScope(id)) {
        return;
    }
    for (int i = usualSight(id); i > builtIn(id) && i >= 0; --i) {
        if (loose_[static_cast<std::size_t>(i)] > 0) {
            mount(slot, i);
            return;
        }
    }
    for (int i = usualSight(id) + 1; i <= mostSight(id); ++i) {
        if (loose_[static_cast<std::size_t>(i)] > 0) {
            mount(slot, i);
            return;
        }
    }
}

// A scope that was just found goes on the gun in the hands if it is better there, then on the other one.
void Inventory::useScope(int kind) {
    const Slot first = current_ == Slot::kSecond ? Slot::kSecond : Slot::kMain;
    for (const Slot slot : {first, first == Slot::kMain ? Slot::kSecond : Slot::kMain}) {
        const int now = sight(slot);
        if (owns(slot) && scopeFits(gun(slot), kind) && (now == kNoSight || (kind > now && kind <= usualSight(gun(slot))))) {
            mount(slot, kind);
            return;
        }
    }
}

int Inventory::take(Loot loot, int amount, int gun) {
    const int taken = room(loot, amount, gun);
    if (taken == 0) {
        return 0;
    }
    switch (loot) {
        case Loot::kMainGun:
        case Loot::kSideGun:
        case Loot::kMeleeGun: {
            const Slot slot = placeFor(loot);
            const std::size_t i = index(slot);
            const bool had = count(loot) > 0;
            gun_[i] = gun < 0 ? firstGunOf(loot) : gun;
            owned_[i] = true;
            loaded_[i] = std::clamp(amount, 0, gunOf(gun_[i]).magazine);
            if (isLarge(slot)) {
                unmount(slot);  // the scope of the old gun stays here
                fitSight(slot);
            }
            if (slot == current_) {
                reload_ = 0.0f;
                wait_ = 0.30f;
            } else if (slot < current_ && !had) {
                // A better weapon goes straight into the hands.
                select(slot);
            }
            break;
        }
        case Loot::kGrenade: grenades_ += taken; break;
        case Loot::kMedkit: medkits_ += taken; break;
        case Loot::kDrink: drinks_ += taken; break;
        case Loot::kBackpack: pack_ = std::min(amount, kBestPack); break;
        case Loot::kScope:
            ++loose_[static_cast<std::size_t>(scopeOf(amount))];
            useScope(scopeOf(amount));
            break;
        default: spare_[static_cast<std::size_t>(ammoOf(loot))] += taken; break;
    }
    return taken;
}

void Inventory::startWith(int gun) {
    const int id = startsWith(gun) ? gun : kDragonId;
    if (count(Loot::kMainGun) == 0) {
        take(Loot::kMainGun, gunOf(id).magazine, id);
        select(Slot::kMain);
        take(lootOf(gunOf(id).ammo), kStartRounds);
    }
}

int Inventory::drop(Loot loot, int amount) {
    const auto give = [amount](int& have) {
        const int given = std::clamp(amount, 0, have);
        have -= given;
        return given;
    };
    switch (loot) {
        case Loot::kMainGun:
        case Loot::kSideGun:
        case Loot::kMeleeGun: {
            return count(loot) == 0 ? -1 : dropGun(placeOf(loot));
        }
        case Loot::kGrenade: return give(grenades_);
        case Loot::kMedkit:
        case Loot::kDrink:
            if (healing() && healingWith_ == loot) {
                stopHealing();
            }
            return give(loot == Loot::kMedkit ? medkits_ : drinks_);
        case Loot::kScope: {
            // The one in the bag first, then the one on a gun.
            const int kind = scopeOf(amount);
            if (loose_[static_cast<std::size_t>(kind)] == 0) {
                for (const Slot slot : {Slot::kSecond, Slot::kMain}) {
                    if (mounted_[index(slot)] == kind && loose_[static_cast<std::size_t>(kind)] == 0) {
                        unmount(slot);
                    }
                }
            }
            if (loose_[static_cast<std::size_t>(kind)] == 0) {
                return 0;
            }
            --loose_[static_cast<std::size_t>(kind)];
            return amountOf(kind);
        }
        case Loot::kBackpack: return 0;  // only changed for a better one
        default: return give(spare_[static_cast<std::size_t>(ammoOf(loot))]);
    }
}

int Inventory::dropGun(Slot slot) {
    const std::size_t i = index(slot);
    if (!owned_[i] || gun_[i] == kFistsId) {
        return -1;
    }
    const int loaded = loaded_[i];
    loaded_[i] = 0;
    unmount(slot);
    if (slot == Slot::kMelee) {
        gun_[i] = kFistsId;
        return 0;
    }
    owned_[i] = false;
    if (current_ == slot) {
        for (const Slot other : {Slot::kMain, Slot::kSecond, Slot::kSide, Slot::kMelee}) {
            if (select(other)) {
                break;
            }
        }
    }
    return loaded;
}

void Inventory::show(Slot current, int gun, int back, int melee, int pack, float health) {
    owned_ = {current == Slot::kMain || (back >= 0 && current != Slot::kSecond) || current == Slot::kSecond, current == Slot::kSecond || (back >= 0 && current == Slot::kMain), current == Slot::kSide, true};
    gun_[index(Slot::kMain)] = current == Slot::kMain ? gun : back >= 0 ? back : gun_[index(Slot::kMain)];
    gun_[index(Slot::kSecond)] = current == Slot::kSecond ? gun : back >= 0 ? back : gun_[index(Slot::kSecond)];
    if (current == Slot::kSecond && back < 0) {
        owned_[index(Slot::kMain)] = false;
    }
    if (current == Slot::kSide) {
        gun_[index(Slot::kSide)] = gun;
    }
    gun_[index(Slot::kMelee)] = melee;
    current_ = current;
    pack_ = std::clamp(pack, 0, kBestPack);
    health_ = std::clamp(health, 0.0f, kFullHealth);
}

bool Inventory::select(Slot slot) {
    if (!owns(slot) || slot == current_) {
        return false;
    }
    current_ = slot;
    reload_ = 0.0f;
    wait_ = 0.30f;  // bringing it up takes a moment
    return true;
}

bool Inventory::update(float stepSeconds) {
    // May go below 0 by one frame. The next shot takes that into account, so weapons fire
    // equally fast at 30 and at 144 pictures per second.
    wait_ = std::max(-stepSeconds, wait_ - stepSeconds);
    justHealed_ = false;
    if (healing_ > 0.0f) {
        healing_ -= stepSeconds;
        if (healing_ <= 0.0f) {
            healing_ = 0.0f;
            if (healingWith_ == Loot::kMedkit) {
                --medkits_;
                health_ = std::min(kFullHealth, health_ + kMedkitHealth);
            } else {
                --drinks_;
                health_ = std::min(kFullHealth, health_ + kDrinkHealth);
                energy_ = kFullEnergy;
            }
            justHealed_ = true;
        }
    }
    if (endless_) {
        for (std::size_t i = 0; i + 1 < kSlotCount; ++i) {
            const Gun& gun = gunOf(gun_[i]);
            if (owned_[i] && gun.ammo != Ammo::kNone) {
                spare_[static_cast<std::size_t>(gun.ammo)] = std::max(spareOf(gun.ammo), gun.magazine);
            }
        }
    }
    // Knives and star bombs come back one after another, also while something else is in the hands.
    const std::size_t side = index(Slot::kSide);
    const Gun& thrown = gunOf(gun_[side]);
    if (owned_[side] && thrown.recharge > 0.0f && loaded_[side] < thrown.magazine) {
        recharge_ += stepSeconds;
        if (recharge_ >= thrown.recharge * (endless_ ? 0.3f : 1.0f)) {
            recharge_ = 0.0f;
            ++loaded_[side];
        }
    }
    if (reload_ <= 0.0f) {
        return false;
    }
    reload_ -= stepSeconds;
    if (reload_ > 0.0f) {
        return false;
    }
    reload_ = 0.0f;
    int& loaded = loaded_[index(current_)];
    int& spare = spare_[static_cast<std::size_t>(data().ammo)];
    const int moved = std::min(data().magazine - loaded, spare);
    loaded += moved;
    spare -= moved;
    return true;
}

bool Inventory::fire() {
    if (wait_ > 0.0f || reloading() || healing()) {
        return false;
    }
    if (data().magazine > 0) {
        if (loaded_[index(current_)] == 0) {
            startReload();
            return false;
        }
        --loaded_[index(current_)];
    }
    wait_ += data().secondsPerShot;
    return true;
}

bool Inventory::canReload() const {
    return data().magazine > 0 && data().ammo != Ammo::kNone && !reloading() && !healing() &&
           loaded_[index(current_)] < data().magazine && spare(current_) > 0;
}

bool Inventory::startReload() {
    if (!canReload()) {
        return false;
    }
    reload_ = data().reloadSeconds;
    return true;
}

float Inventory::reloadProgress() const {
    return reloading() ? 1.0f - reload_ / data().reloadSeconds : 0.0f;
}

bool Inventory::useGrenade() {
    if (grenades_ == 0 || healing()) {
        return false;
    }
    --grenades_;
    return true;
}

bool Inventory::canHeal(Loot with) const {
    const bool needed = health_ < kFullHealth || (with == Loot::kDrink && energy_ < kFullEnergy);
    return (with == Loot::kMedkit || with == Loot::kDrink) && count(with) > 0 && needed && !low_ && !healing() &&
           !reloading();
}

bool Inventory::startHealing(Loot with) {
    if (!canHeal(with)) {
        return false;
    }
    healingWith_ = with;
    healing_ = with == Loot::kMedkit ? kMedkitSeconds : kDrinkSeconds;
    return true;
}

void Inventory::hurt(float damage) {
    health_ = std::max(0.0f, health_ - damage);
}

bool Inventory::spendEnergy(float amount) {
    energy_ = std::max(0.0f, energy_ - amount);
    return energy_ > 0.0f;
}

void Inventory::restEnergy(float amount) {
    energy_ = std::min(kFullEnergy, energy_ + amount);
}

}  // namespace totoyo
