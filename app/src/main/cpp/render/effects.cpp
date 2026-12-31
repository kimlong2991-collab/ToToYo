#include "render/effects.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>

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
        // Ember: a small white hot grain, its light fades quickly around it.
        light = pow(glow, 3.0) * 0.55 + pow(glow, 9.0) * 0.8;
        white = vec3(pow(glow, 14.0));
    } else if (vForm.z < 1.5) {
        // Snow, a little out of focus and never quite round.
        float a = atan(p.y, p.x);
        float edge = 0.62 + 0.10 * sin(a * 3.0 + vForm.x * 9.0) + 0.06 * sin(a * 7.0 + vForm.y * 5.0);
        light = (1.0 - smoothstep(edge * 0.35, edge, r)) * 0.62 + glow * glow * 0.10;
        white = vec3(light * 0.25);
    } else if (vForm.z < 2.5) {
        // A splinter of ice: mostly clear, one face mirrors the light when it turns.
        float body = abs(p.x) * (2.7 + p.y * 0.9) + abs(p.y + p.x * 0.35) * 1.05;
        float inside = 1.0 - smoothstep(0.70, 0.92, body);
        float glint = pow(abs(vForm.x), 14.0);
        float face = smoothstep(-0.25, 0.25, p.x + p.y * 0.3);
        light = inside * (0.10 + 0.22 * face + glint * face * 1.3) + smoothstep(0.45, 0.80, body) * inside * 0.35;
        white = vec3(inside * glint * face * 0.7);
    } else if (vForm.z < 3.5) {
        // Petal: thin, bent, it turns over in the air.
        float open = 0.30 + 0.70 * abs(vForm.x);
        vec2 q = vec2(p.x * 1.45 / open, p.y);
        float wide = 0.66 * sqrt(max(0.0, 1.0 - q.y * q.y)) * (0.75 + 0.35 * q.y);
        float body = 1.0 - smoothstep(wide - 0.16, wide, abs(q.x));
        body *= 1.0 - (1.0 - smoothstep(0.0, 0.14, length(vec2(q.x * 1.3, q.y - 0.96))));
        float vein = 0.86 + 0.14 * sin(q.x * 26.0 / (1.2 + q.y));
        light = body * vein * (0.34 + 0.24 * p.y + 0.22 * q.x);
        white = vec3(body * 0.10 * open);
    } else if (vForm.z < 4.5) {
        // A bright grain. The eye sees short soft rays around it.
        float rays = exp(-abs(p.x) * 26.0) * pow(max(0.0, 1.0 - abs(p.y)), 3.0) + exp(-abs(p.y) * 26.0) * pow(max(0.0, 1.0 - abs(p.x)), 3.0);
        light = rays * 0.22 + pow(glow, 4.0) * 0.55;
        white = vec3(pow(glow, 16.0) * 1.1);
    } else {
        // A spark that is too fast for the eye: a thin line, hot in front, cooling down behind.
        float along = clamp(p.y * 0.5 + 0.5, 0.0, 1.0);
        float line = exp(-p.x * p.x * (260.0 - 120.0 * along)) * smoothstep(0.0, 0.85, along) * (1.0 - smoothstep(0.90, 1.0, along));
        light = line * 1.15 + exp(-p.x * p.x * 26.0) * smoothstep(0.1, 0.9, along) * (1.0 - smoothstep(0.80, 1.0, along)) * 0.12;
        white = vec3(line * smoothstep(0.45, 0.95, along) * 0.85);
    }
    fragColor = vec4((vColor.rgb * light + white * 0.8) * vColor.a, 1.0);
}
)";

constexpr std::size_t kMostClouds = 200;

constexpr char kCloudVertex[] = R"(#version 300 es
layout(location = 0) in vec4 aPlace;   // place, size
layout(location = 1) in vec4 aForm;    // heat, cover, seed, shade
layout(location = 2) in vec4 aColor;   // color, energy
layout(location = 3) in vec4 aTail;    // way and length, flow
uniform mat4 uViewProjection;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec3 uEye;
out vec2 vPlace;
flat out vec4 vForm;
flat out vec4 vColor;
flat out vec2 vFlow;   // flow, how long it is for its width
void main() {
    vPlace = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    vForm = aForm;
    vColor = aColor;
    vec3 at = aPlace.xyz + (uRight * vPlace.x + uUp * vPlace.y) * aPlace.w;
    float pull = length(aTail.xyz);
    vFlow = vec2(aTail.w, 1.0);
    if (pull > 0.001) {
        // A flame lies along its tail and still looks at the camera. Seen from its end it is round again.
        vec3 way = aTail.xyz / pull;
        vec3 look = normalize(uEye - aPlace.xyz);
        vec3 side = cross(way, look);
        float flat1 = length(side);
        side = flat1 > 0.05 ? side / flat1 : uRight;
        vec3 along = mix(uUp, way, smoothstep(0.05, 0.25, flat1));
        float half1 = aPlace.w + pull * 0.5 * flat1;
        at = aPlace.xyz + way * (pull * 0.5) + side * (vPlace.x * aPlace.w) + along * (vPlace.y * half1);
        vFlow.y = half1 / aPlace.w;
    }
    gl_Position = uViewProjection * vec4(at, 1.0);
}
)";

