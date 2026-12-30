#include "render/live_effects.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "core/log.h"
#include "render/effects.h"

namespace totoyo {
namespace {

// Small helpers that every effect can use.
constexpr char kTools[] = R"GLSL(
uniform float uTime;
uniform float uPower;
uniform vec3 cDark;
uniform vec3 cMain;
uniform vec3 cLight;
const float PI = 3.14159265;
const float TAU = 6.2831853;
float hash(float n) { return fract(sin(mod(n, 6151.0) * 12.9898) * 43758.547); }
float hash2(vec2 p) { return fract(sin(dot(mod(p, 289.0), vec2(12.9898, 78.233))) * 43758.547); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x), mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}
float cloud(vec2 p) { return noise(p) * 0.53 + noise(p * 2.03 + 7.1) * 0.27 + noise(p * 4.01 + 3.7) * 0.14 + noise(p * 8.05) * 0.06; }
vec2 turn(vec2 p, float a) { float s = sin(a); float c = cos(a); return vec2(p.x * c - p.y * s, p.x * s + p.y * c); }
vec3 rainbow(float x) { return 0.5 + 0.5 * cos(TAU * (x + vec3(0.0, 0.33, 0.67))); }
float line(vec2 p, vec2 a, vec2 b) { vec2 d = b - a; return length(p - a - d * clamp(dot(p - a, d) / max(dot(d, d), 0.0001), 0.0, 1.0)); }
float glowing(float d, float r) { return exp(-max(d, 0.0) * max(d, 0.0) / max(r * r, 0.000001)); }
)GLSL";

constexpr char kPaintHead[] = R"GLSL(#version 300 es
precision highp float;
precision highp int;
in vec2 vPlace;
out vec4 fragColor;
)GLSL";

constexpr char kPaintMain[] = R"GLSL(
void main() {
    vec4 c = paint(vPlace, uTime, uPower);
    // Numbers that are none would stay in the picture for ever.
    c = mix(c, vec4(0.0), vec4(isnan(c)));
    fragColor = clamp(c, 0.0, 1.0);
}
)GLSL";

constexpr char kPaintVertex[] = R"GLSL(#version 300 es
out vec2 vPlace;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vPlace = p * 2.0 - 1.0;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

constexpr char kSparkHead[] = R"GLSL(#version 300 es
precision highp float;
precision highp int;
uniform mat4 uViewProjection;
uniform mat4 uPlace;
uniform float uPixels;
uniform float uCount;
uniform float uLength;
uniform float uAmount;
uniform int uAround;
out vec4 vColor;
flat out vec3 vForm;
// at: meters from the hand or the feet. shape: 0 ember, 1 snow, 2 ice, 3 petal, 4 star, 5 streak
struct Spark { vec3 at; float size; vec4 color; float turn; float shape; };
)GLSL";

constexpr char kSparkTools[] = R"GLSL(
#define count uCount
// A place around the gun, the hero or the blade: a goes around it, b from 0 to 1 along it, r is how far away.
vec3 around(float a, float b, float r) {
    if (uAround == 0) return vec3(cos(a) * r, sin(a) * r + 0.02, mix(-0.15, uLength, b));
    if (uAround == 1) return vec3(sin(a) * (0.28 + r), b * 1.85, cos(a) * (0.28 + r));
    return vec3(cos(a) * r, mix(0.16, 1.04, b), sin(a) * r);
}
)GLSL";

constexpr char kSparkMain[] = R"GLSL(
void main() {
    float n = float(gl_VertexID);
    Spark s = Spark(vec3(0.0), 0.03, vec4(cLight, 1.0), 0.0, 0.0);
    spark(n, uTime, uPower, s);
    vec3 at = clamp(s.at, vec3(-6.0), vec3(6.0));
    gl_Position = uViewProjection * uPlace * vec4(at, 1.0);
    float size = clamp(s.size, 0.0, 0.6) * uPixels / max(gl_Position.w, 0.1);
    gl_PointSize = clamp(size, 1.0, 120.0);
    vColor = vec4(clamp(s.color.rgb, 0.0, 4.0), clamp(s.color.a, 0.0, 1.0) * min(size, 1.0) * uAmount);
    vForm = vec3(cos(s.turn), sin(s.turn), clamp(s.shape, 0.0, 5.0));
}
)GLSL";

