#include "scenes/dances.h"

#include <algorithm>
#include <cmath>

#include "scenes/hero_motion.h"
#include "scenes/props.h"

namespace totoyo {

const std::array<Dance, kDanceCount> kDances{{
    {"Apsara", "Slow and golden", Sound::kDanceTemple, 96.0f, {1.0f, 0.72f, 0.22f}, {1.0f, 0.45f, 0.62f}},
    {"Ramvong", "Khmer circle dance", Sound::kDanceTemple, 96.0f, {1.0f, 0.42f, 0.55f}, {1.0f, 0.86f, 0.50f}},
    {"Wave", "Soft like water", Sound::kDanceBright, 120.0f, {0.25f, 0.75f, 1.0f}, {0.55f, 1.0f, 0.95f}},
    {"Groove", "Low and strong", Sound::kDanceBeat, 120.0f, {0.80f, 0.35f, 1.0f}, {0.25f, 0.85f, 1.0f}},
    {"Robot", "Stop and go", Sound::kDanceBeat, 120.0f, {0.30f, 1.0f, 0.75f}, {0.60f, 0.85f, 1.0f}},
    {"Whirl", "Turns and leaps", Sound::kDanceBright, 120.0f, {1.0f, 0.55f, 0.85f}, {1.0f, 0.90f, 0.95f}},
    {"Dragon", "Forms of a master", Sound::kDanceBeat, 120.0f, {1.0f, 0.42f, 0.12f}, {1.0f, 0.80f, 0.30f}},
    {"Star Party", "Jump and clap", Sound::kDanceBright, 120.0f, {1.0f, 0.85f, 0.25f}, {0.45f, 0.75f, 1.0f}},
}};

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kRound = 2.0f * kPi;

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
float wave(float beats) { return std::sin(beats * kRound); }
// 1 on the beat, falls until the next one.
float pulse(float beats) { return std::exp(-3.6f * (beats - std::floor(beats))); }

void arm(HeroPose& p, int side, float swing, float out, float elbow, float twist = 0.0f) {
    p.armSwing[side] = swing;
    p.armOut[side] = out;
    p.elbow[side] = elbow;
    p.twist[side] = twist;
}
// The foot stays flat unless toes says something else.
void leg(HeroPose& p, int side, float swing, float out, float knee, float toes = 0.0f) {
    p.legSwing[side] = swing;
    p.legOut[side] = out;
    p.knee[side] = knee;
    p.ankle[side] = knee - swing + toes;
}
HeroPose mirrored(const HeroPose& a) {
    HeroPose p = a;
    p.hips.x = -a.hips.x;
    p.spineTurn = -a.spineTurn;
    p.headTurn = -a.headTurn;
    p.hipTurn = -a.hipTurn;
    p.roll = -a.roll;
    p.sideLean = -a.sideLean;
    for (int i = 0; i < 2; ++i) {
        p.armSwing[i] = a.armSwing[1 - i];
        p.armOut[i] = a.armOut[1 - i];
        p.elbow[i] = a.elbow[1 - i];
        p.twist[i] = a.twist[1 - i];
        p.legSwing[i] = a.legSwing[1 - i];
        p.legOut[i] = a.legOut[1 - i];
        p.knee[i] = a.knee[1 - i];
        p.ankle[i] = a.ankle[1 - i];
    }
    return p;
}
// Goes from pose to pose. Each stays for hold beats, and the change takes the last part of them.
template <std::size_t N>
HeroPose through(const std::array<HeroPose, N>& poses, float beats, float hold, float change) {
    const float at = beats / hold;
    const auto n = static_cast<std::size_t>(std::floor(at));
    const float t = smooth((at - std::floor(at) - (1.0f - change)) / change);
    return mixPoses(poses[n % N], poses[(n + 1) % N], t);
}

// ---------------------------------------------------------------- Dances

// Deep knees, hands that bloom, one foot that floats behind.
HeroPose apsara(float b) {
    static const std::array<HeroPose, 8> kKeys = [] {
        HeroPose open;  // one hand high beside the head, the other low at the hip
        arm(open, 0, 0.15f, 1.50f, 1.75f, 1.45f);
        arm(open, 1, 0.10f, 0.95f, 1.35f, -0.95f);
        leg(open, 0, 0.62f, 0.30f, 0.85f);
        leg(open, 1, 0.42f, 0.42f, 0.95f);
        open.sideLean = 0.16f;
        open.hips.x = 0.05f;
        open.spineLean = -0.06f;
        open.headTurn = 0.25f;
        open.headNod = 0.10f;
        HeroPose offer = open;  // both palms before the chest, the flower opens
        arm(offer, 0, 1.05f, 0.35f, 1.55f, -0.55f);
        arm(offer, 1, 1.05f, 0.35f, 1.55f, -0.55f);
        offer.sideLean = 0.0f;
        offer.hips.x = 0.0f;
        offer.headTurn = 0.0f;
        offer.headNod = 0.22f;
        leg(offer, 0, 0.50f, 0.34f, 0.92f);
        leg(offer, 1, 0.50f, 0.34f, 0.92f);
        HeroPose fly;  // stands on one leg, the other foot behind and up
        arm(fly, 0, 0.35f, 1.62f, 1.25f, 1.50f);
        arm(fly, 1, 0.75f, 1.30f, 1.60f, 1.30f);
        leg(fly, 0, 0.45f, 0.10f, 0.72f);
        fly.legSwing[1] = -0.35f;
        fly.legOut[1] = 0.32f;
        fly.knee[1] = 1.85f;
        fly.ankle[1] = 0.35f;
        fly.spineLean = 0.16f;
        fly.sideLean = 0.10f;
        fly.headTurn = -0.22f;
        fly.headNod = -0.06f;
        std::array<HeroPose, 8> keys{offer, open, mirrored(open), fly, offer, mirrored(open), open, mirrored(fly)};
        for (HeroPose& k : keys) {
            k.hips.y = standOn(k);
        }
        return keys;
    }();
    HeroPose p = through(kKeys, b, 4.0f, 0.55f);
    const float breath = wave(b / 4.0f);
    const float bend = 0.5f + 0.5f * wave(b / 2.0f - 0.25f);
    p.sideLean += 0.05f * breath;
    p.headTurn += 0.10f * wave(b / 8.0f);
    for (int i = 0; i < 2; ++i) {
        // Fingers and wrists never rest.
        p.elbow[i] += 0.16f * wave(b / 2.0f + 0.25f * static_cast<float>(i));
        p.twist[i] += 0.16f * wave(b / 4.0f + 0.3f * static_cast<float>(i));
        p.legSwing[i] += 0.07f * bend;
        p.knee[i] += 0.14f * bend;
        p.ankle[i] += 0.07f * bend;
    }
    p.hips.y = standOn(p);
    p.spin = 0.35f * wave(b / 32.0f);
    return p;
}

// Small steps in a circle while the hands turn in front, one opens and one closes.
HeroPose ramvong(float b) {
    HeroPose p;
    const float hands = wave(b / 4.0f);
    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? 1.0f : -1.0f;
        const float open = 0.5f + 0.5f * smooth(0.5f + 0.75f * hands * side) * 2.0f - 0.5f;
        arm(p, i, 0.95f - 0.25f * open, 0.35f + 0.65f * open, 1.55f - 0.35f * open + 0.12f * wave(b / 2.0f), -0.60f + 1.55f * open);
        // Step, close, step, close.
        const float step = b / 2.0f + (i == 0 ? 0.0f : 0.5f);
        const float up = std::max(0.0f, wave(step));
        leg(p, i, 0.16f + 0.30f * up + 0.14f * std::cos(step * kRound), 0.12f + 0.04f * up, 0.30f + 0.55f * up, -0.10f * up);
    }
    p.hips.y = standOn(p) - 0.015f;
    p.hips.x = 0.045f * wave(b / 2.0f);
    p.roll = 0.05f * wave(b / 2.0f);
    p.sideLean = -0.10f * hands;
    p.spineTurn = 0.18f * hands;
    p.headTurn = 0.22f * hands;
    p.headNod = 0.06f + 0.05f * wave(b / 2.0f);
    p.spineLean = 0.05f;
    // On a small circle, always looking along it.
    const float way = b / 24.0f * kRound;
    p.spin = way;
    return p;
}