constexpr char kCloudFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
flat in vec4 vForm;
flat in vec4 vColor;
flat in vec2 vFlow;
uniform vec2 uSun;     // where the sun is, seen from the camera
uniform vec3 uLight;
uniform float uTime;
out vec4 fragColor;
float hash(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
    // A flame is round in front and gets thin at its tail.
    vec2 shape = vPlace;
    float pulled = smoothstep(1.0, 1.6, vFlow.y);
    shape.x /= 1.0 - 0.62 * pulled * smoothstep(-0.6, 1.0, vPlace.y);
    float r = length(shape);
    if (r > 1.0) discard;
    vec2 p = vec2(vPlace.x, vPlace.y * mix(1.0, vFlow.y * 0.62, pulled)) * 1.9 + vForm.z * 17.0;
    p.y -= uTime * vFlow.x;
    float a = noise(p) * 0.55 + noise(p * 2.3 + 7.1) * 0.30 + noise(p * 5.1 + 3.7) * 0.15;
    // Curls grow out of the middle; the edge is torn.
    float body = 1.0 - smoothstep(0.30, 1.0, r + (a - 0.5) * 1.05);
    if (body < 0.01) discard;
    float cover = clamp(body * 1.5, 0.0, 1.0) * vForm.y;
    // The side to the sun is lighter, deep folds are darker.
    float bright = 0.52 + 0.42 * dot(vPlace, uSun) + (a - 0.5) * 0.9;
    vec3 smoke = uLight * vColor.rgb * (0.10 + 0.80 * vForm.w) * clamp(bright, 0.12, 1.25);
    // Fire: white in the middle, then yellow, orange and dark red where it cools down.
    float hot = clamp(vForm.x * 1.65 - (1.0 - body) * 0.75 + (a - 0.52) * 1.5, 0.0, 1.3);
    vec3 fire = vec3(smoothstep(0.02, 0.42, hot), smoothstep(0.22, 0.86, hot) * 0.80, smoothstep(0.66, 1.25, hot) * 0.75) * 1.25;
    float burns = smoothstep(0.05, 0.34, hot) * step(0.01, vForm.x);
    if (vColor.a > 0.0) {
        // Energy burns like fire, but in its own color. By day a flame also covers what is behind it, or it would only be white.
        vec3 c = vColor.rgb;
        vec3 deep = c * c * smoothstep(0.02, 0.40, hot) * 0.72 + c * smoothstep(0.36, 1.0, hot) * 0.34;
        vec3 light = deep + (vec3(1.0) - deep) * smoothstep(0.80, 1.30, hot) * 0.85;
        fragColor = vec4(light * cover, cover * burns * 0.80);
        return;
    }
    fragColor = vec4(mix(smoke, fire, burns) * cover, cover * (1.0 - 0.45 * burns));
}
)";