constexpr float kForget = 6.0f;  // seconds
constexpr std::size_t kMostText = 16 * 1024;

}  // namespace

std::string LiveEffects::paintProgram(const std::string& code) { return std::string(kPaintHead) + kTools + code + kPaintMain; }
std::string LiveEffects::sparkProgram(const std::string& code) { return std::string(kSparkHead) + kTools + kSparkTools + code + kSparkMain; }

LiveEffects::Effect* LiveEffects::effect(const std::string& name) {
    const auto known = effects_.find(name);
    if (known != effects_.end()) {
        return known->second.get();
    }
    std::unique_ptr<Effect>& made = effects_[name];
    made = std::make_unique<Effect>();
    const std::vector<uint8_t> file = load_ ? load_("effects/" + name + ".txt") : std::vector<uint8_t>();
    if (file.empty() || file.size() > kMostText) {
        LOG_ERROR("There is no effect %s", name.c_str());
        return made.get();
    }
    std::string paint;
    std::string spark;
    std::string* part = nullptr;
    std::istringstream lines(std::string(file.begin(), file.end()));
    for (std::string text; std::getline(lines, text);) {
        if (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }
        if (text.rfind("---", 0) == 0) {
            part = text.find("paint") != std::string::npos ? &paint : text.find("spark") != std::string::npos ? &spark : nullptr;
        } else if (part != nullptr) {
            *part += text + "\n";
        } else if (text.rfind("size=", 0) == 0) {
            made->size = std::clamp(std::atoi(text.c_str() + 5), 64, 512);
        } else if (text.rfind("count=", 0) == 0) {
            made->count = std::clamp(std::atoi(text.c_str() + 6), 1, 160);
        }
    }
    if (!paint.empty()) {
        made->painted = made->paint.create(kPaintVertex, paintProgram(paint).c_str());
    }
    if (!spark.empty()) {
        made->sparks = made->spark.create(sparkProgram(spark).c_str(), Effects::sparkFragment());
    }
    return made.get();
}

void LiveEffects::send(const ShaderProgram& program, const Colors& colors, float seconds, float power) {
    // After an hour numbers would get coarse on some phones.
    program.set("uTime", std::fmod(seconds, 1800.0f));
    program.set("uPower", std::clamp(power, 0.0f, 1.0f));
    program.set("cDark", colors.dark);
    program.set("cMain", colors.main);
    program.set("cLight", colors.light);
}

GLuint LiveEffects::picture(const std::string& name, const void* who, const Colors& colors, float power) {
    Effect* wanted = effect(name);
    if (!wanted->painted) {
        return 0;
    }
    Canvas& canvas = canvases_[{name, who}];
    canvas.colors = colors;
    canvas.next = std::max(canvas.next, power);
    canvas.asked = seconds_;
    if (canvas.texture == 0) {
        canvas.effect = wanted;
        canvas.size = quality_ == 0 ? std::max(64, wanted->size / 2) : wanted->size;
        canvas.power = power;
        // This can be in the middle of something else, so everything is put back.
        GLint framebuffer = 0;
        GLint view[4];
        GLint unit = 0;
        GLint array = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
        glGetIntegerv(GL_VIEWPORT, view);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &array);
        const bool states[] = {glIsEnabled(GL_BLEND) == GL_TRUE, glIsEnabled(GL_DEPTH_TEST) == GL_TRUE, glIsEnabled(GL_CULL_FACE) == GL_TRUE, glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE};
        GLboolean depth = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depth);
        glActiveTexture(GL_TEXTURE0 + 12);
        glGenTextures(1, &canvas.texture);
        glBindTexture(GL_TEXTURE_2D, canvas.texture);
        glTexStorage2D(GL_TEXTURE_2D, static_cast<GLsizei>(std::log2(static_cast<float>(canvas.size))) + 1, GL_RGBA8, canvas.size, canvas.size);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
        glGenFramebuffers(1, &canvas.buffer);
        glBindFramebuffer(GL_FRAMEBUFFER, canvas.buffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, canvas.texture, 0);
        glDepthMask(GL_FALSE);
        paint(&canvas);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(framebuffer));
        glViewport(view[0], view[1], view[2], view[3]);
        constexpr GLenum kKinds[] = {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST};
        for (int i = 0; i < 4; ++i) {
            states[i] ? glEnable(kKinds[i]) : glDisable(kKinds[i]);
        }
        glDepthMask(depth);
        glBindVertexArray(static_cast<GLuint>(array));
        glActiveTexture(static_cast<GLenum>(unit));
    }
    return canvas.texture;
}

