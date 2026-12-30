#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <map>
#include <vector>

#include "character/character_renderer.h"
#include "core/mat4.h"
#include "game/finishes.h"
#include "render/effects.h"
#include "render/live_effects.h"
#include "render/mesh.h"
#include "render/occlusion.h"
#include "render/shader_program.h"
#include "render/textures.h"

namespace totoyo {

struct Camera {
    Vec3 eye{0.0f, 1.5f, 5.0f};
    Vec3 target{};
    float verticalDegrees = 40.0f;
    // Moves the picture sideways and up without turning the camera, in half-screens.
    float shiftX = 0.0f;
    float shiftY = 0.0f;
};

// Light and colors of the world.
struct Environment {
    Vec3 skyTop;
    Vec3 skyLow;
    Vec3 cloud;
    Vec3 sunDirection;  // points towards the sun
    Vec3 light;         // multiplies surfaces in the light
    Vec3 shadow;        // multiplies surfaces in the shade
    Vec3 waterDeep;
    Vec3 waterShine;
    float fogStart = 60.0f;
    float fogEnd = 420.0f;
};

// Pictures of the island for the shaders. Both cover the same square of the world.
struct GroundPictures {
    GLuint height = 0;        // red: height in meters
    GLuint cover = 0;         // color of the ground, alpha: how much grass grows
    float halfSize = 1.0f;
    float heightCells = 1.0f;  // cells per side of the height picture
    const std::vector<float>* heights = nullptr;  // the same heights, row by row, one corner every 4 meters
};

// Draws the 3D world like a photo: real light, sun shadows, relief, shine and haze.
//
// A frame goes: begin, shadows, startPicture, then everything visible.
class SceneRenderer {
public:
    // pictures is content/textures.bin. Without it everything still works, with plain surfaces.
    bool create(const std::vector<uint8_t>& pictures = {}, bool small = false);
    void destroy();

    // 0 low (no shadows), 1 medium, 2 high.
    void setQuality(int quality);
    int quality() const { return quality_; }

    void begin(const Camera& camera, const Environment& environment, float aspect, float seconds);
    // Draws what throws shadows within radius of center, as seen from the sun.
    void shadows(Vec3 center, float radius, const std::function<void()>& drawThings);
    // The same for a world that stands still and things that move in it. The shadows of trees and houses are kept and
    // only drawn again, a quarter in each picture, when the place has moved. world: another number for another world.
    void shadows(Vec3 center, float radius, unsigned world, const std::function<void()>& drawStill, const std::function<void()>& drawMoving);
    void startPicture();

    // False if a ball is completely outside the picture (or outside the shadow area).
    bool sees(Vec3 center, float radius) const;
    bool drawingShadows() const { return drawingShadows_; }
    // The middle of the shadows that are drawn now.
    Vec3 shadowFocus() const { return shadowCenter_; }
    // Like sees(), but also knows what is behind walls that were given to occlusion().
    bool seesBox(Vec3 low, Vec3 high) const;
    bool seesThing(Vec3 center, float radius) const { return seesBox(center - Vec3{radius, radius, radius}, center + Vec3{radius, radius, radius}); }
    // begin() empties it.
    Occlusion& occlusion() { return occlusion_; }