// The painted flames run back along the gun and rise. Every point looks where its fire came from.
constexpr char kFlameVertex[] = R"(#version 300 es
precision highp float;
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform vec4 uForm;    // wide, high, apart
uniform vec3 uMiddle;
out vec2 vUv;
void main() {
    vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    vUv = mix(vec2(-0.05, -0.30), vec2(1.12, 1.10), p);
    float side = float(gl_InstanceID) * 2.0 - 1.0;
    gl_Position = uViewProjection * uModel * vec4(uMiddle + vec3(side * uForm.z, (0.5 - vUv.y) * uForm.y, (0.5 - vUv.x) * uForm.x), 1.0);
}
)";
constexpr char kFlameFragment[] = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform sampler2D uPicture;
uniform vec3 uColor;
uniform vec3 uInner;
uniform vec3 uCore;
uniform vec4 uBurn;  // time, light, power, 1 if the ground of the picture is clear
uniform vec4 uBare;
out vec4 fragColor;
float cell(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(cell(i), cell(i + vec2(1.0, 0.0)), f.x), mix(cell(i + vec2(0.0, 1.0)), cell(i + vec2(1.0, 1.0)), f.x), f.y);
}
float fire(vec2 uv) {
    vec2 in01 = step(vec2(0.0), uv) * step(uv, vec2(1.0));
    vec2 bare = step(uBare.xy, uv) * step(uv, uBare.zw);
    return texture(uPicture, clamp(uv, vec2(0.0), vec2(1.0))).a * in01.x * in01.y * (1.0 - bare.x * bare.y);
}
void main() {
    float t = uBurn.x;
    vec2 p = vec2(vUv.x * 3.0, vUv.y);
    float a = noise(p * vec2(9.0, 11.0) + vec2(-t * 3.4, t * 2.6));
    float b = noise(p * vec2(21.0, 25.0) + vec2(-t * 5.2, t * 4.4));
    vec2 wave = (vec2(a, b) - 0.5) * vec2(0.012, 0.030);
    float reach = 1.0 + 1.6 * uBurn.z;
    float heat = 0.0;
    for (int i = 0; i < 5; ++i) {
        // The further from its root, the thinner and the more torn.
        float k = float(i) / 4.0;
        float f = fire(vUv + wave * (0.4 + 1.6 * k) + vec2(-0.034, 0.085) * k * reach);
        heat = max(heat, f * (1.0 - 0.80 * k) * smoothstep(0.62 * k - 0.10, 0.62 * k + 0.35, 0.55 * a + 0.45 * b + 0.12));
    }
    // Thin bright threads inside, deep color outside. Two sheets of it lie over each other.
    float thread = 1.0 - abs(2.0 * noise(p * vec2(13.0, 17.0) + vec2(-t * 4.0, t * 3.0) + a * 2.0) - 1.0);
    heat *= uBurn.y * (0.45 + 0.55 * b + 0.8 * uBurn.z);
    vec3 color = uColor * heat * 0.62 + uInner * heat * heat * (0.25 + 0.75 * thread) + uCore * pow(thread, 6.0) * heat * heat;
    fragColor = vec4(color, clamp(heat * 1.15, 0.0, 1.0) * uBurn.w);
}
)";
constexpr char kBeamVertex[] = R"(#version 300 es
uniform mat4 uViewProjection;
uniform vec3 uFoot;
uniform vec3 uSide;
uniform vec2 uSize;     // half the width, height
out vec2 vPlace;
void main() {
    vPlace = vec2(float(gl_VertexID & 1) * 2.0 - 1.0, float(gl_VertexID >> 1));
    vec3 at = uFoot + uSide * (vPlace.x * uSize.x) + vec3(0.0, vPlace.y * uSize.y, 0.0);
    gl_Position = uViewProjection * vec4(at, 1.0);
}
)";

constexpr char kBeamFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
uniform vec2 uSize;
uniform vec3 uColor;
uniform float uTime;
uniform float uLight;
out vec4 fragColor;
float hash(float p) { return fract(sin(p * 127.1) * 43758.5453); }
float cell(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(cell(i), cell(i + vec2(1.0, 0.0)), f.x), mix(cell(i + vec2(0.0, 1.0)), cell(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
    float x = vPlace.x;
    float up = vPlace.y;
    // Dust in the light drifts up, so the light is never even.
    vec2 q = vec2(x * 1.6, up * uSize.y * 0.30 - uTime * 0.55);
    float dust = noise(q * 1.7 + 3.0) * 0.6 + noise(q * vec2(5.0, 3.1) - uTime * 0.2) * 0.4;
    float bend = (dust - 0.5) * 0.35;
    float body = exp(-(x + bend) * (x + bend) * 5.0) * (1.0 - x * x) * (0.45 + 1.1 * dust);
    float core = exp(-(x + bend * 0.5) * (x + bend * 0.5) * 34.0) * (0.35 + 0.9 * dust);
    // Threads of light fly up, each with its own speed.
    float lane = floor((x + 1.0) * 9.0);
    float own = hash(lane);
    float run = fract(up * uSize.y * (0.10 + 0.10 * own) - uTime * (0.9 + 1.3 * own) + own * 7.0);
    float inLane = 1.0 - abs(fract((x + 1.0) * 9.0) * 2.0 - 1.0);
    float thread = smoothstep(0.55, 1.0, run) * (1.0 - smoothstep(0.97, 1.0, run)) * inLane * inLane;
    float fade = pow(1.0 - up, 1.6) * smoothstep(0.0, 0.25 / uSize.y, up);
    vec3 light = uColor * (body * 0.55 + thread * body * 0.9) + mix(uColor, vec3(1.0, 0.98, 0.92), 0.65) * core * 0.55;
    fragColor = vec4(light * fade * uLight, 1.0);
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
// A line that glows: hot in the middle, its light spreads softly.
float line(float d, float w) { float a = max(fwidth(d), 0.0005); float e = abs(d); return (1.0 - smoothstep(w * 0.4, w + a * 1.5, e)) * 0.75 + exp(-e / (w * 3.2 + a)) * 0.30; }
float cell2(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(cell2(i), cell2(i + vec2(1.0, 0.0)), f.x), mix(cell2(i + vec2(0.0, 1.0)), cell2(i + vec2(1.0, 1.0)), f.x), f.y);
}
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
    // It burns unevenly: some places are white hot, others almost cold, and that wanders.
    vec2 g = vPlace * 6.0;
    float burn = noise(g + vec2(uTime * 0.35, -uTime * 0.22)) * 0.6 + noise(g * 2.7 - vec2(uTime * 0.6, uTime * 0.4)) * 0.4;
    light *= smoothstep(0.18, 0.78, burn) * 1.5 + 0.12;
    // Glowing mist lies low over it.
    float mist = noise(vPlace * 3.1 + vec2(-uTime * 0.18, uTime * 0.13)) * noise(vPlace * 5.3 - uTime * 0.21);
    light += mist * (1.0 - smoothstep(0.55, 1.0, r)) * 0.42;
    vec3 c = mix(uColor * uColor, uColor, clamp(light, 0.0, 1.0));
    fragColor = vec4((c * light + vec3(max(light - 0.70, 0.0) * 0.55)) * uLight * (1.0 - smoothstep(0.97, 1.0, r)), 1.0);
}
)";