void LiveEffects::paint(Canvas* canvas) {
    if (empty_ == 0) {
        glGenVertexArrays(1, &empty_);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, canvas->buffer);
    glViewport(0, 0, canvas->size, canvas->size);
    for (const GLenum kind : {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST}) {
        glDisable(kind);
    }
    canvas->effect->paint.use();
    send(canvas->effect->paint, canvas->colors, seconds_, canvas->power);
    glBindVertexArray(empty_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0 + 12);
    glBindTexture(GL_TEXTURE_2D, canvas->texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    canvas->painted = seconds_;
}

void LiveEffects::step(float seconds, int quality) {
    quality_ = quality;
    // The game began its time again.
    const bool again = seconds < seconds_ - 1.0f;
    seconds_ = seconds;
    std::vector<Canvas*> wanted;
    for (auto at = canvases_.begin(); at != canvases_.end();) {
        Canvas& c = at->second;
        if (again) {
            c.asked = c.painted = seconds;
        }
        if (seconds - c.asked > kForget) {
            glDeleteFramebuffers(1, &c.buffer);
            glDeleteTextures(1, &c.texture);
            at = canvases_.erase(at);
            continue;
        }
        // Weak phones paint them less often, and nobody paints what is not seen.
        const float each = quality == 0 ? 1.0f / 15.0f : 1.0f / 30.0f;
        if (seconds - c.asked < 0.3f && seconds - c.painted >= each - 0.002f) {
            wanted.push_back(&c);
        }
        ++at;
    }
    // With many of them they take turns: the one that waited longest comes first.
    std::sort(wanted.begin(), wanted.end(), [](const Canvas* a, const Canvas* b) { return a->painted < b->painted; });
    wanted.resize(std::min<std::size_t>(wanted.size(), quality == 0 ? 1 : 3));
    if (wanted.empty()) {
        return;
    }
    GLint framebuffer = 0;
    GLint view[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
    glGetIntegerv(GL_VIEWPORT, view);
    for (Canvas* c : wanted) {
        c->power = c->next;
        c->next = 0.0f;
        paint(c);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(framebuffer));
    glViewport(view[0], view[1], view[2], view[3]);
}

bool LiveEffects::hasSparks(const std::string& name) { return effect(name)->sparks; }

void LiveEffects::sparks(const std::string& name, Around around, const Mat4& place, float length, const Colors& colors, float power, float amount) {
    Effect* wanted = effect(name);
    if (wanted->sparks && queue_.size() < 10 && amount > 0.01f) {
        queue_.push_back({wanted, around, place, length, colors, power, amount});
    }
}

void LiveEffects::draw(const Mat4& viewProjection, float pixels, float seconds, int quality) {
    if (queue_.empty()) {
        return;
    }
    if (empty_ == 0) {
        glGenVertexArrays(1, &empty_);
    }
    glBindVertexArray(empty_);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
    glDepthMask(GL_FALSE);
    for (const Swarm& s : queue_) {
        const ShaderProgram& program = s.effect->spark;
        const int count = std::max(1, quality == 0 ? s.effect->count * 2 / 5 : s.effect->count);
        program.use();
        send(program, s.colors, seconds, s.power);
        program.set("uViewProjection", viewProjection);
        program.set("uPlace", s.place);
        program.set("uPixels", pixels);
        program.set("uCount", static_cast<float>(count));
        program.set("uLength", s.length);
        program.set("uAmount", std::min(1.0f, s.amount));
        program.set("uAround", static_cast<int>(s.around));
        glDrawArrays(GL_POINTS, 0, count);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    queue_.clear();
}

void LiveEffects::destroy() {
    for (auto& [name, made] : effects_) {
        made->paint.destroy();
        made->spark.destroy();
    }
    for (auto& [key, c] : canvases_) {
        glDeleteFramebuffers(1, &c.buffer);
        glDeleteTextures(1, &c.texture);
    }
    effects_.clear();
    canvases_.clear();
    queue_.clear();
    glDeleteVertexArrays(1, &empty_);
    empty_ = 0;
}

}  // namespace totoyo