    // skyTexture 0 draws the built-in sky. Otherwise it is a painted sky.
    void sky(GLuint skyTexture);
    // The rendered picture of the home screen, made by tools/lobby_picture.cpp for one camera. The camera may move a
    // little: the floor stays under the feet. Its alpha says what a point is: 0 sky, 0.5 solid, 1 water.
    enum class Plate {
        kAll,    // everything, first of all
        kFront,  // only what stands before the sky, over things that fly there
        kFloor,  // the polished floor with the shadows of the hero, over his reflection
    };
    // stage 1: a dark place with blue and purple light.
    void plate(GLuint picture, Plate part, float stage);
    // With ground pictures the water knows its depth and gets foam at the beach.
    void water(float height, const GroundPictures* ground = nullptr);
    void mesh(const Mesh& mesh, const Mat4& model);
    // A piece of the map: only its fields in view. The field around the eye comes first.
    // The shadows of the picture before are good enough, for a second picture of the same moment.
    void keepShadows() { haveShadows_ = shadowMap_.size > 0 && still_.shown >= 0; }
    void fields(const Mesh& mesh);
    // Only the fields that are at least from and less than to meters away from the eye.
    void fields(const Mesh& mesh, Vec3 eye, float from, float to);
    // Draws fields in layers: everything solid first, then the leaves so that each pixel is painted only once.
    // drawFields is called three times and has to draw the same fields every time. leaves: only these are wanted.
    void layers(const std::function<void(bool leaves)>& drawFields);
    // A person, moved by its bones. simple is for the distance.
    void character(const character::SkinnedMesh& mesh, const std::array<Mat4, character::kBoneCount>& bones, const character::CharacterLook& look, bool simple = false);
    // Everything drawn after this gets the finish, until it is called with nullptr. With a number
    // of a Material only these surfaces get it.
    void finish(const Finish* finish, int material = 0);
    // Skins with a picture get it from here when they are drawn for the first time.
    void setFinishLoader(std::function<std::vector<uint8_t>(const std::string& name)> load) {
        live_.setLoader(load);
        loadFinish_ = std::move(load);
    }
    LiveEffects& live() { return live_; }
    // How strong the next finish with an effect shines, 0 to 1: the recoil of a gun.
    void finishPower(float power) { finishPower_ = power; }
    // The lights of a finish with an effect, around a gun, a hero or a blade.
    void finishSparks(const Finish* finish, LiveEffects::Around around, const Mat4& place, float length, float power, float amount);
    void bindFinish(const ShaderProgram& program, const Finish* finish);
    // Until turned off, everything is drawn upside down below the height, as a reflection.
    void mirror(bool on, float height = 0.0f);
    // A mesh that lets the picture behind it through. opacity 1 is solid.
    // Things that fly in the air, like smoke, are drawn last and do not hide each other: solid false.
    // parts: first index and count of what is drawn, or everything.
    void clearMesh(const Mesh& mesh, const Mat4& model, float opacity, bool solid = true, const std::vector<std::pair<GLsizei, GLsizei>>* parts = nullptr);
    // Soft light around a mesh, drawn over the scene.
    void halo(const Mesh& mesh, const Mat4& model, Vec3 color, float width);
    // Dark round spot under a character.
    void groundShadow(Vec3 center, float radius, Vec3 normal = {0.0f, 1.0f, 0.0f});

    // Small lights are collected with spark() and drawn together at the end of the picture.
    void spark(const Spark& spark) {
        if (!drawingShadows_ && !mirror_) {
            sparks_.push_back(spark);
        }
    }
    // The turn of a streak that flies this way, as it is seen on the screen.
    float turnOf(Vec3 way) const { return std::atan2(dot(way, right_), dot(way, up_)); }
    // Fire and smoke, drawn before the sparks.
    void cloud(const Cloud& cloud) {
        if (!drawingShadows_ && !mirror_) {
            clouds_.push_back(cloud);
        }
    }
    // Like spark(): drawn at the end of the picture.
    void dragon(const DragonLight& dragon) {
        if (!mirror_ && !drawingShadows_ && dragons_.size() < 8) {
            dragons_.push_back(dragon);
        }
    }
    void flames(const FlameLight& flames) {
        if (!mirror_ && !drawingShadows_ && flames_.size() < 4) {
            flames_.push_back(flames);
        }
    }
    // alpha: for pictures with a clear ground.
    void drawSparks(bool alpha = false);
    void magicCircle(Vec3 center, float radius, Vec3 color, float light) { effects_.circle(center, radius, color, seconds_, light); }
    void swirl(Vec3 foot, float height, float radius, Vec3 color, float light) {
        cull(false);
        effects_.swirl(foot, height, radius, color, seconds_, light);
    }
    void beam(Vec3 foot, float height, float radius, Vec3 color, float light) {
        cull(false);
        effects_.beam(foot, height, radius, color, seconds_, light);
    }
    float seconds() const { return seconds_; }

    // For characters with their own shaders: puts the shared light code before a fragment shader,
    // sets camera and light, and turns a place over while a mirror is drawn.
    static std::string withLight(const char* fragment);
    static const char* finishCode();  // needs uNoise and uTime
    static constexpr int kNoisePlace = 2;
    void lightFor(const ShaderProgram& program) const;
    const Mat4& shadowView() const { return shadowView_; }
    Mat4 turned(const Mat4& place) const { return mirrored(place); }
    void cull(bool on);

