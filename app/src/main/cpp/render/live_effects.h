#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/color.h"
#include "core/mat4.h"
#include "render/shader_program.h"

namespace totoyo {

// Effects that were written on the admin page. They come with the download as text files, effects/NAME.txt:
//
//   size=256
//   count=80
//   --- paint
//   vec4 paint(vec2 p, float t, float k) { ... }        a moving picture: for skins, the wheel, the boxes
//   --- spark
//   void spark(float n, float t, float k, inout Spark s) { ... }      lights that fly around a gun or a hero
//
// The code runs only on the graphics chip. It sees nothing but the time, three colors and a power from 0 to 1.
// The server lets only code through that ends for sure and is not too heavy (server/src/effect.rs). An effect with
// a mistake is simply not there.
class LiveEffects {
public:
    struct Colors {
        Vec3 dark{0.1f, 0.1f, 0.1f};
        Vec3 main{0.5f, 0.5f, 0.5f};
        Vec3 light{1.0f, 1.0f, 1.0f};
    };
    // What the lights fly around.
    enum class Around { kGun, kBody, kBlade };

    using Load = std::function<std::vector<uint8_t>(const std::string& name)>;
    void setLoader(Load load) { load_ = std::move(load); }
    void destroy();

    // The picture of an effect as it looks now. who: who shows it, each has its own time and power.
    // 0 if there is no such effect. It is painted again in the next step() for as long as somebody asks for it.
    GLuint picture(const std::string& effect, const void* who, const Colors& colors, float power);
    // Once at the beginning of each picture of the game.
    void step(float seconds, int quality);

    bool hasSparks(const std::string& effect);
    // Lights for this picture. length: of the gun, in meters.
    void sparks(const std::string& effect, Around around, const Mat4& place, float length, const Colors& colors, float power, float amount);
    void draw(const Mat4& viewProjection, float pixels, float seconds, int quality);
    void clear() { queue_.clear(); }

    // The programs around the code. The admin page has the same ones (server/web/effects.js).
    static std::string paintProgram(const std::string& code);
    static std::string sparkProgram(const std::string& code);

private:
    struct Effect {
        ShaderProgram paint;
        ShaderProgram spark;
        int size = 256;
        int count = 60;
        bool painted = false;
        bool sparks = false;
    };
    struct Canvas {
        Effect* effect = nullptr;
        GLuint texture = 0;
        GLuint buffer = 0;
        int size = 0;
        Colors colors;
        float power = 0.0f;
        float next = 0.0f;    // the highest power that was asked for since the last step
        float painted = -1.0f;
        float asked = 0.0f;
    };
    struct Swarm {
        Effect* effect;
        Around around;
        Mat4 place;
        float length;
        Colors colors;
        float power;
        float amount;
    };

    Effect* effect(const std::string& name);
    void paint(Canvas* canvas);
    static void send(const ShaderProgram& program, const Colors& colors, float seconds, float power);

    Load load_;
    std::map<std::string, std::unique_ptr<Effect>> effects_;
    std::map<std::pair<std::string, const void*>, Canvas> canvases_;
    std::vector<Swarm> queue_;
    GLuint empty_ = 0;
    float seconds_ = 0.0f;
    int quality_ = 1;
};

}  // namespace totoyo
