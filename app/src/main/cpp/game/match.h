#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/hero_motion.h"
#include "ui/match_controls.h"
#include "ui/ui.h"
#include "world/player.h"
#include "world/world_map.h"
#include "world/world_view.h"

namespace totoyo {

// GPU models that only the match needs.
struct MatchModels {
    WorldView world;
    Mesh plane;
    Mesh parachute;

    void build();
};

// One visit to the island: the flight, the jump and moving around.
class Match {
public:
    explicit Match(const WorldMap& world) : world_(world) {}

    void start(uint32_t seed);
    // events may come from many fingers. With active off the world stands still behind a menu.
    void update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel, bool active,
                float lookSpeed, float stepSeconds);
    void draw(SceneRenderer& renderer, const MatchModels& models, const Hero& hero, float aspect,
              float seconds, std::size_t sky, GLuint skyTexture) const;
    void drawControls(Ui& ui, GLuint mapPicture) const;
    void drawMap(Ui& ui, Rect rect) const;

    bool wantsPause() const { return controls_.pressed(MatchButton::kPause); }
    bool wantsMap() const { return controls_.pressed(MatchButton::kMap); }

    const Player& player() const { return player_; }
    // For tests and later for bots and respawns.
    Player& player() { return player_; }
    void lookTo(float yaw, float pitch) { yaw_ = yaw; pitch_ = pitch; }
    float yaw() const { return yaw_; }

private:
    void updateCamera(float stepSeconds);
    bool canJumpOut() const;
    void drawCompass(Ui& ui) const;
    void drawMiniMap(Ui& ui, GLuint mapPicture) const;

    const WorldMap& world_;
    Player player_;
    HeroMotion motion_;
    HeroPose pose_;
    MatchControls controls_;
    Camera camera_;
    float yaw_ = 0.0f;
    float pitch_ = -0.1f;
    float cameraReach_ = 4.0f;
    float pivotHeight_ = 1.5f;
    bool sprintOn_ = false;
    bool cameraNew_ = true;
    std::string placeName_;
    float placeShown_ = 0.0f;
};

}  // namespace totoyo