// One wave runs from the left hand through the body into the right hand, and back.
HeroPose water(float b) {
    HeroPose p;
    const float turn = std::floor(b / 4.0f);
    const float to = std::fmod(turn, 2.0f) < 1.0f ? 1.0f : -1.0f;
    const auto at = [&](float place) {  // place: -1 left hand, 1 right hand
        const float t = b / 4.0f - turn;
        const float x = (t * 1.5f - 0.25f - (0.5f + 0.5f * place * to)) * 3.4f;
        return std::exp(-x * x);
    };
    const float shoulderL = at(-0.45f);
    const float elbowL = at(-0.75f);
    const float shoulderR = at(0.45f);
    const float elbowR = at(0.75f);
    arm(p, 0, 0.05f, 1.42f + 0.42f * shoulderL - 0.40f * elbowL, 0.12f + 0.95f * elbowL, 1.50f);
    arm(p, 1, 0.05f, 1.42f + 0.42f * shoulderR - 0.40f * elbowR, 0.12f + 0.95f * elbowR, 1.50f);
    const float body = at(0.0f);
    p.sideLean = 0.20f * (shoulderL - shoulderR);
    p.spineLean = -0.10f + 0.34f * body;
    p.hipsLean = -0.12f * body;
    p.headNod = -0.05f + 0.28f * body;
    p.headTurn = -0.55f * to * (0.5f - (b / 4.0f - turn)) * 2.0f;
    p.hips.x = 0.09f * (shoulderR - shoulderL);
    const float knees = 0.25f + 0.45f * body + 0.10f * wave(b);
    leg(p, 0, 0.5f * knees, 0.20f, knees);
    leg(p, 1, 0.5f * knees, 0.20f, knees);
    p.hips.y = standOn(p);
    p.spin = 0.45f * wave(b / 16.0f);
    return p;
}

