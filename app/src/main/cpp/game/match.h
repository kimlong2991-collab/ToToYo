#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "audio/sounds.h"
#include "game/battle.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/hero_motion.h"
#include "scenes/thumbnails.h"
#include "ui/match_controls.h"
#include "ui/ui.h"
#include "world/player.h"
#include "world/world_map.h"
#include "world/world_view.h"

namespace totoyo {

// GPU models that only the match needs.
struct MatchModels {
    WorldView world;
    BattleModels battle;
    Thumbnails pictures;
    Mesh plane;
    Mesh parachute;

    void build();
};

// One visit to the island: the flight, the jump, moving around and fighting.
class Match {
public:
    explicit Match(const WorldMap& world) : world_(world) {}

    void start(uint32_t seed);
    // events may come from many fingers. With active off the world stands still behind a menu.
    void update(Ui& ui, const std::vector<PointerEvent>& events, float unitsPerPixel, bool active,
                float lookSpeed, float stepSeconds);
    void draw(SceneRenderer& renderer, const MatchModels& models, const Hero& hero, float aspect,
              float seconds, std::size_t sky, GLuint skyTexture) const;
    // renderer is the one that has just drawn the world.
    void drawControls(Ui& ui, const SceneRenderer& renderer, const MatchModels& models) const;
    // Puts something from the bag on the ground.
    void drop(Loot loot, int amount);
    // Look of the backpack, a place in kPacks.
    void setPackDesign(std::size_t design) { packDesign_ = design; }
    void drawMap(Ui& ui, Rect rect) const;

    bool wantsPause() const { return controls_.pressed(MatchButton::kPause); }
    bool wantsMap() const { return controls_.pressed(MatchButton::kMap); }
    bool wantsBag() const { return controls_.pressed(MatchButton::kBag); }
    // True from the moment the player has no health left.
    bool eliminated() const { return eliminated_; }
    // Seconds since then.
    float sinceEliminated() const { return sinceEliminated_; }

    const Battle& battle() const { return battle_; }
    Battle& battle() { return battle_; }
    // What was heard in the last update.
    const std::vector<SoundCue>& cues() const { return cues_; }
    // How loud something at a place is, from 0 to 1, and from which side it comes: -1 left, 1 right.
    void hear(Vec3 place, float* volume, float* side) const;
    // Sounds that go on: air rushing by and the plane, from 0 to 1.
    float windVolume() const;
    float planeVolume() const { return player_.travel() == Travel::kPlane ? 1.0f : 0.0f; }

    const Player& player() const { return player_; }
    // For tests and later for bots and respawns.
    Player& player() { return player_; }
    void lookTo(float yaw, float pitch) { yaw_ = yaw; pitch_ = pitch; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    Vec3 eye() const { return camera_.eye; }

private:
    void updateCamera(float stepSeconds);
    void updateBattle(float stepSeconds);
    bool onFeet() const;
    Mat4 playerPlace() const;
    bool canJumpOut() const;
    void drawCrosshair(Ui& ui) const;
    void drawHits(Ui& ui, const SceneRenderer& renderer) const;
    void drawWeapons(Ui& ui) const;
    void drawNearby(Ui& ui, const Thumbnails& pictures) const;
    void drawHealth(Ui& ui) const;
    void drawCompass(Ui& ui) const;
    void drawMiniMap(Ui& ui, GLuint mapPicture) const;

    const WorldMap& world_;
    Player player_;
    HeroMotion motion_;
    HeroPose pose_;
    MatchControls controls_;
    Battle battle_;
    std::vector<SoundCue> cues_;
    Camera camera_;
    float yaw_ = 0.0f;
    float pitch_ = -0.1f;
    float cameraReach_ = 4.0f;
    float pivotHeight_ = 1.5f;
    float aim_ = 0.0f;        // 0 to 1 while the camera moves to the weapon
    float sinceShot_ = 10.0f;
    float sinceEliminated_ = 0.0f;
    int stepsHeard_ = 0;
    std::size_t packDesign_ = 0;
    Travel lastTravel_ = Travel::kPlane;
    bool aimOn_ = false;
    bool throwing_ = false;
    bool tired_ = false;
    bool eliminated_ = false;
    bool sprintOn_ = false;
    bool cameraNew_ = true;
    std::string placeName_;
    float placeShown_ = 0.0f;
};

}  // namespace totoyo