constexpr char kSwirlVertex[] = R"(#version 300 es
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform float uRadius;
uniform float uHeight;
uniform float uTime;
out vec2 vPlace;
out float vSeen;
void main() {
    float v = float(gl_VertexID >> 1) / 48.0;
    float side = float(gl_VertexID & 1) * 2.0 - 1.0;
    float a = v * 8.0 - uTime * 2.4 + float(gl_InstanceID) * 3.14159265;
    float rise = fract(uTime * 0.16 + float(gl_InstanceID) * 0.5);
    float r = uRadius * (0.80 + 0.35 * sin(v * 3.14159265));
    float wide = 0.150 * sin(v * 3.14159265);
    vec3 world = uCenter + vec3(sin(a) * r, uHeight * (rise * 0.35 + v * 0.65) + side * wide, cos(a) * r);
    vPlace = vec2(side, v);
    gl_Position = uViewProjection * vec4(world, 1.0);
    // Comes and goes softly, and also where it turns away around the hero: no hard edge there.
    vec2 ahead = normalize(vec2(uViewProjection[0][3], uViewProjection[2][3]) + vec2(0.0, 1e-5));
    vSeen = sin(rise * 3.14159265) * smoothstep(0.05, 0.60, abs(dot(vec2(sin(a), cos(a)), ahead)));
}
)";

constexpr char kSwirlFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
in float vSeen;
uniform vec3 uColor;
uniform float uLight;
uniform float uTime;
out vec4 fragColor;
float cell(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(cell(i), cell(i + vec2(1.0, 0.0)), f.x), mix(cell(i + vec2(0.0, 1.0)), cell(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
    float ends = sin(clamp(vPlace.y, 0.0, 1.0) * 3.14159265);
    float edge = max(0.0, 1.0 - vPlace.x * vPlace.x);
    // Thin threads that cross and part again, in a veil of light.
    float threads = 0.0;
    for (int i = 0; i < 3; ++i) {
        float k = float(i);
        float at = (noise(vec2(vPlace.y * (7.0 + 3.0 * k) - uTime * (1.6 + 0.5 * k), k * 9.7)) - 0.5) * 1.5;
        float d = (vPlace.x - at) * (9.0 + 4.0 * k);
        threads += exp(-d * d) * (0.4 + 0.9 * noise(vec2(vPlace.y * 14.0 - uTime * 3.4, k * 5.1 + 2.0)));
    }
    float veil = noise(vec2(vPlace.y * 9.0 - uTime * 1.8, vPlace.x * 1.6 + 4.0));
    float light = (threads * 0.85 + veil * veil * 0.38) * edge * ends * vSeen;
    fragColor = vec4((uColor * light + vec3(max(light - 0.55, 0.0) * 0.7)) * uLight, 1.0);
}
)";

// The dragon is built straight. Here it is bent around the axis of the gun, so it can move like a snake.
constexpr char kDragonVertex[] = R"(#version 300 es
layout(location = 0) in vec4 aPlace;   // across, up, along: meters from the middle of the body. w: place from tail (0) to head (1)
layout(location = 1) in vec4 aNormal;  // w: how hot this part is
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform vec4 uForm;    // back, front, radius, turns
uniform vec2 uGrow;    // size, thickness of the glow around it
uniform vec3 uEye;
uniform float uTime;
out vec3 vNormal;
out vec3 vToEye;
out vec3 vPlace;
out float vHeat;
vec3 path(float t) {
    float a = 6.2831853 * uForm.w * (t - 1.0) + uTime * 1.5 + 0.35 * sin(uTime * 1.1 - t * 5.0);
    float r = uForm.z * (1.0 + 0.22 * sin(t * 11.0 - uTime * 5.0)) * (0.55 + 0.45 * smoothstep(0.0, 0.25, t));
    float z = mix(uForm.x, uForm.y, t) + 0.018 * sin(t * 9.0 - uTime * 3.0);
    return vec3(cos(a) * r, sin(a) * r + 0.015, z);
}
void main() {
    float t = aPlace.w;
    vec3 here = path(t);
    vec3 along = normalize(path(t + 0.012) - path(t - 0.012));
    // The head looks more forward than the body.
    along = normalize(mix(along, vec3(0.0, 0.25, 1.0), smoothstep(0.93, 1.0, t) * 0.55));
    vec3 up = normalize(vec3(here.x, here.y - 0.015, 0.0));
    vec3 side = normalize(cross(up, along));
    up = cross(along, side);
    vec3 n = side * aNormal.x + up * aNormal.y + along * aNormal.z;
    vec3 p = here + (side * aPlace.x + up * aPlace.y + along * aPlace.z) * uGrow.x + n * uGrow.y;
    vec4 world = uModel * vec4(p, 1.0);
    vNormal = mat3(uModel) * n;
    vToEye = uEye - world.xyz;
    vPlace = vec3(aPlace.xy, t);
    vHeat = aNormal.w;
    gl_Position = uViewProjection * world;
}
)";

