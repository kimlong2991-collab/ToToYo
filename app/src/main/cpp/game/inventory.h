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

enum class Loot { kRifle, kPistol, kRifleAmmo, kPistolAmmo, kGrenade, kMedkit, kBackpack };
constexpr std::size_t kLootCount = 7;

// What the player carries in a match. Bots will use the same rules.
class Inventory {
public:
    static constexpr float kFullHealth = 200.0f;
    static constexpr float kFullEnergy = 100.0f;
    static constexpr float kMedkitHealth = 75.0f;
    static constexpr float kMedkitSeconds = 3.0f;

    bool owns(Weapon weapon) const { return owned_[index(weapon)]; }
    Weapon current() const { return current_; }
    const WeaponData& data() const { return kWeapons[index(current_)]; }
    int loaded(Weapon weapon) const { return loaded_[index(weapon)]; }
    int spare(Weapon weapon) const { return spare_[index(weapon)]; }
    int grenades() const { return grenades_; }
    int medkits() const { return medkits_; }
    bool hasBackpack() const { return backpack_; }
    float health() const { return health_; }
    float energy() const { return energy_; }

    int mostSpare(Weapon weapon) const;
    int mostGrenades() const { return backpack_ ? 5 : 2; }
    int mostMedkits() const { return backpack_ ? 5 : 2; }

    // True if picking it up would change something.
    bool wants(Loot loot, int amount) const;
    // Takes as much as fits and returns how much that was.
    int take(Loot loot, int amount);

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

    bool startHealing();
    void stopHealing() { healing_ = 0.0f; }
    bool healing() const { return healing_ > 0.0f; }
    float healProgress() const { return healing_ > 0.0f ? 1.0f - healing_ / kMedkitSeconds : 0.0f; }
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
    bool backpack_ = false;
    float health_ = kFullHealth;
    float energy_ = kFullEnergy;
    float wait_ = 0.0f;
    float reload_ = 0.0f;
    float healing_ = 0.0f;
    bool justHealed_ = false;
};

}  // namespace totoyo
