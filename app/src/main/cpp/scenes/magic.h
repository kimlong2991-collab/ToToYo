#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "character/gltf_character.h"
#include "core/mat4.h"
#include "render/mesh.h"
#include "render/scene_renderer.h"

// Things that fly with magic: the sailing ship over the clouds, the sword of light that carries a player down
// to the island, and what happens when somebody is knocked out.
namespace totoyo {

// A wooden sailing ship of about 35 meters. It sails along +z, like a hero looks. The deck in the middle is at y = 0.
class SkyShip {
public:
    void build();
    void destroy();
    // The model from a file. Without it a simpler ship is drawn.
    void useModel(std::shared_ptr<const character::GltfCharacter> model);
    // lod 0: close, 1: a little away, 2: far away.
    void draw(SceneRenderer& renderer, const Mat4& place, float seconds, int lod = 0) const;
    // Where a hero stands on the deck.
    static Mat4 deck(const Mat4& place, float seconds);
    // Light, clouds and sparks. Call after the sky.
    void drawMagic(SceneRenderer& renderer, const Mat4& place, float seconds, bool clouds = true) const;
    // Smoke that lies in the air below its way over the island. way: where it flies to.
    void drawTrail(SceneRenderer& renderer, Vec3 at, Vec3 way, float seconds) const;

private:
    std::shared_ptr<const character::GltfCharacter> model_;
    Mesh hull_;
    Mesh sail_;
    Mesh flag_;
    Mesh wing_;
};

class MagicModels {
public:
    static constexpr std::size_t kSwords = 5;
    void build();
    void destroy();

    // Under the feet at the place. since: seconds since it came. The light trail is drawn by drawSwordLight.
    void drawSword(SceneRenderer& renderer, const Mat4& place, std::size_t look, float size) const;
    void drawSwordLight(SceneRenderer& renderer, Vec3 feet, Vec3 velocity, std::size_t look, float seconds, float strength) const;
    static Vec3 swordColor(std::size_t look);

    // Somebody is knocked out: a circle opens, the body flies away as light, and a box stays there.
    static constexpr float kBodySeconds = 1.32f;
    static constexpr float kBoxFrom = 1.05f;  // seconds after the knockout
    // Moves the body. age: seconds since the knockout.
    static Mat4 leaving(float age);
    void drawBox(SceneRenderer& renderer, Vec3 place, float turn, float age, float gone) const;
    void drawLeaving(SceneRenderer& renderer, Vec3 place, Vec3 color, float age, float gone, float far) const;

private:
    std::array<Mesh, kSwords> swords_;
    Mesh box_;
    Mesh lid_;
};

}  // namespace totoyo