    // Grass blades around the camera that move in the wind.
    void grass(const GroundPictures& ground, float range);

    // Place on the screen from 0 to 1, y down. Returns false if it is behind the camera.
    bool project(Vec3 world, float* x, float* y) const;

private:
    struct ShadowMap {
        GLuint buffer = 0;
        GLuint depth = 0;
        int size = 0;
    };

    void useCamera(const ShaderProgram& program) const;
    void useLight(const ShaderProgram& program) const;
    // What a surface program knows already, so nothing is sent twice.
    struct Sent {
        unsigned picture = 0;
        const Finish* finish = nullptr;
        int finishOn = 0;
        float opacity = 1.0f;
    };

    enum class Pass { kAll, kSolid, kLeafDepth, kLeaves };
    void leafSurface();
    void useSurface(const Mat4& model, float opacity, bool holes);
    void buildGrassPatch();
    Mat4 mirrored(const Mat4& model) const;

    ShaderProgram skyProgram_;
    ShaderProgram plateProgram_;
    ShaderProgram waterProgram_;
    ShaderProgram surfaceProgram_;
    ShaderProgram solidProgram_;
    ShaderProgram leafDepthProgram_;
    ShaderProgram leafProgram_;
    Pass pass_ = Pass::kAll;
    Pass leafPass_ = Pass::kAll;  // the leaf program knows this picture already
    ShaderProgram solidDepthProgram_;
    ShaderProgram haloProgram_;
    ShaderProgram spotProgram_;
    ShaderProgram depthProgram_;
    ShaderProgram grassProgram_;
    ShaderProgram lowSurfaceProgram_;
    ShaderProgram lowSolidProgram_;
    character::CharacterRenderer characters_;
    Textures textures_;
    Effects effects_;
    std::function<std::vector<uint8_t>(const std::string& name)> loadFinish_;
    std::map<std::string, GLuint> finishPictures_;
    LiveEffects live_;
    float finishPower_ = 0.0f;
    const Finish* boundFinish_ = nullptr;  // whose picture is at its place now
    std::vector<DragonLight> dragons_;
    std::vector<FlameLight> flames_;
    std::vector<Cloud> clouds_;
    std::vector<Spark> sparks_;  // keeps its memory from picture to picture
    std::array<Sent, 4> sent_;
    unsigned picture_ = 1;
    unsigned sentCharacters_ = 0;
    GLuint emptyArray_ = 0;
    GLuint noise_ = 0;
    GLuint leaves_ = 0;
    GLuint grassArray_ = 0;
    GLuint grassBlades_ = 0;
    GLuint grassPlaces_ = 0;
    GLsizei grassVertices_ = 0;
    Mesh waterMesh_;
    ShadowMap shadowMap_;
    struct StillShadows {
        ShadowMap map[2];
        Vec3 center[2];
        float radius[2] = {0.0f, 0.0f};
        int shown = -1;  // the finished one
        int next = -1;   // the one that is being drawn
        int slice = 0;
        unsigned world = 0;
        Vec3 sun;
        bool refused = false;  // this phone cannot copy shadows
    } still_;
    static constexpr int kSlices = 4;
    bool triedCopy_ = false;
    int slice_ = -1;  // the quarter that is drawn now, or -1
    Vec3 shadowSide_;
    Vec3 shadowTop_;
    ShadowMap makeShadowMap(int size, bool compared);
    static void freeShadowMap(ShadowMap* map);
    void aimShadows(Vec3 center, float radius);
    void drawShadowsInto(const ShadowMap& map, bool clear, const std::function<void()>& drawThings);

    Occlusion occlusion_;
    Camera camera_;
    Environment environment_;
    Mat4 viewProjection_;
    Mat4 shadowMatrix_;
    Mat4 shadowView_;
    Vec3 forward_;
    Vec3 right_;
    Vec3 up_;
    Vec3 shadowCenter_;
    float shadowRadius_ = 0.0f;
    float tanY_ = 1.0f;
    float aspect_ = 1.0f;
    float seconds_ = 0.0f;
    float mirrorHeight_ = 0.0f;
    const Finish* finish_ = nullptr;
    int finishOn_ = 0;
    int quality_ = 1;
    bool drawingShadows_ = false;
    bool haveShadows_ = false;
    bool mirror_ = false;
    bool culling_ = false;
    bool haveLow_ = false;
};

}  // namespace totoyo