// Bounces low, the shoulders roll, a step to each side and a fist to the ground.
HeroPose groove(float b) {
    static const std::array<HeroPose, 8> kKeys = [] {
        HeroPose cross;  // arms crossed before the chest
        arm(cross, 0, 0.95f, -0.10f, 1.65f, -0.85f);
        arm(cross, 1, 1.05f, -0.10f, 1.55f, -0.85f);
        leg(cross, 0, 0.42f, 0.24f, 0.75f);
        leg(cross, 1, 0.42f, 0.24f, 0.75f);
        cross.spineLean = 0.22f;
        cross.headNod = 0.10f;
        HeroPose reach;  // one arm goes up and out, the weight on that leg
        arm(reach, 0, 0.20f, 2.35f, 0.25f, 1.2f);
        arm(reach, 1, 0.35f, 0.55f, 1.70f, -0.70f);
        leg(reach, 0, 0.30f, 0.34f, 0.50f);
        leg(reach, 1, 0.05f, 0.52f, 0.15f, -0.10f);
        reach.hips.x = 0.14f;
        reach.sideLean = -0.22f;
        reach.spineTurn = 0.28f;
        reach.headTurn = 0.35f;
        HeroPose drop;  // deep, one hand pushes down
        arm(drop, 0, 0.75f, 0.30f, 0.20f, 0.0f);
        arm(drop, 1, -0.45f, 0.75f, 1.35f, 0.3f);
        leg(drop, 0, 0.95f, 0.36f, 1.45f);
        leg(drop, 1, 0.75f, 0.50f, 1.40f, -0.15f);
        drop.spineLean = 0.55f;
        drop.spineTurn = -0.35f;
        drop.headNod = -0.30f;
        HeroPose proud;  // elbows out, chest up
        arm(proud, 0, 0.15f, 1.10f, 2.05f, -0.95f);
        arm(proud, 1, 0.15f, 1.10f, 2.05f, -0.95f);
        leg(proud, 0, 0.18f, 0.32f, 0.30f);
        leg(proud, 1, 0.18f, 0.32f, 0.30f);
        proud.spineLean = -0.14f;
        proud.headNod = -0.10f;
        std::array<HeroPose, 8> keys{cross, reach, cross, mirrored(reach), drop, proud, mirrored(drop), proud};
        for (HeroPose& k : keys) {
            k.hips.y = standOn(k);
        }
        return keys;
    }();
    HeroPose p = through(kKeys, b, 1.0f, 0.62f);
    const float bounce = 0.5f - 0.5f * std::cos(b * kRound * 2.0f);
    for (int i = 0; i < 2; ++i) {
        p.legSwing[i] += 0.11f * bounce;
        p.knee[i] += 0.22f * bounce;
        p.ankle[i] += 0.11f * bounce;
    }
    p.headNod += 0.16f * pulse(b);
    p.roll += 0.05f * wave(b / 2.0f);
    p.hips.y = standOn(p);
    p.spin = 0.5f * wave(b / 16.0f);
    return p;
}

