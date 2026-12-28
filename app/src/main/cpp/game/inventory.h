#pragma once

#include <array>
#include <cstddef>

namespace totoyo {

enum class Weapon { kRifle, kPistol, kFists };
constexpr std::size_t kWeaponCount = 3;

struct WeaponData {
    const char* name;
    float damage;
    float secondsPerShot;
    int magazine;          // 0: needs no ammo
    float reloadSeconds;
    float range;           // meters
    float spread;          // radians, aimed and standing still
    float kickUp;          // radians per shot
    float kickSide;
};

constexpr std::array<WeaponData, kWeaponCount> kWeapons{{
    {"Dragon AR", 27.0f, 0.105f, 30, 2.1f, 320.0f, 0.0035f, 0.0125f, 0.0060f},
    {"Viper Pistol", 23.0f, 0.190f, 12, 1.4f, 130.0f, 0.0060f, 0.0170f, 0.0070f},
    {"Fists", 18.0f, 0.480f, 0, 0.0f, 1.9f, 0.0f, 0.0f, 0.0f},
}};
constexpr float kHeadshot = 2.2f;

enum class Loot { kRifle, kPistol, kRifleAmmo, kPistolAmmo, kGrenade, kMedkit, kDrink, kBackpack, kScope };
constexpr std::size_t kLootCount = 9;

// Space that one piece needs in the backpack. Weapons are carried in the hands and need none.
constexpr int spaceOf(Loot loot) {
    switch (loot) {
        case Loot::kRifleAmmo:
        case Loot::kPistolAmmo: return 1;
        case Loot::kGrenade: return 10;
        case Loot::kMedkit: return 15;
        case Loot::kDrink: return 5;
        default: return 0;
    }
}

// What the player carries in a match. Bots will use the same rules.
class Inventory {
public:
    static constexpr float kFullHealth = 200.0f;
    static constexpr float kFullEnergy = 100.0f;
    static constexpr float kMedkitHealth = 75.0f;
    static constexpr float kMedkitSeconds = 3.0f;
    static constexpr float kDrinkHealth = 25.0f;  // and all energy
    static constexpr float kDrinkSeconds = 1.6f;
    // Space without a backpack and with one of level 1, 2 and 3.
    static constexpr int kSpace[] = {80, 130, 180, 250};
    static constexpr int kBestPack = 3;
    // How much the rifle's sight enlarges: the red dot, then scope level 1, 2 and 3.
    static constexpr float kZooms[] = {1.0f, 2.0f, 4.0f, 6.0f};
    static constexpr int kBestScope = 3;

    bool owns(Weapon weapon) const { return owned_[index(weapon)]; }
    Weapon current() const { return current_; }
    const WeaponData& data() const { return kWeapons[index(current_)]; }
    int loaded(Weapon weapon) const { return loaded_[index(weapon)]; }
    int spare(Weapon weapon) const { return spare_[index(weapon)]; }
    int grenades() const { return grenades_; }
    int medkits() const { return medkits_; }
    int drinks() const { return drinks_; }
    int packLevel() const { return pack_; }
    int scopeLevel() const { return scope_; }  // the best one that was found
    // The sight in use, a place in kZooms. Everything up to the scope that was found is possible.
    int sight() const { return sight_; }
    void nextSight() { sight_ = sight_ >= scope_ ? 0 : sight_ + 1; }
    // How many of something are carried. For weapons 1 or 0, for the backpack its level.
    int count(Loot loot) const;
    int space() const { return kSpace[pack_]; }
    int used() const;
    float health() const { return health_; }
    float energy() const { return energy_; }

    // How many pieces could be picked up. Weapons and backpacks: 1 or 0.
    // For a backpack, amount is its level. Only a better one is of use.
    int room(Loot loot, int amount) const;
    // Takes as much as fits and returns how much that was, at least 1 if anything was taken.
    // For a weapon, amount is what is loaded.
    int take(Loot loot, int amount);
    // Gives away up to this many and returns how many. For weapons it returns what was loaded,
    // or -1 if there was no such weapon.
    int drop(Loot loot, int amount);

    bool select(Weapon weapon);

    // Steps timers. Returns true when a reload has just finished.
    bool update(float stepSeconds);
    // Fires the current weapon if it is ready. Starts a reload if the magazine is empty.
    bool fire();
    bool canReload() const;
    bool startReload();
    bool reloading() const { return reload_ > 0.0f; }
    float reloadProgress() const;
    bool useGrenade();

    // A medkit or a drink. The second form takes a medkit first, a drink if there is none.
    bool startHealing(Loot with);
    bool startHealing() { return startHealing(medkits_ > 0 ? Loot::kMedkit : Loot::kDrink); }
    bool canHeal(Loot with) const;
    Loot healingWith() const { return healingWith_; }
    void stopHealing() { healing_ = 0.0f; }
    bool healing() const { return healing_ > 0.0f; }
    float healProgress() const {
        const float all = healingWith_ == Loot::kMedkit ? kMedkitSeconds : kDrinkSeconds;
        return healing_ > 0.0f ? 1.0f - healing_ / all : 0.0f;
    }
    bool justHealed() const { return justHealed_; }

    void hurt(float damage);
    // Uses energy while sprinting. Returns false when there is none left.
    bool spendEnergy(float amount);
    void restEnergy(float amount);

private:
    static std::size_t index(Weapon weapon) { return static_cast<std::size_t>(weapon); }

    std::array<bool, kWeaponCount> owned_{false, false, true};
    std::array<int, kWeaponCount> loaded_{};
    std::array<int, kWeaponCount> spare_{};
    Weapon current_ = Weapon::kFists;
    int grenades_ = 0;
    int medkits_ = 0;
    int drinks_ = 0;
    int pack_ = 0;
    int scope_ = 0;
    int sight_ = 0;
    Loot healingWith_ = Loot::kMedkit;
    float health_ = kFullHealth;
    float energy_ = kFullEnergy;
    float wait_ = 0.0f;
    float reload_ = 0.0f;
    float healing_ = 0.0f;
    bool justHealed_ = false;
};

}  // namespace totoyo
