#include "game/inventory.h"

#include <algorithm>

namespace totoyo {

int Inventory::count(Loot loot) const {
    switch (loot) {
        case Loot::kRifle: return owns(Weapon::kRifle) ? 1 : 0;
        case Loot::kPistol: return owns(Weapon::kPistol) ? 1 : 0;
        case Loot::kRifleAmmo: return spare_[index(Weapon::kRifle)];
        case Loot::kPistolAmmo: return spare_[index(Weapon::kPistol)];
        case Loot::kGrenade: return grenades_;
        case Loot::kMedkit: return medkits_;
        case Loot::kDrink: return drinks_;
        case Loot::kBackpack: return pack_;
        case Loot::kScope: return scope_;
    }
    return 0;
}

int Inventory::used() const {
    int sum = 0;
    for (std::size_t i = 0; i < kLootCount; ++i) {
        const auto loot = static_cast<Loot>(i);
        sum += count(loot) * spaceOf(loot);
    }
    return sum;
}

int Inventory::room(Loot loot, int amount) const {
    if (loot == Loot::kRifle || loot == Loot::kPistol) {
        return count(loot) == 0 ? 1 : 0;
    }
    if (loot == Loot::kBackpack) {
        return amount > pack_ ? 1 : 0;
    }
    if (loot == Loot::kScope) {
        return amount > scope_ ? 1 : 0;
    }
    return std::clamp((space() - used()) / spaceOf(loot), 0, amount);
}

int Inventory::take(Loot loot, int amount) {
    const int taken = room(loot, amount);
    if (taken == 0) {
        return 0;
    }
    switch (loot) {
        case Loot::kRifle:
        case Loot::kPistol: {
            const Weapon weapon = loot == Loot::kRifle ? Weapon::kRifle : Weapon::kPistol;
            owned_[index(weapon)] = true;
            loaded_[index(weapon)] = std::clamp(amount, 0, kWeapons[index(weapon)].magazine);
            // A better weapon goes straight into the hands.
            if (weapon < current_) {
                select(weapon);
            }
            break;
        }
        case Loot::kRifleAmmo: spare_[index(Weapon::kRifle)] += taken; break;
        case Loot::kPistolAmmo: spare_[index(Weapon::kPistol)] += taken; break;
        case Loot::kGrenade: grenades_ += taken; break;
        case Loot::kMedkit: medkits_ += taken; break;
        case Loot::kDrink: drinks_ += taken; break;
        case Loot::kBackpack: pack_ = std::min(amount, kBestPack); break;
        case Loot::kScope: sight_ = scope_ = std::min(amount, kBestScope); break;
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
        case Loot::kRifle:
        case Loot::kPistol: {
            const Weapon weapon = loot == Loot::kRifle ? Weapon::kRifle : Weapon::kPistol;
            if (!owns(weapon)) {
                return -1;
            }
            if (current_ == weapon) {
                const Weapon other = weapon == Weapon::kRifle ? Weapon::kPistol : Weapon::kRifle;
                select(owns(other) ? other : Weapon::kFists);
            }
            owned_[index(weapon)] = false;
            const int loaded = loaded_[index(weapon)];
            loaded_[index(weapon)] = 0;
            return loaded;
        }
        case Loot::kRifleAmmo: return give(spare_[index(Weapon::kRifle)]);
        case Loot::kPistolAmmo: return give(spare_[index(Weapon::kPistol)]);
        case Loot::kGrenade: return give(grenades_);
        case Loot::kMedkit:
        case Loot::kDrink:
            if (healing() && healingWith_ == loot) {
                stopHealing();
            }
            return give(loot == Loot::kMedkit ? medkits_ : drinks_);
        case Loot::kScope:
        case Loot::kBackpack: return 0;  // only changed for a better one
    }
    return 0;
}

bool Inventory::select(Weapon weapon) {
    if (!owns(weapon) || weapon == current_) {
        return false;
    }
    current_ = weapon;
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
    if (reload_ <= 0.0f) {
        return false;
    }
    reload_ -= stepSeconds;
    if (reload_ > 0.0f) {
        return false;
    }
    reload_ = 0.0f;
    int& loaded = loaded_[index(current_)];
    int& spare = spare_[index(current_)];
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
    return data().magazine > 0 && !reloading() && !healing() &&
           loaded_[index(current_)] < data().magazine && spare_[index(current_)] > 0;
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
