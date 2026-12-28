#include "render/effects.h"

#include <algorithm>
#include <cstddef>

namespace totoyo {
namespace {

constexpr int kSwirlSteps = 48;
constexpr std::size_t kMostSparks = 1024;

constexpr char kSparkVertex[] = R"(#version 300 es
layout(location = 0) in vec4 aPlace;   // place, size
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aForm;    // turn, shape
uniform mat4 uViewProjection;
uniform float uPixels;
out vec4 vColor;
flat out vec3 vForm;
void main() {
    gl_Position = uViewProjection * vec4(aPlace.xyz, 1.0);
    float size = aPlace.w * uPixels / max(gl_Position.w, 0.1);
    gl_PointSize = clamp(size, 1.0, 180.0);
    // Smaller than a pixel: darker instead.
    vColor = vec4(aColor.rgb, aColor.a * min(size, 1.0));
    vForm = vec3(cos(aForm.x), sin(aForm.x), aForm.y);
}
)";

constexpr char kSparkFragment[] = R"(#version 300 es
precision highp float;
in vec4 vColor;
flat in vec3 vForm;
out vec4 fragColor;
void main() {
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    p = vec2(p.x * vForm.x - p.y * vForm.y, p.x * vForm.y + p.y * vForm.x);
    float r = length(p);
    float glow = max(0.0, 1.0 - r);
    float light;
    vec3 white = vec3(0.0);
    if (vForm.z < 0.5) {
        // Ember: a hot middle in a wide glow.
        light = glow * glow * 0.8;
        white = vec3(pow(glow, 7.0));
    } else if (vForm.z < 1.5) {
        // Snow crystal with six arms.
        float a = atan(p.y, p.x);
        float k = mod(a + 0.5236, 1.0472) - 0.5236;
        vec2 q = vec2(cos(k), abs(sin(k))) * r;
        float arm = 1.0 - smoothstep(0.03, 0.09, q.y);
        float twig = 1.0 - smoothstep(0.02, 0.07, abs(q.y - abs(q.x - 0.45) * 0.0 - (0.62 - q.x) * 0.55 * step(0.36, q.x)));
        light = max(arm, twig * step(0.36, q.x) * step(q.x, 0.62)) * (1.0 - smoothstep(0.72, 0.92, r)) * 0.9 + glow * glow * 0.22;
    } else if (vForm.z < 2.5) {
        // Long crystal: bright edges, one face lighter than the other.
        float body = abs(p.x) * 2.9 + abs(p.y) * 1.05;
        float edge = smoothstep(0.62, 0.86, body) * (1.0 - smoothstep(0.88, 0.95, body));
        light = (1.0 - smoothstep(0.86, 0.95, body)) * (p.x > 0.0 ? 0.50 : 0.28) + edge * 0.7 + glow * glow * 0.12;
    } else if (vForm.z < 3.5) {
        // Petal: round at one end, a small notch at the other.
        vec2 q = vec2(p.x * 1.55, p.y);
        float wide = 0.62 * sqrt(max(0.0, 1.0 - q.y * q.y)) * (0.75 + 0.35 * q.y);
        float body = 1.0 - smoothstep(wide - 0.10, wide, abs(q.x));
        body *= 1.0 - (1.0 - smoothstep(0.0, 0.14, length(vec2(q.x * 1.3, q.y - 0.96))));
        light = body * (0.55 + 0.35 * p.y) + (1.0 - smoothstep(0.0, 0.05, abs(q.x))) * body * 0.2;
    } else {
        // Star with four thin rays.
        float rays = max(0.0, 1.0 - abs(p.x) * 9.0 - abs(p.y) * 1.1) + max(0.0, 1.0 - abs(p.y) * 9.0 - abs(p.x) * 1.1);
        light = rays * 0.9 + pow(glow, 3.0) * 0.6;
        white = vec3(pow(glow, 9.0));
    }
    fragColor = vec4((vColor.rgb * light + white * 0.8) * vColor.a, 1.0);
}
)";

constexpr char kCircleVertex[] = R"(#version 300 es
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform float uRadius;
out vec2 vPlace;
void main() {
    vPlace = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    gl_Position = uViewProjection * vec4(uCenter + vec3(vPlace.x, 0.0, vPlace.y) * uRadius, 1.0);
}
)";

constexpr char kCircleFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
uniform vec3 uColor;
uniform float uTime;
uniform float uLight;
out vec4 fragColor;
float line(float d, float w) { float a = fwidth(d); return 1.0 - smoothstep(w, w + a * 1.5, abs(d)); }
void main() {
    float r = length(vPlace);
    if (r > 1.0) discard;
    float a = atan(vPlace.y, vPlace.x);
    float light = line(r - 0.95, 0.006) + line(r - 0.90, 0.003) + line(r - 0.70, 0.004) + line(r - 0.665, 0.002) + line(r - 0.36, 0.004);
    // Signs between the two outer rings.
    float turn = (a + uTime * 0.22) * 3.8197186;  // 24 around
    float cell = floor(turn);
    vec2 q = vec2(fract(turn) - 0.5, (r - 0.80) * 6.0);
    float kind = fract(sin(mod(cell, 24.0) * 12.9898) * 43758.5453);
    float sign1 = line(q.y - (kind - 0.5) * 0.5, 0.045) * step(abs(q.x), 0.26);
    sign1 += line(q.x - (fract(kind * 7.0) - 0.5) * 0.36, 0.045) * step(abs(q.y), 0.36);
    sign1 += line(q.x * (kind > 0.5 ? 1.0 : -1.0) - q.y * 0.6, 0.045) * step(abs(q.y), 0.34) * step(0.4, fract(kind * 13.0));
    light += min(sign1, 1.0) * 0.9;
    // Two squares that turn against each other.
    for (int i = 0; i < 2; ++i) {
        float t = uTime * (i == 0 ? -0.30 : 0.18) + float(i) * 0.7853982;
        vec2 s = vec2(vPlace.x * cos(t) - vPlace.y * sin(t), vPlace.x * sin(t) + vPlace.y * cos(t));
        light += line(max(abs(s.x), abs(s.y)) - 0.468, 0.0035) * 0.8;
    }
    // Petals in the middle.
    float petals = 0.20 + 0.12 * abs(cos(a * 4.0 - uTime * 0.5));
    light += line(r - petals, 0.004) * 0.9;
    // A wave runs outwards.
    float wave = fract(uTime * 0.35);
    light += (1.0 - smoothstep(0.0, 0.06, abs(r - wave))) * (1.0 - wave) * 0.30;
    light += pow(max(0.0, 1.0 - abs(r - 0.80) * 6.0), 2.0) * 0.10 + (1.0 - r) * 0.10;
    light *= 0.80 + 0.20 * sin(uTime * 2.1);
    fragColor = vec4((uColor * light + vec3(max(light - 0.75, 0.0) * 0.35)) * uLight, 1.0);
}
)";

