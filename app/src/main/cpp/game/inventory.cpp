#include "game/inventory.h"

#include <algorithm>

namespace totoyo {

int Inventory::mostSpare(Weapon weapon) const {
    switch (weapon) {
        case Weapon::kRifle: return backpack_ ? 240 : 120;
        case Weapon::kPistol: return backpack_ ? 120 : 60;
        case Weapon::kFists: return 0;
    }
    return 0;
}

bool Inventory::wants(Loot loot, int amount) const {
    Inventory copy = *this;
    return copy.take(loot, amount) > 0;
}

int Inventory::take(Loot loot, int amount) {
    const auto fill = [amount](int& have, int most) {
        const int taken = std::clamp(most - have, 0, amount);
        have += taken;
        return taken;
    };
    switch (loot) {
        case Loot::kRifle:
        case Loot::kPistol: {
            const Weapon weapon = loot == Loot::kRifle ? Weapon::kRifle : Weapon::kPistol;
            if (owns(weapon)) {
                return 0;
            }
            owned_[index(weapon)] = true;
            loaded_[index(weapon)] = kWeapons[index(weapon)].magazine;
            // A better weapon goes straight into the hands.
            if (weapon < current_) {
                select(weapon);
            }
            return 1;
        }
        case Loot::kRifleAmmo: return fill(spare_[index(Weapon::kRifle)], mostSpare(Weapon::kRifle));
        case Loot::kPistolAmmo: return fill(spare_[index(Weapon::kPistol)], mostSpare(Weapon::kPistol));
        case Loot::kGrenade: return fill(grenades_, mostGrenades());
        case Loot::kMedkit: return fill(medkits_, mostMedkits());
        case Loot::kBackpack: {
            const bool isNew = !backpack_;
            backpack_ = true;
            return isNew ? 1 : 0;
        }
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
            --medkits_;
            health_ = std::min(kFullHealth, health_ + kMedkitHealth);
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

bool Inventory::startHealing() {
    if (medkits_ == 0 || health_ >= kFullHealth || healing() || reloading()) {
        return false;
    }
    healing_ = kMedkitSeconds;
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
