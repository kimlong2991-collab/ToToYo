#pragma once

#include "scenes/hero.h"
#include "world/player.h"

namespace totoyo {

// Between two poses, t from 0 to 1.
HeroPose mixPoses(const HeroPose& a, const HeroPose& b, float t);
// Hip height at which the lower foot just touches the ground.
float standOn(const HeroPose& pose);

// Chooses the hero's pose from what the player does, with soft changes in between.
class HeroMotion {
public:
    void reset() { *this = HeroMotion(); }
    struct Hands {
        HeroPose::Held held = HeroPose::Held::kNothing;
        int gun = kDragonId;      // which one is held
        int melee = kFistsId;     // in the hand when no gun is held
        int backGun = kDragonId;  // on the back with rifleOnBack
        float draw = 0.0f;        // a bow that is pulled
        bool aiming = false;      // weapon at the shoulder
        float pitch = 0.0f;
        float reload = 0.0f;
        int reloadStyle = 0;
        int sight = 0;
        int driving = 0;          // 1 a turtle, 3 a boat
        float steer = 0.0f;
        bool rifleOnBack = false;
        int pack = 0;             // level of the backpack, 0: none
        std::size_t packDesign = 0;
        float lean = 0.0f;        // -1 left, 1 right
        bool picked = false;      // true in the frame something is picked up
        int healing = 0;          // 1 with a medkit, 2 with a drink
        bool strafe = false;      // the body looks where the camera looks
        bool punch = false;       // true in the frame of a punch
        bool shot = false;        // true in the frame of a shot
        bool thrown = false;      // true in the frame of a grenade throw
        bool hurt = false;        // true in the frame of a wound
        bool won = false;
        bool dead = false;
        bool low = false;         // knocked down: kneels and holds the wound
        int dance = -1;           // a place in kDances
        float danced = 0.0f;      // seconds since it began
    };
    const HeroPose& update(const Player& player, const Hands& hands, float stepSeconds);
    // Counts steps, to play a sound for each one.
    int steps() const { return steps_; }

private:
    HeroPose pose_;
    HeroPose from_;
    int state_ = -1;
    float sinceChange_ = 1.0f;
    float seconds_ = 0.0f;
    float ready_ = 0.0f;
    float kick_ = 0.0f;
    float sinceShot_ = 100.0f;
    float punch_ = 0.0f;
    float throw_ = 0.0f;
    float hipTurn_ = 0.0f;
    float speed_ = 0.0f;
    float walked_ = 0.0f;
    float legs_ = 0.0f;  // in radians
    float half_ = 0.0f;  // part of the current step
    float heading_ = 0.0f;
    float lastSpeed_ = 0.0f;
    float curve_ = 0.0f;
    float push_ = 0.0f;
    float lean_ = 0.0f;
    float pick_ = 0.0f;
    float heal_ = 0.0f;
    int healKind_ = 0;
    bool backwards_ = false;
    int steps_ = 0;
    bool leftPunch_ = false;
    character::Sway sway_;
    float hit_ = 0.0f;
    float leap_ = 0.0f;   // the jump: 0 on the spot, 1 out of a run
    float fall_ = 0.0f;   // the fastest speed down in this jump
    int lead_ = 0;
    bool flip_ = false;       // this jump is a flip
    bool flipNext_ = false;
    float jumpWay_ = 0.0f;    // 0 leaves the ground, 0.5 highest, 1 comes down
    float turnOver_ = 0.0f;   // how far the flip is, in radians
    float switch_ = 0.0f;
    float joy_ = 0.0f;
    float dance_ = 0.0f;  // how much of the pose is the dance
    HeroPose danced_;
    int lastGun_ = -1;
    character::Action action_ = character::Action::kIdle;
    character::Action before_ = character::Action::kIdle;
    float since_ = 1.0f;
};

}  // namespace totoyo