constexpr char kSwirlVertex[] = R"(#version 300 es
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform float uRadius;
uniform float uHeight;
uniform float uTime;
out vec2 vPlace;
void main() {
    float v = float(gl_VertexID >> 1) / 48.0;
    float side = float(gl_VertexID & 1) * 2.0 - 1.0;
    float a = v * 8.0 - uTime * 2.4 + float(gl_InstanceID) * 3.14159265;
    float rise = fract(uTime * 0.16 + float(gl_InstanceID) * 0.5);
    float r = uRadius * (0.80 + 0.35 * sin(v * 3.14159265));
    float wide = 0.055 * sin(v * 3.14159265);
    vec3 world = uCenter + vec3(sin(a) * r, uHeight * (rise * 0.35 + v * 0.65) + side * wide, cos(a) * r);
    vPlace = vec2(side, v);
    gl_Position = uViewProjection * vec4(world, 1.0);
    vPlace.x *= sin(rise * 3.14159265);
}
)";

constexpr char kSwirlFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
uniform vec3 uColor;
uniform float uLight;
uniform float uTime;
out vec4 fragColor;
void main() {
    float body = pow(max(0.0, 1.0 - abs(vPlace.x)), 1.5);
    float ends = sin(clamp(vPlace.y, 0.0, 1.0) * 3.14159265);
    float flow = 0.65 + 0.35 * sin(vPlace.y * 26.0 - uTime * 7.0);
    float light = body * ends * flow;
    fragColor = vec4((uColor * light + vec3(pow(light, 4.0) * 0.6)) * uLight, 1.0);
}
)";

void add(bool on) {
    if (on) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
        glDepthMask(GL_FALSE);
    } else {
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}

}  // namespace

bool Effects::create() {
    if (!sparkProgram_.create(kSparkVertex, kSparkFragment) || !circleProgram_.create(kCircleVertex, kCircleFragment) ||
        !swirlProgram_.create(kSwirlVertex, kSwirlFragment)) {
        return false;
    }
    glGenVertexArrays(1, &empty_);
    glGenVertexArrays(1, &array_);
    glGenBuffers(1, &buffer_);
    glBindVertexArray(array_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kMostSparks * sizeof(Spark)), nullptr, GL_STREAM_DRAW);
    const auto place = [](std::size_t offset) { return reinterpret_cast<const void*>(offset); };
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Spark), place(offsetof(Spark, at)));
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Spark), place(offsetof(Spark, color)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Spark), place(offsetof(Spark, turn)));
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
    }
    glBindVertexArray(0);
    return true;
}

void Effects::destroy() {
    for (ShaderProgram* program : {&sparkProgram_, &circleProgram_, &swirlProgram_}) {
        program->destroy();
    }
    glDeleteVertexArrays(1, &array_);
    glDeleteVertexArrays(1, &empty_);
    glDeleteBuffers(1, &buffer_);
    array_ = empty_ = buffer_ = 0;
}

void Effects::sparks(const std::vector<Spark>& list) {
    const std::size_t count = std::min(list.size(), kMostSparks);
    if (count == 0) {
        return;
    }
    sparkProgram_.use();
    sparkProgram_.set("uViewProjection", viewProjection_);
    sparkProgram_.set("uPixels", pixels_);
    glBindVertexArray(array_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    // A new store each time, so the driver never waits for the last picture.
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(kMostSparks * sizeof(Spark)), nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(count * sizeof(Spark)), list.data());
    add(true);
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(count));
    add(false);
}

void Effects::circle(Vec3 center, float radius, Vec3 color, float seconds, float light) {
    circleProgram_.use();
    circleProgram_.set("uViewProjection", viewProjection_);
    circleProgram_.set("uCenter", center);
    circleProgram_.set("uRadius", radius);
    circleProgram_.set("uColor", color);
    circleProgram_.set("uTime", seconds);
    circleProgram_.set("uLight", light);
    glBindVertexArray(empty_);
    add(true);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    add(false);
}

void Effects::swirl(Vec3 foot, float height, float radius, Vec3 color, float seconds, float light) {
    swirlProgram_.use();
    swirlProgram_.set("uViewProjection", viewProjection_);
    swirlProgram_.set("uCenter", foot);
    swirlProgram_.set("uRadius", radius);
    swirlProgram_.set("uHeight", height);
    swirlProgram_.set("uColor", color);
    swirlProgram_.set("uTime", seconds);
    swirlProgram_.set("uLight", light);
    glBindVertexArray(empty_);
    add(true);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (kSwirlSteps + 1) * 2, 2);
    add(false);
}

}  // namespace totoyo
