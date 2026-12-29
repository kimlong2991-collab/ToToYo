#pragma once

#include <array>
#include <cstddef>

#include "audio/sounds.h"
#include "core/vec3.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"

namespace totoyo {

// The dances of the heroes. Every style has its own steps, music and light. What it looks like depends only on
// the seconds since it began, so all phones show the same step.
struct Dance {
    const char* name;
    const char* about;
    Sound music;
    float beatsPerMinute;
    Vec3 color;
    Vec3 second;
};
// The number of a dance goes over the line to other phones: new ones only at the end.
constexpr std::size_t kDanceCount = 8;
extern const std::array<Dance, kDanceCount> kDances;

HeroPose dancePose(std::size_t dance, float seconds);
// Light, petals and stars around a dancer. strength: 0 to 1 while it appears. far: meters to the eye.
void drawDanceLight(SceneRenderer& renderer, std::size_t dance, float seconds, Vec3 feet, float heading, float strength, float far);

}  // namespace totoyo
