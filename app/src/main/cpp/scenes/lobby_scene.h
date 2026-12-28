#pragma once

#include "render/mesh.h"
#include "render/scene_renderer.h"
#include "scenes/hero.h"
#include "scenes/pets.h"
#include "scenes/vehicles.h"

namespace totoyo {

// Home: the hero and the pet on a plaza by the lake, with the temple behind them.
class LobbyScene {
public:
    void build();
    void destroy();
    // What is shown and from where.
    struct View {
        float shift = 0.0f;  // moves everything sideways to make room for a panel, in half-screens
        float high = 1.02f;  // the camera looks at this height from this distance
        float far = 4.6f;
        float turn = 0.0f;   // of the hero, the pet and the vehicle, in radians
        float petTurn = 0.0f;
        float rideTurn = 0.0f;
        std::size_t sky = 0;
        GLuint skyTexture = 0;
        const GearModels* gear = nullptr;
        const VehicleModels* vehicles = nullptr;
        const Skins* skins = nullptr;
        std::size_t pack = 0;
        int gun = 0;   // in the hands, 0: the blade
        int ride = 0;  // 0 car, 1 motorcycle
        float stage = 0.0f;     // 1: a dark place with blue and purple light
        float flash = 0.0f;     // 1 when something new was put on, then it fades
        float slash = 0.0f;     // 0 to 1: a stroke with the sword
        bool showPack = false;
        bool showPet = true;
        bool showRide = true;
    };
    void draw(SceneRenderer& renderer, const Hero& hero, const Pet& pet, float aspect, float seconds, const View& view) const;

private:
    Mesh plaza_;
    Mesh rail_;
    Mesh garden_;
    Mesh farShore_;
    Mesh airship_;
};

}  // namespace totoyo
