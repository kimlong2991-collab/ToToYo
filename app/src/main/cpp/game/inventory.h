#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

#include "game/weapons.h"

namespace totoyo {

enum class Loot {
    kMainGun, kSideGun, kRifleAmmo, kPistolAmmo, kGrenade, kMedkit, kDrink, kBackpack, kScope,
    kMeleeGun, kShellAmmo, kHeavyAmmo, kArrowAmmo, kCellAmmo, kRocketAmmo
};
constexpr std::size_t kLootCount = 15;

constexpr bool isGun(Loot loot) { return loot == Loot::kMainGun || loot == Loot::kSideGun || loot == Loot::kMeleeGun; }
constexpr Slot slotOf(Loot loot) {
    return loot == Loot::kSideGun ? Slot::kSide : loot == Loot::kMeleeGun ? Slot::kMelee : Slot::kMain;
}
constexpr Loot lootOf(Slot slot) {
    return isLarge(slot) ? Loot::kMainGun : slot == Slot::kSide ? Loot::kSideGun : Loot::kMeleeGun;
}
// The gun that is meant when nobody says which one.
constexpr int firstGunOf(Loot loot) { return loot == Loot::kSideGun ? kViperId : loot == Loot::kMeleeGun ? 20 : kDragonId; }

constexpr Loot lootOf(Ammo ammo) {
    switch (ammo) {
        case Ammo::kLight: return Loot::kPistolAmmo;
        case Ammo::kShell: return Loot::kShellAmmo;
        case Ammo::kHeavy: return Loot::kHeavyAmmo;
        case Ammo::kArrow: return Loot::kArrowAmmo;
        case Ammo::kCell: return Loot::kCellAmmo;
        case Ammo::kRocket: return Loot::kRocketAmmo;
        default: return Loot::kRifleAmmo;
    }
}
constexpr Ammo ammoOf(Loot loot) {
    switch (loot) {
        case Loot::kRifleAmmo: return Ammo::kRifle;
        case Loot::kPistolAmmo: return Ammo::kLight;
        case Loot::kShellAmmo: return Ammo::kShell;
        case Loot::kHeavyAmmo: return Ammo::kHeavy;
        case Loot::kArrowAmmo: return Ammo::kArrow;
        case Loot::kCellAmmo: return Ammo::kCell;
        case Loot::kRocketAmmo: return Ammo::kRocket;
        default: return Ammo::kNone;
    }
}
// How many lie together on the ground.
constexpr int kAmmoPiles[kAmmoCount] = {30, 30, 12, 10, 10, 40, 4};

// Space that one piece needs in the backpack. Weapons are carried in the hands and need none.
constexpr int spaceOf(Loot loot) {
    switch (loot) {
        case Loot::kRifleAmmo:
        case Loot::kPistolAmmo:
        case Loot::kCellAmmo: return 1;
        case Loot::kShellAmmo:
        case Loot::kHeavyAmmo:
        case Loot::kArrowAmmo: return 2;
        case Loot::kRocketAmmo: return 8;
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
    static constexpr int kSpace[] = {200, 250, 300, 370};
    static constexpr int kStartRounds = 120;  // in the bag of everybody who jumps from the ship
    static constexpr int kBestPack = 3;
    // How much a sight enlarges. A sight is a place in here. All have to be found, only a few guns have one built in.
    static constexpr float kZooms[] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
    static constexpr int kBestScope = 7;
    static constexpr int kNoSight = -1;
    static constexpr int kMostSame = 2;  // of each scope, one for each large gun
    // As loot, a scope has its kind as the amount. That can not be 0, so the open sight x1 is 8 there.
    static constexpr int kOpenScope = 8;
    static constexpr int scopeOf(int amount) { return amount >= kOpenScope ? 0 : amount < 1 ? 1 : amount; }
    static constexpr int amountOf(int scope) { return scope == 0 ? kOpenScope : scope; }

    // Fists are always there.
    bool owns(Slot slot) const { return owned_[index(slot)]; }
    Slot current() const { return current_; }
    // Which gun is in a slot, a place in kGuns.
    int gun(Slot slot) const { return gun_[index(slot)]; }
    int gun() const { return gun(current_); }
    // Where a gun from the ground would go: a free place first, then the one in the hands.
    Slot placeFor(Loot loot) const {
        return loot != Loot::kMainGun ? slotOf(loot) : !owns(Slot::kMain) ? Slot::kMain : !owns(Slot::kSecond) ? Slot::kSecond : isLarge(current_) ? current_ : Slot::kMain;
    }
    // The place that a gun of this kind would leave.
    Slot placeOf(Loot loot) const {
        return loot != Loot::kMainGun ? slotOf(loot) : isLarge(current_) || !owns(Slot::kSecond) ? (owns(current_) && isLarge(current_) ? current_ : Slot::kMain) : owns(Slot::kMain) ? Slot::kMain : Slot::kSecond;
    }
    // The large gun that hangs on the back, or -1.
    int backGun() const {
        const Slot first = current_ == Slot::kMain ? Slot::kSecond : Slot::kMain;
        return owns(first) ? gun(first) : current_ != Slot::kSecond && owns(Slot::kSecond) ? gun(Slot::kSecond) : -1;
    }
    // What others carry in a match of real players, as far as it can be seen.
    void show(Slot current, int gun, int back, int melee, int pack, float health);
    const Gun& data() const { return gunOf(gun()); }
    bool fists() const { return gun() == kFistsId; }
    int loaded(Slot slot) const { return loaded_[index(slot)]; }
    // Rounds in the bag that fit the gun in this slot.
    int spare(Slot slot) const { return spareOf(gunOf(gun(slot)).ammo); }
    int spareOf(Ammo ammo) const { return ammo == Ammo::kNone ? 0 : spare_[static_cast<std::size_t>(ammo)]; }
    // There is something left to shoot with it.
    bool hasRounds(Slot slot) const { return owns(slot) && (gunOf(gun(slot)).recharge > 0.0f || loaded(slot) + spare(slot) > 0); }
    // On the waiting island the rounds never run out.
    void setEndless(bool on) { endless_ = on; }
    int grenades() const { return grenades_; }
    int medkits() const { return medkits_; }
    int drinks() const { return drinks_; }
    int packLevel() const { return pack_; }
    // The sight on a gun, or kNoSight. A gun with one built in uses that until a scope is put on.
    int sight(Slot slot) const {
        return !isLarge(slot) || !owns(slot) ? kNoSight : mounted_[index(slot)] != kNoSight ? mounted_[index(slot)] : builtIn(gun(slot));
    }
    int sight() const { return sight(current_); }
    static bool scopeFits(int gun, int scope) { return takesScope(gun) && scope >= 0 && scope <= mostSight(gun); }
    // Scopes of one kind, on guns and in the bag, and only the ones that are on a gun.
    int scopes(int kind) const { return loose_[static_cast<std::size_t>(kind)] + scopesOnGuns(kind); }
    int scopesOnGuns(int kind) const { return (mounted_[0] == kind ? 1 : 0) + (mounted_[1] == kind ? 1 : 0); }
    int scopeOn(Slot slot) const { return isLarge(slot) ? mounted_[index(slot)] : kNoSight; }
    // This sight can be used on the gun in the hands: it is on it, built in, or in the bag.
    bool canSight(int sight) const;
    int sightCount() const;
    // Changes the scope on a gun. The old one goes into the bag. False if there is none that fits.
    bool mount(Slot slot, int scope);
    void unmount(Slot slot);
    void setSight(int sight);
    void nextSight();
    // How many of something are carried. For weapons 1 or 0, for the backpack its level.
    int count(Loot loot) const;
    int space() const { return kSpace[pack_]; }
    int used() const;
    float health() const { return health_; }
    float energy() const { return energy_; }

    // How many pieces could be picked up. Weapons and backpacks: 1 or 0.
    // For a backpack, amount is its level. Only a better one is of use.
    int room(Loot loot, int amount, int gun = -1) const;
    // Takes as much as fits and returns how much that was, at least 1 if anything was taken.
    // For a weapon, amount is what is loaded.
    // gun is a place in kGuns. A gun takes the place of the one that was in its slot.
    int take(Loot loot, int amount, int gun = -1);
    // Gives away up to this many and returns how many. For weapons it returns what was loaded,
    // or -1 if there was no such weapon.
    int drop(Loot loot, int amount);
    int dropGun(Slot slot);

    // The first weapon: loaded, in the hands, and with rounds for it. Only a rifle of the ground, nothing from an airdrop.
    void startWith(int gun);
    static bool startsWith(int gun) { return gunOf(gun).section == Section::kAR && gunOf(gun).grade != Grade::kLegendary; }

    bool select(Slot slot);
    // Steps timers. Returns true when a reload has just finished.
    bool update(float stepSeconds);
    // Fires the current weapon if it is ready. Starts a reload if the magazine is empty.
    bool fire();
    bool canReload() const;
    bool startReload();
    bool reloading() const { return reload_ > 0.0f; }
    // With bullets left in the weapon a reload can be stopped to shoot at once. Nothing is lost.
    void stopReload() {
        if (loaded(current()) > 0) {
            reload_ = 0.0f;
        }
    }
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
    void heal(float health) { health_ = low_ ? health_ : std::min(kFullHealth, health_ + health); }
    // Knocked down: a red rest of health that runs out. Only a friend can help then.
    static constexpr float kLowHealth = 100.0f;
    static constexpr float kHelpedHealth = 60.0f;
    void knockDown() {
        low_ = true;
        health_ = kLowHealth;
        healing_ = reload_ = 0.0f;
    }
    void standUp() {
        low_ = false;
        health_ = kHelpedHealth;
    }
    bool low() const { return low_; }
    // The gun can shoot now.
    bool ready() const { return wait_ <= 0.0f && !reloading() && !healing(); }
    void pause(float seconds) { wait_ += seconds; }
    // Uses energy while sprinting. Returns false when there is none left.
    bool spendEnergy(float amount);
    void restEnergy(float amount);

private:
    static int builtIn(int gun) { return takesScope(gun) && gunOf(gun).sight > 0 ? gunOf(gun).sight : kNoSight; }
    void fitSight(Slot slot);
    void useScope(int kind);
    static std::size_t index(Slot slot) { return static_cast<std::size_t>(slot); }

    std::array<bool, kSlotCount> owned_{false, false, false, true};
    std::array<int, kSlotCount> gun_{kDragonId, kDragonId, kViperId, kFistsId};
    std::array<int, kSlotCount> loaded_{};
    std::array<int, kAmmoCount> spare_{};
    Slot current_ = Slot::kMelee;
    float recharge_ = 0.0f;
    bool endless_ = false;
    int grenades_ = 0;
    int medkits_ = 0;
    int drinks_ = 0;
    int pack_ = 0;
    std::array<int, 8> loose_{};  // scopes in the bag, by kind
    std::array<int, 2> mounted_{kNoSight, kNoSight};  // on the two large guns
    Loot healingWith_ = Loot::kMedkit;
    bool low_ = false;
    float health_ = kFullHealth;
    float energy_ = kFullEnergy;
    float wait_ = 0.0f;
    float reload_ = 0.0f;
    float healing_ = 0.0f;
    bool justHealed_ = false;
};

}  // namespace totoyo