// Every joint stops hard and shakes a moment.
HeroPose robot(float b) {
    static const std::array<HeroPose, 8> kKeys = [] {
        HeroPose box;  // forearms at right angles, one up and one down
        arm(box, 0, 0.0f, 1.55f, 1.57f, 1.57f);
        arm(box, 1, 0.0f, 1.55f, 1.57f, -1.57f);
        box.headTurn = 0.7f;
        HeroPose carry;
        arm(carry, 0, 0.0f, 0.12f, 1.57f);
        arm(carry, 1, 0.0f, 0.12f, 1.57f);
        carry.spineTurn = 0.6f;
        HeroPose bow;
        arm(bow, 0, 0.75f, 0.35f, 0.10f);
        arm(bow, 1, 0.75f, 0.35f, 0.10f);
        bow.spineLean = 0.75f;
        bow.headNod = 0.20f;
        HeroPose point;
        arm(point, 0, 1.57f, 0.0f, 0.0f);
        arm(point, 1, 0.0f, 0.12f, 1.57f);
        point.headTurn = 0.0f;
        point.spineTurn = -0.35f;
        std::array<HeroPose, 8> keys{carry, box, mirrored(box), mirrored(carry), point, bow, mirrored(point), box};
        for (std::size_t i = 0; i < keys.size(); ++i) {
            HeroPose& k = keys[i];
            const float lift = i % 2 == 0 ? 1.0f : 0.0f;
            leg(k, 0, 0.05f + 0.55f * lift, 0.14f, 0.12f + 0.95f * lift);
            leg(k, 1, 0.05f, 0.14f, 0.12f);
            k.hips.y = standOn(k);
        }
        return keys;
    }();
    HeroPose p = through(kKeys, b, 1.0f, 0.22f);
    const float since = b - std::floor(b);
    const float shake = std::sin(since * 70.0f) * std::exp(-since * 11.0f) * 0.05f;
    p.spineLean += shake;
    p.headNod += shake * 1.4f;
    p.armSwing[0] += shake;
    p.armSwing[1] -= shake;
    // Turns in steps of 45 degrees.
    const float step = std::floor(b / 2.0f);
    p.spin = (step + smooth((b / 2.0f - step - 0.85f) / 0.15f)) * kPi * 0.25f;
    return p;
}

