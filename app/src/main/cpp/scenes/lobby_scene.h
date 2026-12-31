#pragma once

#include <array>

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/magic.h"
#include "scenes/vehicles.h"

namespace totoyo {

// Home: the hero on a plaza by the lake, with the temple behind them.
class LobbyScene {
public:
    void build();
    void destroy();
    // What is shown and from where.
    // Some pages of the wardrobe show one thing alone, without the hero.
    enum class Only { kHero, kThrow, kRide, kDrop };
    struct View {
        Only only = Only::kHero;
        bool chosenBlade = false;  // in the hand of the hero
        Vec3 drop{1.0f, 0.8f, 0.3f};  // color of the drop style
        float shift = 0.0f;  // moves everything sideways to make room for a panel, in half-screens
        float high = 1.02f;  // the camera looks at this height from this distance
        float far = 4.6f;
        float turn = 0.0f;   // of the hero and the vehicle, in radians
        float rideTurn = 0.0f;
        std::size_t sky = 0;
        GLuint skyTexture = 0;
        GLuint plate = 0;  // the rendered background. 0: everything is drawn from models
        const GearModels* gear = nullptr;
        const VehicleModels* vehicles = nullptr;
        const Skins* skins = nullptr;
        std::size_t pack = 0;
        int gun = 0;   // in the hands, 0: the blade
        int ride = 0;  // 0: the turtle
        float stage = 0.0f;     // 1: a dark place with blue and purple light
        float flash = 0.0f;     // 1 when something new was put on, then it fades
        float slash = 0.0f;     // 0 to 1: a stroke with the sword
        int dance = -1;         // a place in kDances
        float danced = 0.0f;
        bool showPack = false;
        bool showRide = true;
        // Friends of the party stand beside the hero.
        struct Friend {
            const Hero* hero = nullptr;  // nobody
            const Skins* skins = nullptr;
            int gun = 0;  // in the hands, 0: the blade
        };
        std::array<Friend, 3> friends{};
    };
    // Where a friend stands, and where a point of the scene is on the screen: x from the middle and y from the top,
    // both in screen heights.
    static Vec3 friendPlace(std::size_t i);
    static Point2 onScreen(const View& view, Vec3 at);
    void draw(SceneRenderer& renderer, const Hero& hero, float aspect, float seconds, const View& view) const;
    SkyShip& ship() { return ship_; }

private:
    Mesh plaza_;
    Mesh rail_;
    Mesh garden_;
    Mesh farShore_;
    SkyShip ship_;
};

}  // namespace totoyo