constexpr char kDragonFragment[] = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec3 vToEye;
in vec3 vPlace;
in float vHeat;
uniform vec3 uColor;
uniform float uLight;
uniform float uTime;
uniform float uGlow;
out vec4 fragColor;
float cell(vec2 p) { p = fract(p * vec2(0.1031, 0.1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(cell(i), cell(i + vec2(1.0, 0.0)), f.x), mix(cell(i + vec2(0.0, 1.0)), cell(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
    float face = abs(dot(normalize(vNormal), normalize(vToEye)));
    float ends = smoothstep(0.0, 0.10, vPlace.z);
    if (uGlow > 0.5) {
        // A soft cloud of light around the body.
        float torn = noise(vec2(vPlace.z * 46.0 - uTime * 3.6, vPlace.x * 60.0 + vPlace.y * 40.0));
        float soft = pow(face, 1.8) * (0.10 + 0.52 * torn * torn) * ends * uLight;
        fragColor = vec4(uColor * soft, soft * 0.15);
        return;
    }
    // Scales in rows, a wave of light that runs to the head, bright edges.
    float around = atan(vPlace.x, vPlace.y) * 2.2;
    float row = vPlace.z * 74.0;
    vec2 cell = vec2(fract(around + step(1.0, mod(row, 2.0)) * 0.5) - 0.5, fract(row));
    float scale = smoothstep(0.30, 0.62, length(vec2(cell.x * 1.2, cell.y - 0.1)));
    float wave = pow(0.5 + 0.5 * sin(vPlace.z * 13.0 - uTime * 7.0), 3.0);
    float edge = pow(1.0 - face, 1.6);
    float light = 0.50 + 0.38 * scale * (1.0 - vHeat) + 0.75 * wave + 0.9 * edge;
    vec3 color = uColor * light + (vec3(1.0, 0.95, 0.82) - uColor * 0.4) * clamp(wave * 0.45 + edge * 0.35 + vHeat * 1.1, 0.0, 1.0);
    // The body is fire that runs from the head to the tail: bright veins, dark gaps between them.
    float burn = noise(vec2(vPlace.z * 58.0 + uTime * 4.2, around * 1.3)) * 0.62 + noise(vec2(vPlace.z * 130.0 + uTime * 7.0, around * 2.9)) * 0.38;
    float vein = smoothstep(0.34, 0.80, burn);
    color = mix(uColor * uColor * 0.42, color * 1.12, clamp(vein + vHeat * 1.2 + edge * 0.25, 0.0, 1.0)) + (vec3(1.0) - uColor * 0.5) * smoothstep(0.66, 0.92, burn) * 0.55;
    float cover = clamp(0.38 + 0.55 * vein + 0.20 * edge + vHeat, 0.0, 1.0) * ends * uLight;
    fragColor = vec4(color * cover, cover);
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

const char* Effects::sparkFragment() { return kSparkFragment; }

bool Effects::create() {
    if (!sparkProgram_.create(kSparkVertex, kSparkFragment) || !circleProgram_.create(kCircleVertex, kCircleFragment) ||
        !swirlProgram_.create(kSwirlVertex, kSwirlFragment) || !beamProgram_.create(kBeamVertex, kBeamFragment) || !flameProgram_.create(kFlameVertex, kFlameFragment) || !dragonProgram_.create(kDragonVertex, kDragonFragment)) {
        return false;
    }
    if (!cloudProgram_.create(kCloudVertex, kCloudFragment)) {
        return false;
    }
    glGenVertexArrays(1, &cloudArray_);
    glGenBuffers(1, &cloudBuffer_);
    glBindVertexArray(cloudArray_);
    glBindBuffer(GL_ARRAY_BUFFER, cloudBuffer_);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Cloud), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Cloud), reinterpret_cast<const void*>(offsetof(Cloud, heat)));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Cloud), reinterpret_cast<const void*>(offsetof(Cloud, color)));
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(Cloud), reinterpret_cast<const void*>(offsetof(Cloud, tail)));
    for (GLuint i = 0; i < 4; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribDivisor(i, 1);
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
    buildDragon();
    return true;
}