// Two fast turns on the toes, a leap, and a quiet end with open arms.
HeroPose whirl(float b) {
    const float at = std::fmod(b, 8.0f);
    HeroPose open;
    arm(open, 0, 0.30f, 1.55f, 0.35f, 0.9f);
    arm(open, 1, 0.55f, 2.45f, 0.45f, 0.9f);
    leg(open, 0, 0.30f, 0.12f, 0.45f);
    open.legSwing[1] = -0.55f;
    open.legOut[1] = 0.10f;
    open.knee[1] = 0.12f;
    open.ankle[1] = -0.75f;
    open.spineLean = -0.12f;
    open.headNod = -0.12f;
    open.headTurn = 0.25f;
    open.hips.y = standOn(open);
    HeroPose turn;  // on the toes, one foot at the knee, the arms make a ring above
    arm(turn, 0, 0.35f, 2.55f, 0.75f, 1.5f);
    arm(turn, 1, 0.35f, 2.55f, 0.75f, 1.5f);
    turn.legSwing[0] = 0.02f;
    turn.knee[0] = 0.04f;
    turn.ankle[0] = -0.70f;
    turn.legSwing[1] = 0.95f;
    turn.legOut[1] = 0.75f;
    turn.knee[1] = 1.95f;
    turn.ankle[1] = -0.55f;
    turn.hips.y = standOn(turn);
    HeroPose leap;  // legs wide in the air
    arm(leap, 0, 1.55f, 0.35f, 0.20f);
    arm(leap, 1, 0.10f, 1.50f, 0.20f);
    leap.legSwing[0] = 1.25f;
    leap.knee[0] = 0.12f;
    leap.ankle[0] = -0.55f;
    leap.legSwing[1] = -1.05f;
    leap.knee[1] = 0.25f;
    leap.ankle[1] = -0.80f;
    leap.spineLean = 0.10f;
    leap.headNod = -0.15f;
    leap.hips.y = 0.95f;
    const float turning = smooth((at - 0.6f) / 0.8f) * (1.0f - smooth((at - 3.6f) / 0.7f));
    const float jump = smooth((at - 4.4f) / 0.5f) * (1.0f - smooth((at - 5.5f) / 0.6f));
    HeroPose p = mixPoses(open, turn, turning);
    p = mixPoses(p, leap, jump);
    const float air = std::clamp((at - 4.45f) / 1.45f, 0.0f, 1.0f);
    p.hips.y += 0.62f * 4.0f * air * (1.0f - air);
    p.sideLean += 0.06f * wave(b / 4.0f) * (1.0f - turning);
    // Four times around in total: three on the toes, one in the leap and at the end.
    const float rounds = 3.0f * smooth((at - 0.5f) / 3.4f) + smooth((at - 4.3f) / 2.0f);
    p.spin = rounds * kRound;
    return p;
}

// Horse stance, palms that push, claws, a kick, and the energy rises.
HeroPose dragon(float b) {
    static const std::array<HeroPose, 8> kKeys = [] {
        HeroPose horse;  // low, fists at the hips
        arm(horse, 0, -0.55f, 0.32f, 1.75f);
        arm(horse, 1, -0.55f, 0.32f, 1.75f);
        leg(horse, 0, 0.72f, 0.72f, 1.22f);
        leg(horse, 1, 0.72f, 0.72f, 1.22f);
        horse.spineLean = 0.06f;
        HeroPose push = horse;  // one palm ahead
        arm(push, 0, 1.52f, 0.05f, 0.05f);
        push.spineTurn = -0.55f;
        push.headTurn = 0.45f;
        HeroPose bow;  // long step to the side, arms like wings
        arm(bow, 0, 0.35f, 1.75f, 0.30f, 1.0f);
        arm(bow, 1, 0.10f, 1.25f, 0.95f, -1.1f);
        leg(bow, 0, 0.85f, 0.55f, 1.35f);
        leg(bow, 1, -0.10f, 0.85f, 0.05f, 0.0f);
        bow.hips.x = 0.12f;
        bow.sideLean = -0.12f;
        bow.headTurn = 0.6f;
        HeroPose crane;  // on one leg, the other knee high, hands like a beak
        arm(crane, 0, 0.45f, 1.95f, 1.35f, -1.2f);
        arm(crane, 1, 0.45f, 1.95f, 1.35f, -1.2f);
        leg(crane, 0, 0.18f, 0.06f, 0.30f);
        crane.legSwing[1] = 1.70f;
        crane.legOut[1] = 0.06f;
        crane.knee[1] = 1.75f;
        crane.ankle[1] = -0.45f;
        crane.headNod = 0.06f;
        HeroPose kick = crane;  // straight ahead
        arm(kick, 0, 0.65f, 0.55f, 1.55f, -0.4f);
        arm(kick, 1, -0.55f, 0.75f, 0.45f);
        kick.legSwing[1] = 1.85f;
        kick.knee[1] = 0.10f;
        kick.ankle[1] = 0.10f;
        kick.spineLean = -0.30f;
        kick.headNod = 0.20f;
        HeroPose rise;  // both arms draw the dragon out of the ground
        arm(rise, 0, 2.70f, 0.45f, 0.35f);
        arm(rise, 1, 2.70f, 0.45f, 0.35f);
        leg(rise, 0, 0.35f, 0.40f, 0.55f);
        leg(rise, 1, 0.10f, 0.40f, 0.30f);
        rise.spineLean = -0.24f;
        rise.headNod = -0.38f;
        std::array<HeroPose, 8> keys{horse, push, mirrored(push), bow, mirrored(bow), crane, kick, rise};
        for (HeroPose& k : keys) {
            k.hips.y = standOn(k);
        }
        return keys;
    }();
    // Slow into the pose and then a hard stop, like a strike.
    HeroPose p = through(kKeys, b, 2.0f, 0.42f);
    const float since = b / 2.0f - std::floor(b / 2.0f);
    const float settle = std::exp(-since * 7.0f) * std::sin(since * 26.0f) * 0.05f;
    p.spineTurn += settle;
    p.hips.y = std::max(p.hips.y, standOn(p));
    const float part = std::floor(b / 16.0f);
    // The bow stances and the kick turn the body to new sides.
    p.spin = kRound * (part + smooth((std::fmod(b, 16.0f) - 8.6f) / 2.4f));
    return p;
}

