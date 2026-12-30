#pragma once

#include "game/spin_style.h"
#include "render/ui_renderer.h"

namespace totoyo {

// The lucky boxes and how they open. server/web/studio.js draws the same for the admin page.

constexpr float kBoxShowSeconds = 2.9f;  // from the tap until the flash
constexpr float kBoxOpensAt = 2.1f;      // then the lid goes up
constexpr float kBoxBeats[] = {0.75f, 1.20f, 1.65f};  // a lock turns, or the box beats

// open: 0 closed, 1 light comes out.
void luckyBox(UiRenderer& draw, SpinStyle::Box kind, float x, float y, float size, Color color, float open, float seconds);

// The box comes near, takes in energy and opens. own: the color of the box. light: the color of the best prize in it.
// strong: 0 to 3, the quality of this prize.
void boxShow(UiRenderer& draw, const SpinStyle& style, Color own, Color light, int strong, float time, float width, float high);

// What still flies around behind the prize. since: seconds after the flash began.
void boxAfter(UiRenderer& draw, Color own, Color light, int strong, float since, float width, float high);

}  // namespace totoyo