void Effects::destroy() {
    for (ShaderProgram* program : {&sparkProgram_, &cloudProgram_, &circleProgram_, &swirlProgram_, &beamProgram_, &flameProgram_, &dragonProgram_}) {
        program->destroy();
    }
    glDeleteVertexArrays(1, &array_);
    glDeleteVertexArrays(1, &empty_);
    glDeleteBuffers(1, &buffer_);
    glDeleteVertexArrays(1, &cloudArray_);
    glDeleteBuffers(1, &cloudBuffer_);
    cloudArray_ = cloudBuffer_ = 0;
    glDeleteVertexArrays(1, &dragonArray_);
    glDeleteBuffers(2, dragonBuffers_);
    dragonArray_ = dragonBuffers_[0] = dragonBuffers_[1] = 0;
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

void Effects::clouds(std::vector<Cloud>& list, Vec3 right, Vec3 up, Vec3 sun, Vec3 light, float seconds) {
    if (list.empty()) {
        return;
    }
    const auto far = [this](const Cloud& c) { return dot(c.at - eye_, c.at - eye_); };
    std::sort(list.begin(), list.end(), [&](const Cloud& a, const Cloud& b) { return far(a) > far(b); });
    // Too many: the nearest ones count.
    const std::size_t count = std::min(list.size(), kMostClouds);
    cloudProgram_.use();
    cloudProgram_.set("uViewProjection", viewProjection_);
    cloudProgram_.set("uRight", right);
    cloudProgram_.set("uUp", up);
    cloudProgram_.set("uSun", dot(sun, right), dot(sun, up));
    cloudProgram_.set("uLight", light);
    cloudProgram_.set("uEye", eye_);
    cloudProgram_.set("uTime", std::fmod(seconds, 600.0f));
    glBindVertexArray(cloudArray_);
    glBindBuffer(GL_ARRAY_BUFFER, cloudBuffer_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(count * sizeof(Cloud)), list.data() + (list.size() - count), GL_STREAM_DRAW);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glDepthMask(GL_FALSE);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(count));
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

void Effects::buildDragon() {
    struct Corner {
        Vec3 at;
        float along;
        Vec3 normal;
        float heat;
    };
    std::vector<Corner> corners;
    std::vector<uint16_t> order;
    constexpr float kPi = 3.14159265f;
    // Any smooth surface. u goes around or across, v along.
    const auto sheet = [&](int slices, int stacks, float heat, const std::function<Vec3(float, float)>& shape, const std::function<float(float)>& along) {
        const auto first = static_cast<uint16_t>(corners.size());
        for (int j = 0; j <= stacks; ++j) {
            for (int i = 0; i <= slices; ++i) {
                const float u = static_cast<float>(i) / static_cast<float>(slices);
                const float v = static_cast<float>(j) / static_cast<float>(stacks);
                constexpr float kStep = 0.01f;
                // The body itself is straight, so its way along counts for the normal, too.
                const auto real = [&](float a, float b) { return shape(a, b) + Vec3{0.0f, 0.0f, along(b)}; };
                const Vec3 normal = normalize(cross(real(u + kStep, v) - real(u - kStep, v), real(u, v + kStep) - real(u, v - kStep)), {0.0f, 1.0f, 0.0f});
                // The head is drawn large, so that it can be seen from behind the hero.
                const float large = along(0.0f) >= 1.0f ? 1.45f : 1.0f;
                corners.push_back({shape(u, v) * large, along(v), normal, heat});
            }
        }
        for (int j = 0; j < stacks; ++j) {
            for (int i = 0; i < slices; ++i) {
                const auto a = static_cast<uint16_t>(first + j * (slices + 1) + i);
                const auto c = static_cast<uint16_t>(a + slices + 1);
                for (const int k : {int{a}, a + 1, c + 1, int{a}, c + 1, int{c}}) {
                    order.push_back(static_cast<uint16_t>(k));
                }
            }
        }
    };
    const auto thick = [](float t) { return 0.0165f * std::pow(std::sin(std::min(1.0f, t * 0.62f + 0.02f) * kPi * 0.88f), 0.7f) * (t > 0.92f ? 1.0f - 1.6f * (t - 0.92f) : 1.0f); };
    // Body from the tail to the neck.
    sheet(10, 96, 0.0f, [&](float u, float v) { const float a = u * 2.0f * kPi; return Vec3{std::sin(a) * thick(v), std::cos(a) * thick(v) * 1.1f, 0.0f}; }, [](float v) { return v; });
    // A row of flames along the back, and one at the end of the tail.
    sheet(1, 96, 0.35f, [&](float u, float v) {
        const float saw = std::fabs(std::sin(v * 60.0f));
        return Vec3{0.0f, thick(v) + u * (0.006f + 0.014f * saw) * std::min(1.0f, v * 5.0f), -u * 0.012f};
    }, [](float v) { return v; });
    for (const float side : {-1.0f, 1.0f}) {
        sheet(1, 10, 0.4f, [side](float u, float v) { return Vec3{side * u * 0.030f * std::sin(v * kPi), 0.0f, -0.055f + 0.055f * v}; }, [](float) { return 0.02f; });
        // Four short legs with claws, bent back in flight.
        for (const float at : {0.42f, 0.78f}) {
            sheet(5, 8, 0.05f, [side](float u, float v) {
                const float a = u * 2.0f * kPi;
                const float r = 0.0070f * (1.0f - 0.55f * v);
                return Vec3{side * (0.008f + 0.030f * std::sin(v * 2.2f)) + std::sin(a) * r, -0.006f - 0.022f * v + std::cos(a) * r, -0.030f * v + 0.040f * v * v};
            }, [at](float) { return at; });
            for (int claw = -1; claw <= 1; ++claw) {
                const float turn = static_cast<float>(claw) * 0.6f;
                sheet(3, 4, 0.6f, [side, turn](float u, float v) {
                    const float a = u * 2.0f * kPi;
                    const float r = 0.0030f * (1.0f - v);
                    return Vec3{side * 0.0325f + std::sin(turn) * 0.016f * v + std::sin(a) * r, -0.028f - 0.008f * v * v + std::cos(a) * r, 0.010f + std::cos(turn) * 0.018f * v};
                }, [at](float) { return at; });
            }
        }
    }
    const auto head = [](float) { return 1.0f; };
    // The head: skull and long upper jaw, with a wide nose.
    sheet(12, 14, 0.0f, [](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float z = -0.012f + 0.074f * v;
        const float round = std::sqrt(std::max(0.0f, 1.0f - std::pow(std::fabs(v * 2.0f - 1.0f), 5.0f)));
        const float wide = (0.0205f - 0.0110f * v + 0.0045f * std::exp(-std::pow((v - 0.90f) * 9.0f, 2.0f))) * round;
        const float high = (0.0185f - 0.0100f * v + 0.0040f * std::exp(-std::pow((v - 0.90f) * 9.0f, 2.0f)) + 0.0030f * std::exp(-std::pow((v - 0.33f) * 7.0f, 2.0f))) * round;
        const float y = std::cos(a);
        return Vec3{std::sin(a) * wide, 0.006f + (y > 0.0f ? y * high : y * high * 0.45f), z};
    }, head);
    // The open lower jaw.
    sheet(10, 10, 0.0f, [](float u, float v) {
        const float a = u * 2.0f * kPi;
        const float round = std::sqrt(std::max(0.0f, 1.0f - std::pow(v, 6.0f)));
        const float y = std::cos(a);
        return Vec3{std::sin(a) * (0.0150f - 0.0080f * v) * round, -0.004f - 0.020f * v + (y < 0.0f ? y * 0.0060f : y * 0.0025f) * round, 0.052f * v};
    }, head);
    for (const float side : {-1.0f, 1.0f}) {
        const auto horn = [&](Vec3 from, Vec3 bend, Vec3 to, float r, float heat, int stacks) {
            sheet(5, stacks, heat, [=](float u, float v) {
                const float a = u * 2.0f * kPi;
                const Vec3 p = mix(mix(from, bend, v), mix(bend, to, v), v);
                const float size = r * (1.0f - 0.92f * v);
                return Vec3{side * (p.x + std::sin(a) * size), p.y + std::cos(a) * size, p.z};
            }, head);
        };
        horn({0.010f, 0.020f, 0.006f}, {0.018f, 0.044f, -0.016f}, {0.030f, 0.048f, -0.062f}, 0.0052f, 0.30f, 9);     // antler
        horn({0.017f, 0.037f, -0.022f}, {0.030f, 0.054f, -0.020f}, {0.036f, 0.066f, -0.030f}, 0.0030f, 0.30f, 5);
        horn({0.017f, 0.002f, 0.004f}, {0.034f, 0.004f, -0.014f}, {0.044f, -0.004f, -0.046f}, 0.0060f, 0.35f, 7);    // mane
        horn({0.014f, -0.006f, 0.000f}, {0.026f, -0.014f, -0.018f}, {0.032f, -0.022f, -0.044f}, 0.0050f, 0.35f, 7);
        horn({0.008f, 0.004f, 0.056f}, {0.040f, 0.020f, 0.066f}, {0.062f, -0.004f, 0.004f}, 0.0019f, 0.50f, 12);     // whisker
        horn({0.005f, 0.000f, 0.054f}, {0.0055f, -0.008f, 0.055f}, {0.0050f, -0.013f, 0.053f}, 0.0022f, 0.9f, 3);    // teeth
        // The eye.
        sheet(8, 6, 1.0f, [side](float u, float v) {
            const float a = u * 2.0f * kPi;
            const float d = v * kPi;
            return Vec3{side * 0.0135f + std::sin(a) * std::sin(d) * 0.0038f, 0.0165f + std::cos(d) * 0.0034f, 0.020f + std::cos(a) * std::sin(d) * 0.0052f};
        }, head);
    }
    dragonIndices_ = static_cast<GLsizei>(order.size());
    glGenVertexArrays(1, &dragonArray_);
    glGenBuffers(2, dragonBuffers_);
    glBindVertexArray(dragonArray_);
    glBindBuffer(GL_ARRAY_BUFFER, dragonBuffers_[0]);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(corners.size() * sizeof(Corner)), corners.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, dragonBuffers_[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(order.size() * sizeof(uint16_t)), order.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Corner), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Corner), reinterpret_cast<const void*>(offsetof(Corner, normal)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void Effects::dragon(const DragonLight& d, float seconds, bool alpha) {
    if (d.light <= 0.01f) {
        return;
    }
    dragonProgram_.use();
    dragonProgram_.set("uViewProjection", viewProjection_);
    dragonProgram_.set("uModel", d.place);
    dragonProgram_.set("uForm", d.back, d.front, d.radius, d.turns);
    dragonProgram_.set("uEye", eye_);
    dragonProgram_.set("uTime", seconds);
    dragonProgram_.set("uColor", d.color * (alpha ? 1.45f : 1.0f));
    dragonProgram_.set("uLight", std::min(d.light, 1.0f));
    glBindVertexArray(dragonArray_);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, alpha ? GL_ONE : GL_ZERO, alpha ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE);
    // The body hides its own back, then the glow lies around it without hiding anything.
    dragonProgram_.set("uGlow", 0.0f);
    dragonProgram_.set("uGrow", d.size, 0.0f);
    glDrawElements(GL_TRIANGLES, dragonIndices_, GL_UNSIGNED_SHORT, nullptr);
    glDepthMask(GL_FALSE);
    dragonProgram_.set("uGlow", 1.0f);
    for (const float wide : {0.010f, 0.022f}) {
        dragonProgram_.set("uGrow", d.size, wide * d.size);
        glDrawElements(GL_TRIANGLES, dragonIndices_, GL_UNSIGNED_SHORT, nullptr);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

void Effects::flames(const FlameLight& f, float seconds, bool alpha) {
    if (f.light <= 0.01f || f.picture == 0) {
        return;
    }
    flameProgram_.use();
    flameProgram_.set("uViewProjection", viewProjection_);
    flameProgram_.set("uModel", f.place);
    flameProgram_.set("uForm", f.wide, f.high, f.apart, 0.0f);
    flameProgram_.set("uMiddle", f.middle);
    flameProgram_.set("uColor", f.color);
    flameProgram_.set("uInner", f.inner);
    flameProgram_.set("uCore", f.core);
    flameProgram_.set("uBurn", std::fmod(seconds, 600.0f), f.light, f.power, alpha ? 1.0f : 0.0f);
    flameProgram_.set("uBare", f.bare[0], f.bare[1], f.bare[2], f.bare[3]);
    flameProgram_.set("uPicture", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, f.picture);
    glBindVertexArray(empty_);
    add(true);
    if (alpha) {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 2);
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

void Effects::beam(Vec3 foot, float height, float radius, Vec3 color, float seconds, float light) {
    const Vec3 to = eye_ - foot;
    beamProgram_.use();
    beamProgram_.set("uViewProjection", viewProjection_);
    beamProgram_.set("uFoot", foot);
    beamProgram_.set("uSide", normalize({to.z, 0.0f, -to.x}, {1.0f, 0.0f, 0.0f}));
    beamProgram_.set("uSize", radius, height);
    beamProgram_.set("uColor", color);
    beamProgram_.set("uTime", seconds);
    beamProgram_.set("uLight", light);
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