// Hops with open legs, claps above the head, and a twist in between.
HeroPose party(float b) {
    const float hop = std::fabs(std::sin(b * kPi));      // in the air between two beats
    const float open = 0.5f - 0.5f * std::cos(b * kPi);  // opens on one beat, closes on the next
    const float land = 0.45f * (0.5f + 0.5f * std::cos(b * kRound));
    HeroPose jack;
    for (int i = 0; i < 2; ++i) {
        arm(jack, i, 0.18f, 0.35f + 2.45f * open, 0.40f + 0.25f * (1.0f - open), 0.9f);
        leg(jack, i, 0.10f + land * 0.7f, 0.08f + 0.42f * open, 0.16f + land * 1.3f, -0.45f * hop);
    }
    jack.headNod = -0.12f;
    jack.spineLean = 0.05f + 0.20f * land;
    jack.hips.y = standOn(jack) + 0.16f * hop;
    HeroPose twist;
    const float side = wave(b / 2.0f);
    for (int i = 0; i < 2; ++i) {
        const float s = i == 0 ? 1.0f : -1.0f;
        const float up = 0.5f + 0.5f * side * s;
        const float knee = smooth(0.5f - 0.5f * side * s);
        arm(twist, i, 0.95f + 1.35f * up, 0.25f, 1.55f - 0.95f * up);
        leg(twist, i, 0.22f + 0.70f * knee, 0.14f, 0.35f + 1.05f * knee, -0.2f * knee);
    }
    twist.hipTurn = 0.45f * side;
    twist.spineTurn = -0.35f * side;
    twist.headTurn = 0.20f * side;
    twist.sideLean = -0.10f * side;
    twist.hips.y = standOn(twist) + 0.05f * hop;
    // Four beats of each, and half a beat from one to the other.
    const float bar = std::fmod(b, 8.0f);
    HeroPose p = mixPoses(jack, twist, smooth((bar - 3.5f) * 2.0f) * (1.0f - smooth((bar - 7.5f) * 2.0f)));
    p.spin = kRound * smooth((std::fmod(b, 16.0f) - 14.0f) / 2.0f);
    return p;
}

}  // namespace

HeroPose dancePose(std::size_t dance, float seconds) {
    const std::size_t i = std::min(dance, kDanceCount - 1);
    const float b = seconds * kDances[i].beatsPerMinute / 60.0f;
    switch (i) {
        case 0: return apsara(b);
        case 1: return ramvong(b);
        case 2: return water(b);
        case 3: return groove(b);
        case 4: return robot(b);
        case 5: return whirl(b);
        case 6: return dragon(b);
        default: return party(b);
    }
}

