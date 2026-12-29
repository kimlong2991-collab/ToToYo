#pragma once

#include <cstddef>

#include "core/vec3.h"

namespace totoyo {

// Same order as in tools/build_sounds.py. New sounds go to the end: phones can have an older file.
enum class Sound {
    kClick, kConfirm, kError, kCoin, kMatchFound,
    kStepGrass, kStepHard, kStepWater, kJump, kLand, kParachute,
    kRifle, kPistol, kPunch, kEmpty, kReloadOut, kReloadIn, kSwitch,
    kHitWall, kHitTarget, kHeadshot, kTargetDown,
    kThrow, kBounce, kExplosion, kPickup, kHeal, kHurt,
    kWind, kPlane, kBreeze,  // these three repeat without a gap
    kHorn, kCrash, kSlide,
    kEngine, kMusic,         // these two as well
    kSmg, kShotgun, kSniper, kHeavy, kEnergy, kPlasma, kBow, kLauncher, kSwing, kFirework, kStarFall, kStarLand,
    kGlass, kWhiz, kBulletHit, kShotFar, kBlastFar, kDebris, kLock,
    kForest,                 // birds and insects, repeats
    kDoorOpen, kDoorClose, kDoorBreak,
    kBoat, kRiver,           // these two repeat
    kTeleport, kBoxLand, kTurtleWalk,
    kDanceTemple, kDanceBeat, kDanceBright,  // music of the dances, these three repeat
    kCount
};
constexpr std::size_t kSoundCount = static_cast<std::size_t>(Sound::kCount);

// Something in the world that was heard in this frame.
struct SoundCue {
    Sound sound = Sound::kClick;
    float volume = 1.0f;
    bool placed = false;  // comes from a place, otherwise from the player
    Vec3 place;
    float reach = 26.0f;  // at this distance half of it is left
};

}  // namespace totoyo
