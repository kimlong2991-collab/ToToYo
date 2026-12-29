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
        case Loot::kScope: return scope_;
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
        return amount > scope_ ? 1 : 0;
    }
    return std::clamp((space() - used()) / spaceOf(loot), 0, amount);
}

int Inventory::bestSight() const {
    const int id = gun(isLarge(current_) ? current_ : Slot::kMain);
    return takesScope(id) ? std::max(scope_, gunOf(id).sight) : 0;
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
                sight_ = bestSight();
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
            scope_ = std::min(amount, kBestScope);
            sight_ = bestSight();
            break;
        default: spare_[static_cast<std::size_t>(ammoOf(loot))] += taken; break;
    }
    return taken;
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
        case Loot::kScope:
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
    return (with == Loot::kMedkit || with == Loot::kDrink) && count(with) > 0 && needed && !healing() &&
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