void drawDanceLight(SceneRenderer& renderer, std::size_t dance, float seconds, Vec3 feet, float heading, float strength, float far) {
    const std::size_t style = std::min(dance, kDanceCount - 1);
    const Dance& d = kDances[style];
    const float b = seconds * d.beatsPerMinute / 60.0f;
    const float beat = pulse(b);
    const Vec3 floor = feet + Vec3{0.0f, 0.14f, 0.0f};
    renderer.cull(false);
    renderer.magicCircle(floor, (1.35f + 0.15f * beat) * (0.4f + 0.6f * strength), d.color, strength * (0.75f + 0.55f * beat));
    if (far > 45.0f) {
        return;
    }
    const auto count = [&](int n) { return far < 14.0f ? n : n / 2; };
    // Things that rise around the dancer. Each has its own life, so nothing jumps.
    const auto rise = [&](int n, Spark::Shape shape, float size, float height, float wide, float speed, bool falls) {
        for (int i = 0; i < count(n); ++i) {
            const float life = seconds * speed * (0.7f + 0.6f * props::chance(i * 7 + 1)) + props::chance(i * 7 + 2);
            const float v = life - std::floor(life);
            const int seed = i * 31 + static_cast<int>(std::floor(life)) * 7;
            const float angle = kRound * props::chance(seed + 3) + seconds * 0.7f;
            const float r = wide * (0.45f + 0.75f * props::chance(seed + 4));
            Spark s;
            const float y = falls ? height * (1.0f - v) : height * v;
            s.at = feet + Vec3{std::cos(angle) * r, 0.05f + y, std::sin(angle) * r};
            s.size = size * (0.6f + 0.8f * props::chance(seed + 5));
            s.color = props::chance(seed + 6) < 0.5f ? d.color : d.second;
            s.light = strength * std::min(1.0f, 1.8f * std::sin(v * kPi));
            s.turn = seconds * (1.0f + 2.0f * props::chance(seed + 8)) + kRound * props::chance(seed + 9);
            s.shape = static_cast<float>(shape);
            renderer.spark(s);
        }
    };
    // A ring of light that runs outwards on every beat.
    const auto ring = [&](int n, float reach, Spark::Shape shape, float size) {
        const float t = b - std::floor(b);
        for (int i = 0; i < count(n); ++i) {
            const float angle = kRound * static_cast<float>(i) / static_cast<float>(count(n)) + std::floor(b) * 0.4f;
            const float r = 0.45f + reach * (1.0f - (1.0f - t) * (1.0f - t));
            Spark s;
            s.at = feet + Vec3{std::cos(angle) * r, 0.10f + 0.35f * t * (1.0f - t) * 4.0f, std::sin(angle) * r};
            s.size = size;
            s.color = i % 2 == 0 ? d.color : d.second;
            s.light = strength * (1.0f - t) * 0.9f;
            s.turn = angle;
            s.shape = static_cast<float>(shape);
            renderer.spark(s);
        }
    };
    switch (style) {
        case 0:  // golden petals fall, light goes up behind
            rise(34, Spark::Shape::kPetal, 0.075f, 2.5f, 1.25f, 0.30f, true);
            rise(18, Spark::Shape::kEmber, 0.055f, 2.2f, 0.75f, 0.45f, false);
            renderer.beam(floor, 3.4f, 0.55f, d.color, strength * 0.30f);
            break;
        case 1:  // flowers in a wreath around the dancer
            for (int i = 0; i < count(30); ++i) {
                const float angle = kRound * static_cast<float>(i) / static_cast<float>(count(30)) - seconds * 0.8f;
                Spark s;
                s.at = feet + Vec3{std::cos(angle) * 1.25f, 0.45f + 0.28f * std::sin(angle * 3.0f + seconds * 2.0f), std::sin(angle) * 1.25f};
                s.size = 0.075f;
                s.color = i % 2 == 0 ? d.color : d.second;
                s.light = strength * 0.95f;
                s.turn = angle + seconds;
                s.shape = static_cast<float>(Spark::Shape::kPetal);
                renderer.spark(s);
            }
            rise(14, Spark::Shape::kPetal, 0.06f, 2.3f, 1.0f, 0.35f, true);
            break;
        case 2:  // two ribbons of water
            renderer.swirl(floor, 2.2f, 0.80f, d.color, strength * 0.75f);
            rise(24, Spark::Shape::kEmber, 0.055f, 2.0f, 1.0f, 0.55f, false);
            break;
        case 3: {  // lights of a stage that swing
            for (int i = 0; i < 4; ++i) {
                const float angle = heading + kPi * 0.25f + kPi * 0.5f * static_cast<float>(i) + 0.35f * wave(b / 8.0f);
                const Vec3 foot = floor + Vec3{std::cos(angle) * 1.25f, 0.0f, std::sin(angle) * 1.25f};
                const bool now = static_cast<int>(std::floor(b)) % 4 == i;
                renderer.beam(foot, 3.4f, 0.30f, i % 2 == 0 ? d.color : d.second, strength * (now ? 0.75f + 0.75f * beat : 0.38f));
            }
            ring(26, 1.5f, Spark::Shape::kEmber, 0.09f);
            break;
        }
        case 4:  // sharp pieces of light around the body, they turn in steps too
            for (int i = 0; i < count(36); ++i) {
                const float step = std::floor(b) + smooth((b - std::floor(b)) * 4.0f);
                const int row = i % 3;
                const float angle = kRound * static_cast<float>(i / 3) / static_cast<float>(count(36) / 3) + step * (row % 2 == 0 ? 0.26f : -0.26f);
                Spark s;
                s.at = feet + Vec3{std::cos(angle) * 0.95f, 0.35f + 0.65f * static_cast<float>(row), std::sin(angle) * 0.95f};
                s.size = 0.075f + 0.055f * beat;
                s.color = row == 1 ? d.second : d.color;
                s.light = strength * (0.70f + 0.3f * beat);
                s.shape = static_cast<float>(Spark::Shape::kShard);
                renderer.spark(s);
            }
            break;
        case 5: {  // ribbons that wind up while the dancer turns, and petals in the wind of it
            const float at = std::fmod(b, 8.0f);
            const float turning = smooth((at - 0.6f) / 0.8f) * (1.0f - smooth((at - 5.6f) / 1.0f));
            renderer.swirl(floor, 2.5f, 0.70f, d.color, strength * (0.25f + 0.75f * turning));
            for (int i = 0; i < count(32); ++i) {
                const float v = std::fmod(seconds * 0.45f + static_cast<float>(i) / 32.0f, 1.0f);
                const float angle = v * 14.0f + kRound * props::chance(i * 5);
                const float r = 0.55f + 0.9f * v;
                Spark s;
                s.at = feet + Vec3{std::cos(angle) * r, 0.1f + 2.4f * v, std::sin(angle) * r};
                s.size = 0.07f;
                s.color = i % 3 == 0 ? d.second : d.color;
                s.light = strength * std::sin(v * kPi);
                s.turn = angle;
                s.shape = static_cast<float>(Spark::Shape::kPetal);
                renderer.spark(s);
            }
            break;
        }
        case 6: {  // a dragon of light winds around the body
            DragonLight light;
            light.place = Mat4::translation(feet) * Mat4::rotationY(seconds * 0.9f) * Mat4::rotationX(-kPi * 0.5f);
            light.back = 0.10f;
            light.front = 2.35f;
            light.radius = 0.85f;
            light.size = 2.9f;
            light.turns = 1.9f;
            light.color = d.color;
            light.light = strength;
            renderer.dragon(light);
            // Flames blow off its body, along the same way as the dragon in the shader.
            const float now = renderer.seconds();
            for (int i = 0; i < count(18); ++i) {
                const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(count(18));
                const float at = kRound * light.turns * (t - 1.0f) + now * 1.5f + 0.35f * std::sin(now * 1.1f - t * 5.0f);
                const float r = light.radius * (1.0f + 0.22f * std::sin(t * 11.0f - now * 5.0f)) * (0.55f + 0.45f * std::min(1.0f, t * 4.0f));
                const auto way = [&](float a) { return light.place.transformPoint({std::cos(a) * r, std::sin(a) * r + 0.015f, light.back + (light.front - light.back) * t}); };
                Cloud c;
                c.at = way(at);
                c.size = 0.13f + 0.05f * std::sin(static_cast<float>(i) * 2.3f);
                c.heat = 0.72f;
                c.cover = strength * 0.55f * std::min(1.0f, t * 5.0f);
                c.seed = static_cast<float>(i) * 0.37f;
                c.color = d.color;
                c.energy = 1.0f;
                c.tail = (way(at - 0.45f) - c.at) + Vec3{0.0f, 0.16f, 0.0f};
                c.flow = 2.4f;
                renderer.cloud(c);
            }
            rise(26, Spark::Shape::kEmber, 0.045f, 2.4f, 1.1f, 0.65f, false);
            break;
        }
        default:  // stars jump out on every beat
            ring(20, 1.7f, Spark::Shape::kStar, 0.14f);
            rise(26, Spark::Shape::kEmber, 0.07f, 2.6f, 1.2f, 0.40f, false);
            break;
    }
}

}  // namespace totoyo
