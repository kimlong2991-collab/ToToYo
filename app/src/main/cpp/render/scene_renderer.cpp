#include "render/scene_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "character/gltf.h"
#include "core/log.h"
#include "render/pictures.h"

namespace totoyo {
namespace {

// Texture places. The user interface uses 0 and 1.
constexpr int kSkyUnit = 0;
constexpr int kNoiseUnit = SceneRenderer::kNoisePlace;
constexpr int kLeafUnit = 3;
constexpr int kShadowUnit = 4;
constexpr int kHeightUnit = 5;
constexpr int kCoverUnit = 6;
constexpr int kFinishUnit = 12;  // a picture that covers a weapon or clothes

constexpr float kGrassPatch = 4.0f;  // meters per side

void bind(int unit, GLuint texture) {
    glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
    glBindTexture(GL_TEXTURE_2D, texture);
}

// Shared by everything that the sun lights.
constexpr char kLightCode[] = R"(
uniform vec3 uSun;
uniform vec3 uLight;
uniform vec3 uShadow;
uniform vec3 uLow;
uniform vec2 uFog;
uniform mat4 uShadowMatrix;
uniform highp sampler2DShadow uShadowMap;
uniform float uShadowTexel;
// Light is added up as real light, then a film curve brings it back to what a screen can show.
vec3 toLight(vec3 color) { return color * color; }
vec3 film(vec3 x) {
    x *= 0.92;
    return sqrt(clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0));
}
// 1 in the sun, 0 behind something.
float sunlight(vec3 world, vec3 normal) {
    if (uShadowTexel <= 0.0) return 1.0;
    vec3 p = (uShadowMatrix * vec4(world + normal * 0.05, 1.0)).xyz;
    vec2 edge = abs(p.xy - 0.5) * 2.0;
    float inside = 1.0 - smoothstep(0.86, 0.98, max(edge.x, edge.y));
    if (inside <= 0.0 || p.z >= 1.0) return 1.0;
    float z = p.z - 0.0008;
    float t = uShadowTexel * 0.75;
    float lit = texture(uShadowMap, vec3(p.xy + vec2(-t, -t), z)) +
                texture(uShadowMap, vec3(p.xy + vec2(t, -t), z)) +
                texture(uShadowMap, vec3(p.xy + vec2(-t, t), z)) +
                texture(uShadowMap, vec3(p.xy + vec2(t, t), z));
    return mix(1.0, lit * 0.25, inside);
}
vec3 fogged(vec3 color, float far) {
    // Air gets thick slowly at first, like haze on a warm day.
    float t = clamp((far - uFog.x * 0.35) / uFog.y, 0.0, 1.0);
    return mix(color, uLow, (1.0 - exp(-t * 2.6)) * 0.94);
}
)";

// Color of the finish, see game/finishes.h. Shared by weapons, vehicles and clothes.
constexpr char kFinishCode[] = R"(
uniform int uFinish;
uniform vec3 uFinishDark;
uniform vec3 uFinishMain;
uniform vec3 uFinishLight;
uniform vec2 uFinishForm;
uniform sampler2D uFinishPicture;

float soft(vec2 p) { return texture(uNoise, p).r; }

// Color of the finish at a place on the model. glow says how much shines by itself.
vec3 finishAt(vec2 p, out float glow) {
    glow = 0.0;
    vec2 q = p * uFinishForm.x;
    float n = soft(q * 0.11);
    if (uFinish == 1) return uFinishMain;
    if (uFinish == 2) {
        float a = soft(q * 0.075 + 0.13);
        float b = soft(q * 0.095 + vec2(0.57, 0.31));
        vec3 c = mix(uFinishMain, uFinishDark, smoothstep(0.53, 0.55, a));
        return mix(c, uFinishLight, smoothstep(0.58, 0.60, b));
    }
    if (uFinish == 3) {
        float wave = q.x + q.y * 0.35 + (n - 0.5) * 3.2;
        float stripe = abs(fract(wave) - 0.5) * 2.0 + (soft(q * 0.31) - 0.5) * 0.7;
        vec3 c = mix(uFinishMain, uFinishLight, smoothstep(0.4, 0.9, n));
        return mix(uFinishDark, c, smoothstep(0.36, 0.44, stripe));
    }
    if (uFinish == 4) {
        // Rows of overlapping round scales with a bright rim.
        q.y *= 1.6;
        float line = floor(q.y);
        vec2 cell = vec2(fract(q.x + mod(line, 2.0) * 0.5) - 0.5, fract(q.y));
        float d = length(vec2(cell.x * 1.25, cell.y - 0.18));
        vec3 c = mix(uFinishMain * 1.25, uFinishDark, smoothstep(0.05, 0.72, d));
        c = mix(c, uFinishLight, smoothstep(0.54, 0.60, d) * (1.0 - smoothstep(0.62, 0.70, d)) * 0.85);
        return mix(c, uFinishMain, (n - 0.5) * 0.7);
    }
    if (uFinish == 5) {
        vec2 cell = floor(q);
        vec2 f = fract(q);
        float weave = mod(cell.x + cell.y, 2.0) < 1.0 ? f.x : f.y;
        vec3 c = mix(uFinishDark, uFinishMain, 0.25 + 0.75 * weave);
        float band = smoothstep(0.47, 0.48, fract(q.x * 0.045 + q.y * 0.020)) * (1.0 - smoothstep(0.53, 0.54, fract(q.x * 0.045 + q.y * 0.020)));
        return mix(c, uFinishLight, band);
    }
    if (uFinish == 6) {
        float cut = smoothstep(0.0, 0.16, abs(soft(q * 0.13) - 0.5));
        return mix(uFinishDark, mix(uFinishMain, uFinishLight, texture(uNoise, q * vec2(0.4, 0.05)).b * 0.5), 0.35 + 0.65 * cut);
    }
    if (uFinish == 7) {
        float vein = abs(soft(q * 0.10) - soft(q * 0.17 + 0.4) * 0.6 - 0.2);
        float thin = abs(soft(q * 0.23 + 0.7) - 0.5);
        vec3 c = mix(uFinishDark, uFinishMain, 0.25 + 1.0 * n);
        c = mix(uFinishLight, c, smoothstep(0.008, 0.030, vein));
        return mix(mix(c, uFinishLight, 0.8), c, smoothstep(0.004, 0.016, thin));
    }
    if (uFinish == 8) {
        float cloud = soft(q * 0.09 + vec2(uTime * 0.004, 0.0));
        float dust = soft(q * 0.21 + 0.4);
        vec3 c = mix(uFinishDark, uFinishMain, smoothstep(0.35, 0.75, cloud));
        c = mix(c, uFinishLight, smoothstep(0.58, 0.92, cloud * 0.6 + dust * 0.5) * 0.75);
        vec2 cell = floor(q * 3.4);
        vec2 f = fract(q * 3.4) - 0.5;
        float chance = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
        float star = (1.0 - smoothstep(0.03, 0.17, length(f))) * step(0.80, chance) * (0.55 + 0.45 * sin(uTime * 2.5 + chance * 90.0));
        glow = clamp(star + smoothstep(0.62, 0.90, cloud) * 0.22, 0.0, 1.0);
        return mix(c, vec3(1.0), star);
    }
    if (uFinish == 9) {
        float crack = 1.0 - smoothstep(0.0, 0.055, abs(soft(q * 0.12) * 0.7 + soft(q * 0.27) * 0.3 - 0.5));
        float pulse = 0.72 + 0.28 * sin(uTime * 1.6 + q.x * 0.8);
        glow = crack * pulse;
        vec3 c = mix(uFinishDark, uFinishMain, texture(uNoise, q * 0.5).g);
        return mix(c, mix(uFinishLight, vec3(1.0, 0.86, 0.42), crack * crack * 0.7), crack);
    }
    if (uFinish == 10) {
        vec2 cell = floor(q);
        vec2 f = abs(fract(q) - 0.5);
        float chance = fract(sin(dot(cell, vec2(41.3, 289.1))) * 43758.5453);
        float line = chance < 0.5 ? f.x : f.y;
        float on = (1.0 - smoothstep(0.035, 0.075, line)) * step(0.22, fract(chance * 7.0));
        on = max(on, (1.0 - smoothstep(0.12, 0.17, length(f))) * step(0.7, fract(chance * 13.0)));
        glow = on * (0.65 + 0.35 * sin(uTime * 3.0 - q.x * 0.7));
        return mix(mix(uFinishDark, uFinishMain, n), uFinishLight, on);
    }
    if (uFinish == 14) {
        // Painted by code from the admin page. Its alpha tells what shines.
        vec4 c = texture(uFinishPicture, q + 0.5);
        glow = c.a;
        return c.rgb;
    }
    if (uFinish == 13) return texture(uFinishPicture, vec2(q.x + 0.5, 0.5 - q.y)).rgb;
    if (uFinish == 11) {
        vec2 cell = floor(q);
        vec2 f = fract(q) - 0.5;
        float chance = fract(sin(dot(cell, vec2(17.1, 61.7))) * 43758.5453);
        f += (vec2(chance, fract(chance * 9.0)) - 0.5) * 0.35;
        float a = atan(f.y, f.x) + chance * 6.28;
        float flower = 0.20 + 0.11 * abs(cos(a * 2.5));
        float on = (1.0 - smoothstep(flower - 0.03, flower, length(f))) * step(0.42, chance);
        vec3 c = mix(uFinishMain, uFinishLight, smoothstep(0.55, 0.95, n) * 0.7);
        c = mix(c, uFinishLight * mix(0.75, 1.15, length(f) * 4.0), on);
        return mix(c, vec3(0.98, 0.86, 0.45), (1.0 - smoothstep(0.03, 0.06, length(f))) * on);
    }
    float split = 1.0 - smoothstep(0.0, 0.030, abs(soft(q * 0.12) - 0.5));
    float fine = 1.0 - smoothstep(0.0, 0.020, abs(soft(q * 0.31 + 0.2) - 0.5));
    vec3 c = mix(uFinishDark, uFinishMain, 0.3 + 0.9 * n);
    glow = split * 0.35;
    return mix(c, uFinishLight, clamp(split + fine * 0.5, 0.0, 1.0));
}

)";

// Covers the screen with one large triangle, with no vertex data.
constexpr char kSkyVertex[] = R"(#version 300 es
uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec2 uTan;
uniform vec2 uShift;
out vec3 vDirection;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    vec2 q = (p - uShift) * uTan;
    vDirection = uForward + uRight * q.x + uUp * q.y;
    gl_Position = vec4(p, 0.99999, 1.0);
}
)";

constexpr char kSkyFragment[] = R"(#version 300 es
precision highp float;
in vec3 vDirection;
uniform vec3 uTop;
uniform vec3 uLow;
uniform vec3 uCloud;
uniform vec3 uSun;
uniform float uTime;
uniform int uPainted;
uniform sampler2D uPicture;
uniform sampler2D uNoise;
out vec4 fragColor;
// Heaped clouds: large shapes with smaller and smaller puffs on top.
float heap(vec2 p) {
    float d = textureLod(uNoise, p, 0.0).r * 0.50 + textureLod(uNoise, p * 2.0 + 0.3, 0.0).r * 0.27 +
              textureLod(uNoise, p * 4.0 + 0.7, 0.0).r * 0.15 +
              textureLod(uNoise, p * 8.0, 0.0).r * 0.08;
    return d;
}
void main() {
    vec3 d = normalize(vDirection);
    float up = max(d.y, 0.0);
    vec3 color;
    float sun = max(dot(d, uSun), 0.0);
    if (uPainted == 1) {
        // The picture has one size only, so level 0 is read directly. That avoids a seam.
        // It covers 90 degrees around and 22.5 degrees up, so clouds have the right size.
        float angle = asin(clamp(d.y, -1.0, 1.0));
        float u = (atan(d.x, -d.z) / 6.2831853 + 0.5) * 4.0 + uTime * 0.0012;
        float v = 1.0 - clamp(angle / 0.3926991, 0.001, 0.998);
        color = textureLod(uPicture, vec2(u, v), 0.0).rgb;
        color = mix(color, uTop, smoothstep(0.30, 0.39, angle));
        color += uLow * pow(sun, 60.0) * 0.12;
    } else {
        color = mix(uLow, uTop, pow(up, 0.50));
        color = mix(color, uLow * 1.04, exp(-up * 14.0) * 0.6);
        // Low clouds stand upright like towers, so the height is stretched near the horizon.
        // Exactly two pictures around, so the end meets the beginning.
        vec2 p = vec2(atan(d.x, -d.z) * 0.3183099, d.y * 0.62) + vec2(uTime * 0.0007, 0.0);
        vec2 sunStep = vec2(-0.010, 0.022);
        float here = heap(p);
        float edge = mix(0.50, 0.66, smoothstep(0.05, 0.75, up));
        float cover = smoothstep(edge, edge + 0.045, here) * smoothstep(0.0, 0.05, d.y);
        float thick = smoothstep(edge, edge + 0.24, here);
        float lit = clamp((here - heap(p + sunStep)) * 6.0 + 0.58, 0.0, 1.0);
        vec3 shade = mix(uCloud * vec3(0.62, 0.74, 0.95), uCloud * 1.03, lit);
        shade = mix(shade, uCloud * 1.05, (1.0 - thick) * 0.45);
        color = mix(color, shade, cover * 0.97);
        color += vec3(1.0, 0.93, 0.75) *
                 (smoothstep(0.9980, 0.9988, sun) + pow(sun, 220.0) * 0.55 + pow(sun, 18.0) * 0.16) *
                 (1.0 - cover * 0.75);
    }
    fragColor = vec4(color, 1.0);
}
)";

// The camera that the picture of the home screen was made with.
constexpr char kPlateFragment[] = R"(
in vec3 vDirection;
uniform vec3 uEye;
uniform sampler2D uPicture;
uniform sampler2D uNoise;
uniform int uPart;
uniform float uStage;
uniform float uTime;
out vec4 fragColor;
const vec3 kEye = vec3(0.0, 1.10, 4.6);
const vec3 kForward = vec3(0.0, -0.0173887, -0.9998488);
const vec3 kUp = vec3(0.0, 0.9998488, -0.0173887);
const float kEdge = -8.3;     // the floor ends here
void main() {
    vec3 d = normalize(vDirection);
    // The floor is flat, everything behind it counts as a wall at its end.
    vec3 at = uEye + d * ((kEdge - uEye.z) / min(d.z, -0.001));
    bool ground = at.y < 0.0;
    if (ground) at = uEye + d * (-uEye.y / d.y);
    if (uPart == 2 && !ground) discard;
    vec3 q = at - kEye;
    vec2 size = vec2(textureSize(uPicture, 0));
    float deep = max(dot(q, kForward), 0.2);
    vec2 uv = vec2(q.x, -dot(q, kUp) * size.x / size.y) / (deep * 0.945) * 0.5 + 0.5;
    uv = clamp(uv, vec2(0.0005), vec2(0.9995));
    vec4 here = textureLod(uPicture, uv, 0.0);
    if (uPart == 1 && here.a < 0.06) discard;
    vec3 color = here.rgb;
    float water = smoothstep(0.70, 0.95, here.a);
    if (water > 0.0) {
        // Small waves move what the lake reflects.
        float far = 1.0 / max(0.012, uv.y - 0.485);
        vec2 p = vec2(uv.x * far * 0.05, far * 0.022);
        float a = textureLod(uNoise, p * 1.7 + vec2(uTime * 0.010, uTime * 0.016), 0.0).r + textureLod(uNoise, p * 4.1 - vec2(uTime * 0.013, uTime * 0.007), 0.0).r - 1.0;
        vec4 moved = textureLod(uPicture, uv + vec2(a * 0.0025, a * 0.0060), 0.0);
        color = mix(color, moved.rgb * (1.0 + a * 0.35), water * smoothstep(0.6, 0.9, moved.a));
        color += vec3(1.0, 0.95, 0.8) * pow(max(0.0, a * 1.5), 6.0) * 0.5 * water * dot(color, vec3(0.4));
    }
    float cover = uPart == 1 ? smoothstep(0.06, 0.44, here.a) : 1.0;
    if (uPart == 2) {
        // Close to the hero the reflection is clear, far away only stone is seen.
        float round = length(at.xz);
        float lit = sunlight(at, vec3(0.0, 1.0, 0.0));
        color *= mix(vec3(0.50, 0.53, 0.62), vec3(1.0), mix(1.0, lit, 1.0 - smoothstep(4.0, 6.0, round)));
        cover = 0.80;
    }
    vec3 night = color * vec3(0.24, 0.20, 0.52) + vec3(0.020, 0.012, 0.070) + vec3(0.10, 0.05, 0.22) * exp(-dot(uv - vec2(0.5, 0.52), uv - vec2(0.5, 0.52)) * 9.0);
    color = mix(color, night, uStage);
    fragColor = vec4(color, cover);
}
)";

constexpr char kWaterVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
uniform mat4 uViewProjection;
uniform vec3 uEye;
uniform float uHeight;
out vec3 vWorld;
void main() {
    vWorld = vec3(aPosition.x + uEye.x, uHeight, aPosition.z + uEye.z);
    gl_Position = uViewProjection * vec4(vWorld, 1.0);
}
)";

constexpr char kWaterFragment[] = R"(
in vec3 vWorld;
uniform vec3 uEye;
uniform vec3 uDeep;
uniform vec3 uShine;
uniform vec3 uTop;
uniform float uTime;
uniform sampler2D uNoise;
uniform sampler2D uHeightPicture;
uniform vec3 uMap;
out vec4 fragColor;
void main() {
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
    vec3 v = toEye / far;
    // Two sheets of small waves that slide over each other.
    vec2 p = vWorld.xz;
    vec4 a = texture(uNoise, p * 0.043 + vec2(uTime * 0.010, uTime * 0.006));
    vec4 b = texture(uNoise, p * 0.017 - vec2(uTime * 0.005, uTime * 0.007));
    vec4 c = texture(uNoise, p * 0.151 + vec2(-uTime * 0.021, uTime * 0.017));
    vec2 slope = vec2(a.r + b.g - 1.0, a.g + b.r - 1.0) * 0.55 + (c.rg - 0.5) * 0.45;
    float calm = 1.0 / (1.0 + far * 0.012);
    vec3 n = normalize(vec3(slope.x * calm * 0.55, 1.0, slope.y * calm * 0.55));

    float depth = 9.0;
    if (uMap.x > 0.0) {
        vec2 place = ((p + uMap.x) / (2.0 * uMap.x) * uMap.y + 0.5) / (uMap.y + 1.0);
        if (abs(p.x) < uMap.x && abs(p.y) < uMap.x) depth = -texture(uHeightPicture, place).r;
    }
    vec3 shallow = mix(uDeep, uShine, 0.34);
    vec3 body = mix(shallow, uDeep, smoothstep(0.2, 6.5, depth));
    body *= (0.80 + 0.28 * a.r) * mix(0.55, 1.0, clamp(uLight.r, 0.0, 1.0));

    // Flat views mirror the sky, steep views look into the water.
    float mirror = 0.04 + 0.90 * pow(1.0 - max(dot(n, v), 0.0), 4.0);
    vec3 r = reflect(-v, n);
    vec3 reflected = mix(uLow, uTop, pow(clamp(r.y, 0.0, 1.0), 0.55));
    vec3 color = mix(body, reflected, clamp(mirror, 0.0, 0.85));

    float shine = pow(max(dot(normalize(uSun + v), n), 0.0), 260.0);
    color += uLight * shine * 1.1;
    float crest = smoothstep(0.62, 0.78, a.r * 0.55 + c.g * 0.45) * calm;
    color += uShine * crest * 0.06;

    // Foam rolls in towards the beach.
    float roll = depth + (b.r - 0.5) * 0.9 + sin(uTime * 0.7 + b.g * 9.0) * 0.16;
    float foam = (1.0 - smoothstep(0.05, 0.42, roll)) + (1.0 - smoothstep(0.0, 0.10, abs(roll - 0.85))) * 0.45;
    foam *= smoothstep(0.30, 0.62, c.r + 0.22);
    color = mix(color, uLight * vec3(0.96, 0.99, 1.0), clamp(foam, 0.0, 0.92));

    color = fogged(color, far * 0.45);
    fragColor = vec4(color, 1.0);
}
)";

constexpr char kSurfaceVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in vec4 aOutline;
layout(location = 3) in vec4 aColor;
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform float uTime;
invariant gl_Position;  // leaves are drawn twice and must meet exactly
out vec3 vWorld;
out vec3 vLocal;
out vec3 vNormal;
out vec3 vLocalNormal;
out vec4 vColor;
out vec2 vLeaf;
flat out int vMaterial;
void main() {
    vMaterial = int(aNormal.w + 0.5);
    vec3 normal = aNormal.xyz / 127.0;
    vec4 world = uModel * vec4(aPosition, 1.0);
    if (vMaterial == 4) {
        // Leaves tremble in the wind.
        world.x += sin(uTime * 1.9 + world.x * 0.7 + world.z) * 0.035;
        world.y += sin(uTime * 2.7 + world.z * 1.3 + aOutline.x) * 0.020;
    }
    vWorld = world.xyz;
    vLocal = aPosition;
    vLocalNormal = normal;
    vNormal = mat3(uModel) * normal;
    vColor = aColor;
    vLeaf = aOutline.xy * 0.5 + 0.5;
    gl_Position = uViewProjection * world;
}
)";

constexpr char kSurfaceFragment[] = R"(
in vec3 vWorld;
in vec3 vLocal;
in vec3 vNormal;
in vec3 vLocalNormal;
in vec4 vColor;
in vec2 vLeaf;
flat in int vMaterial;
uniform vec3 uEye;
uniform vec3 uTop;
uniform float uOpacity;
uniform float uTopmost;
uniform float uTime;
uniform float uRelief;
uniform sampler2D uNoise;
uniform sampler2D uLeaves;
uniform int uFinishOn;
out vec4 fragColor;

)";

// Leaves lie in many layers over each other. First only their depth is drawn, with as little work as possible.
// Then every pixel gets its color once, from the leaf that is really seen.
constexpr char kLeafDepthFragment[] = R"(#version 300 es
precision highp float;
in vec3 vWorld;
in vec2 vLeaf;
uniform vec3 uEye;
uniform sampler2D uLeaves;
void main() {
    float far = distance(uEye, vWorld);
    // Boughs right in front of the camera become thin, so that the hero is seen in a thick forest.
    if (far < 3.4 && fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) > smoothstep(2.0, 3.4, far)) discard;
    // Small pictures lose their fine leaves, so far trees keep more of them.
    if (texture(uLeaves, vLeaf).g < mix(0.42, 0.25, smoothstep(10.0, 80.0, far))) discard;
}
)";

// The same light as for material 4 in the large shader, without everything that leaves do not need.
constexpr char kLeafFragment[] = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec4 vColor;
in vec2 vLeaf;
uniform vec3 uEye;
uniform vec3 uTop;
uniform sampler2D uLeaves;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
    vec4 leaf = texture(uLeaves, vLeaf);
    vec3 base = vColor.rgb * (0.42 + 0.86 * leaf.r);
    base = mix(base, vec3(1.0, 0.86, 0.46), leaf.b);
    base = mix(base, vec3(0.27, 0.20, 0.15) * (0.6 + leaf.r), leaf.a);
    float lightStep = smoothstep(-0.41, 0.80, dot(n, uSun));
    // What turns away from the sun is dark anyway.
    if (lightStep > 0.02) lightStep *= sunlight(vWorld, n);
    vec3 shade = uShadow * (0.80 + 0.26 * n.y) + vec3(0.05, 0.06, 0.02) * max(-n.y, 0.0);
    vec3 drawn = base * mix(shade, uLight * 1.05, lightStep);
    float edge = 1.0 - max(dot(n, toEye / far), 0.0);
    drawn += uTop * (edge * edge * edge) * 0.16 * (0.4 + 0.6 * max(n.y + 0.3, 0.0));
    drawn = mix(drawn, base * uLight, vColor.a);
    fragColor = vec4(fogged(drawn, far), 1.0);
}
)";

// Goes between the two parts of the fragment shader.
constexpr char kSurfaceMain[] = R"(
void main() {
#ifndef SOLID
    // A reflection ends at the mirror.
    if (vWorld.y > uTopmost) discard;
#endif
    vec3 n = normalize(vNormal);
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
#ifndef SOLID
    // Boughs right in front of the camera become thin, so that the hero is seen in a thick forest.
    if (vMaterial == 4 && far < 3.4 && fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) > smoothstep(2.0, 3.4, far)) discard;
#endif
    vec3 v = toEye / far;
    vec3 base = vColor.rgb;
    float ownGlow = vColor.a;
    float sweep = 0.0;

    // Flat place on the surface for the detail pictures.
    vec3 side = abs(vLocalNormal);
    vec2 p = side.y > max(side.x, side.z) ? vLocal.xz : (side.x > side.z ? vLocal.zy : vLocal.xy);
    float detail = 1.0 - smoothstep(18.0, 90.0, far);
    float metal = 0.0;
    float rough = 0.85;
    float back = 0.0;      // light that comes through, for leaves
    float relief = 0.0;    // height of the surface in meters
    float rich = 0.80;     // how strong colors are. Real things are less colorful than paint
    bool painted = vMaterial == 1 || vMaterial == 2 || vMaterial == 4;  // earth, rock and leaves look drawn
    float softness = 0.30;
    if (vMaterial == 1) {
        vec4 wide = texture(uNoise, p * 0.021);
        vec4 near = texture(uNoise, p * 0.17);
        base *= 0.80 + 0.40 * wide.r;
#ifndef LOW
        base *= mix(1.0, 0.68 + 0.36 * near.r + 0.28 * texture(uNoise, p * 0.71).g, detail);
#endif
        base += vec3(0.05, 0.05, -0.01) * (near.g - 0.5) * detail;
        softness = 0.55;
    } else if (vMaterial == 2) {
        vec4 near = texture(uNoise, p * 0.23);
        base *= 0.80 + 0.34 * near.r;
        base *= 0.80 + 0.20 * near.a;
    } else if (vMaterial == 3) {
        vec4 grain = texture(uNoise, vec2(p.x * 0.22, p.y * 0.95));
        vec4 fine = texture(uNoise, vec2(p.x * 1.1, p.y * 5.5));
        float gap = smoothstep(0.0, 0.05, abs(fract(p.y * 3.1) - 0.5));
        base *= 0.58 + 0.50 * grain.b + 0.24 * fine.b;
        base *= 0.42 + 0.58 * gap;
        relief = gap * 0.012 + grain.b * 0.006 + fine.b * 0.003;
        rough = 0.66;
    } else if (vMaterial == 4) {
        vec4 leaf = texture(uLeaves, vLeaf);
#ifndef SOLID
        // Small pictures lose their fine leaves, so far trees keep more of them.
        if (leaf.g < mix(0.42, 0.25, smoothstep(10.0, 80.0, far))) discard;
#endif
        base *= 0.42 + 0.86 * leaf.r;
        base = mix(base, vec3(1.0, 0.86, 0.46), leaf.b);
        base = mix(base, vec3(0.27, 0.20, 0.15) * (0.6 + leaf.r), leaf.a);
        softness = 0.80;
        back = 0.35;
    } else if (vMaterial == 5) {
        vec4 folds = texture(uNoise, p * vec2(1.9, 1.1));
        float weave = texture(uNoise, p * 13.0).g;
        base *= 0.82 + 0.20 * folds.r + 0.14 * weave;
        relief = folds.r * 0.010 + weave * 0.0006;
        rough = 0.72;
        rich = 0.92;
    } else if (vMaterial == 6) {
        vec4 scratch = texture(uNoise, p * vec2(2.0, 0.4));
        base *= 0.84 + 0.24 * scratch.b;
        metal = 0.75;
        rough = 0.30 + 0.22 * texture(uNoise, p * 1.7).r;
        relief = texture(uNoise, p * 6.0).g * 0.0003;
        rich = 0.95;
    } else if (vMaterial == 7) {
        rough = 0.48;
        rich = 1.0;
        relief = texture(uNoise, p * 24.0).g * 0.00012;
    } else if (vMaterial == 8) {
        vec4 wide = texture(uNoise, p * 0.11);
        vec4 near = texture(uNoise, p * 0.53);
        vec4 run = texture(uNoise, vec2(p.y * 0.05, p.x * 0.7));
        base *= 0.90 + 0.10 * wide.r + 0.10 * near.g;
        // Fresh paint with a few weather marks: soft stains, and thin lines where rain runs down.
        base *= mix(vec3(1.0), vec3(0.76, 0.73, 0.68), smoothstep(0.58, 0.92, wide.r) * 0.40);
        base *= 1.0 - 0.09 * smoothstep(0.55, 0.92, run.b);
        base *= 0.94 + 0.06 * near.a;
        relief = near.g * 0.010 + near.a * 0.006;
        rough = 0.90;
    } else if (vMaterial == 9) {
        base *= 0.60 + 0.60 * texture(uNoise, p * vec2(9.0, 1.0)).b;
        rough = 0.42;
        rich = 0.95;
    } else if (vMaterial == 10) {
        vec4 wide = texture(uNoise, p * 0.17);
        base *= 0.78 + 0.22 * wide.r + 0.10 * texture(uNoise, p * 1.3).g;
        rough = 0.16 + 0.30 * wide.r;
    } else if (vMaterial == 11) {
        // Bark: long ridges that wander, with dark cracks between them.
        float bend = texture(uNoise, p * 0.35).r;
        vec4 ridge = texture(uNoise, vec2(p.x * 1.9 + bend * 0.45, p.y * 0.34));
        vec4 fine = texture(uNoise, vec2(p.x * 6.0, p.y * 1.5));
        float crack = smoothstep(0.26, 0.60, ridge.g * 0.7 + ridge.r * 0.45);
        base *= 0.46 + 0.62 * crack + 0.24 * fine.g;
        base = mix(base, vec3(0.34, 0.42, 0.22), 0.30 * smoothstep(0.55, 0.80, texture(uNoise, p * 0.21).r));
        relief = crack * 0.030 + fine.g * 0.006;
        rough = 0.92;
    }

    if (uFinish > 0 && (uFinishOn == 0 || vMaterial == uFinishOn) && vMaterial != 7 && ownGlow < 0.5) {
        float glow;
        vec3 cover = finishAt(p + vLocal.zx * 0.05, glow);
        // The own light and dark of the model stays visible below the paint.
        float shade = dot(base, vec3(0.3, 0.59, 0.11));
        cover *= 0.62 + 0.62 * smoothstep(0.0, 0.55, shade);
        float amount = uFinishOn == 0 ? smoothstep(0.015, 0.09, shade) : 0.92;
        base = mix(base, cover, amount);
        ownGlow = max(ownGlow, glow * amount);
        // A stripe of light runs over the surface now and then, and energy flows along the edges.
        float run = fract(dot(vLocal, vec3(0.9, 0.7, 1.3)) * 0.55 - uTime * 0.34);
        sweep = amount * (smoothstep(0.90, 0.955, run) * (1.0 - smoothstep(0.955, 1.0, run)) * 0.75 +
                          pow(1.0 - abs(dot(n, v)), 2.5) * (0.35 + 0.30 * sin(uTime * 2.6 + vLocal.z * 9.0)));
        metal = mix(metal, uFinishForm.y, amount);
        rough = mix(rough, 0.62 - 0.40 * uFinishForm.y, amount);
        rich = 1.0;
    }

    // Small relief: the light sees bumps that the model does not have.
#ifndef LOW
    if (uRelief > 0.0 && relief > 0.0 && far < 60.0) {
        vec3 dx = dFdx(vWorld);
        vec3 dy = dFdy(vWorld);
        vec3 a = cross(dy, n);
        vec3 b = cross(n, dx);
        float size = dot(dx, a);
        vec3 push = sign(size) * (dFdx(relief) * a + dFdy(relief) * b);
        n = normalize(abs(size) * n - push * uRelief * detail * (1.0 - smoothstep(25.0, 60.0, far)));
    }
#endif

    if (painted) {
        // Drawn light: clear colors, one soft step from sun to blue shade.
        float lightStep = smoothstep(-0.06 - back, softness, dot(n, uSun)) * sunlight(vWorld, n);
        vec3 shade = uShadow * (0.80 + 0.26 * n.y) + vec3(0.05, 0.06, 0.02) * max(-n.y, 0.0);
        vec3 drawn = base * mix(shade, uLight * 1.05, lightStep);
        float edge = pow(1.0 - max(dot(n, v), 0.0), 3.5);
        drawn += uTop * edge * 0.16 * (0.4 + 0.6 * max(n.y + 0.3, 0.0));
        // Thin petals let the sun through, so they stay bright from below.
        drawn = mix(drawn, base * uLight, ownGlow);
        fragColor = vec4(fogged(drawn, far), uOpacity);
        return;
    }
    base = mix(vec3(dot(base, vec3(0.30, 0.59, 0.11))), base, rich);
    vec3 albedo = toLight(base);
    float facing = dot(n, uSun);
    float open = sunlight(vWorld, n);
    if (vMaterial == 9) open = 0.35 + 0.65 * open;
    vec3 sunColor = toLight(uLight) * 1.9;
    vec3 skyColor = toLight(mix(uTop, uLow, 0.5));
    // The sky lights from above, sunny ground lights a little from below.
    vec3 around = toLight(uShadow) * (1.05 + 0.65 * n.y) + skyColor * 0.10 * max(n.y, 0.0) +
                  sunColor * vec3(0.060, 0.052, 0.034) * (1.0 - n.y) * 0.8;

    vec3 sun = vec3(max(facing, 0.0));
    if (vMaterial == 7) {
        // Light travels through skin and comes out red at the edge of the shade.
        sun = clamp((vec3(facing) + vec3(0.42, 0.17, 0.10)) / vec3(1.42, 1.17, 1.10), 0.0, 1.0);
        sun *= sun * 0.35 + 0.72;
    } else if (vMaterial == 5) {
        sun = vec3(max((facing + 0.12) / 1.12, 0.0));
    }
    sun *= open;

    vec3 color = albedo * (1.0 - metal * 0.72) * (sunColor * sun + around);
    float nv = max(dot(n, v), 0.0);
#ifdef LOW
    if (metal > 0.2 || rough < 0.5) color += sunColor * open * mix(vec3(0.04), albedo, metal) * pow(max(dot(n, normalize(uSun + v)), 0.0), 40.0);
#else
    // Shine: sharp on polished things, wide on dull ones.
    vec3 h = normalize(uSun + v);
    float nh = max(dot(n, h), 0.0);
    float power = exp2(9.5 * (1.0 - rough) + 1.0);
    vec3 mirror = mix(vec3(0.04), albedo, metal);
    vec3 fresnel = mirror + (max(vec3(1.0 - rough), mirror) - mirror) * pow(1.0 - nv, 5.0);
    if (vMaterial == 9) {
        // Hair shines in bands across the strands.
        vec3 along = normalize(vec3(0.0, 1.0, 0.0) - n * n.y + vec3(0.001));
        float shift = (texture(uNoise, p * vec2(9.0, 1.0)).b - 0.5) * 0.35;
        float th = dot(normalize(along + n * shift), h);
        float band = pow(max(1.0 - th * th, 0.0), 40.0);
        color += (sunColor * open * max(facing + 0.3, 0.0) + around) * (albedo * 1.6 + 0.045) * band * 0.75;
    } else {
        float gloss = pow(nh, power) * (power + 8.0) * 0.040;
        color += sunColor * open * step(0.0, facing) * mirror * gloss * max(facing, 0.0);
        if (rough < 0.70) {
            // The world around in the surface: sky above, ground below.
            vec3 r = reflect(-v, n);
            float up = smoothstep(-0.25 - rough, 0.25 + rough, r.y);
            vec3 seen = mix(toLight(uShadow) * 0.55, toLight(mix(uLow, uTop, clamp(r.y, 0.0, 1.0))) * 1.25, up);
            color += seen * fresnel * (1.0 - rough * 0.8);
        }
    }
    // Soft light from the sky around the edge of people and cloth.
    if (vMaterial == 5 || vMaterial == 7 || vMaterial == 9) {
        color += skyColor * albedo * pow(1.0 - nv, 3.0) * 0.55 * (0.5 + 0.5 * n.y);
    }
#endif

    vec3 shown = mix(film(color), base, ownGlow) + uFinishLight * sweep;
    float opacity = uOpacity;
    if (uOpacity < 1.0) opacity = clamp(uOpacity + pow(1.0 - nv, 3.5) * -0.5, 0.35, 1.0);
    fragColor = vec4(fogged(shown, far), opacity);
}
)";

// Grows the mesh for soft halos around it.
constexpr char kHaloVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec4 aOutline;
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform float uWidth;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    world.xyz += normalize(mat3(uModel) * aOutline.xyz) * uWidth;
    gl_Position = uViewProjection * world;
}
)";

constexpr char kHaloFragment[] = R"(#version 300 es
precision highp float;
uniform vec3 uHalo;
out vec4 fragColor;
void main() {
    fragColor = vec4(uHalo, 1.0);
}
)";

constexpr char kSpotVertex[] = R"(#version 300 es
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform vec3 uNormal;
uniform float uRadius;
out vec2 vPlace;
void main() {
    vPlace = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    vec3 along = normalize(vec3(uNormal.y, -uNormal.x, 0.0));
    vec3 world = uCenter + (along * vPlace.x + cross(uNormal, along) * vPlace.y) * uRadius;
    gl_Position = uViewProjection * vec4(world, 1.0);
}
)";

constexpr char kSpotFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
uniform float uStrength;
out vec4 fragColor;
void main() {
    float strength = (1.0 - smoothstep(0.15, 1.0, length(vPlace))) * uStrength;
    fragColor = vec4(0.02, 0.03, 0.12, strength);
}
)";

constexpr char kDepthVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in vec4 aOutline;
uniform mat4 uShadowView;
uniform mat4 uModel;
out vec2 vLeaf;
flat out int vMaterial;
void main() {
    vMaterial = int(aNormal.w + 0.5);
    vLeaf = aOutline.xy * 0.5 + 0.5;
    gl_Position = uShadowView * uModel * vec4(aPosition, 1.0);
}
)";

constexpr char kDepthFragment[] = R"(#version 300 es
precision highp float;
in vec2 vLeaf;
flat in int vMaterial;
uniform sampler2D uLeaves;
void main() {
#ifndef SOLID
    if (vMaterial == 4 && texture(uLeaves, vLeaf).g < 0.42) discard;
#endif
}
)";

constexpr char kGrassVertex[] = R"(#version 300 es
layout(location = 0) in vec4 aBlade;   // place in the patch, height along the blade, side
layout(location = 1) in vec2 aRandom;  // turn and size
layout(location = 2) in vec2 aPatch;
uniform mat4 uViewProjection;
uniform vec3 uEye;
uniform float uRange;
uniform float uTime;
uniform highp sampler2D uHeightPicture;
uniform sampler2D uCover;
uniform sampler2D uNoise;
uniform vec3 uMap;
out vec3 vWorld;
out vec3 vColor;
void main() {
    vec2 root = aPatch + aBlade.xy;
    vec2 unit = (root + uMap.x) / (2.0 * uMap.x);
    float ground = textureLod(uHeightPicture, (unit * uMap.y + 0.5) / (uMap.y + 1.0), 0.0).r;
    vec4 cover = textureLod(uCover, unit, 0.0);
    float far = distance(root, uEye.xz);
    float clump = textureLod(uNoise, root * 0.045, 0.0).r;
    float size = (0.20 + 0.34 * aRandom.y) * (0.55 + 0.95 * clump);
    size *= smoothstep(0.35, 0.75, cover.a) * (1.0 - smoothstep(uRange * 0.62, uRange, far));
    // No blades right in front of the camera.
    size *= smoothstep(1.1, 2.4, distance(vec3(root.x, ground + 0.25, root.y), uEye));
    float t = aBlade.z;
    float turn = aRandom.x * 6.2831853;
    vec2 lean = vec2(cos(turn), sin(turn));
    vec2 across = vec2(-lean.y, lean.x);
    float gust = sin(uTime * 1.7 + root.x * 0.31 + root.y * 0.23) * 0.5 +
                 sin(uTime * 3.1 + root.y * 0.9) * 0.22;
    vec2 bend = lean * (0.32 + 0.25 * aRandom.y) + vec2(0.30, 0.12) * (gust + 0.4);
    // Far blades get wider, so fewer of them fill the picture.
    float width = (0.013 + 0.010 * aRandom.y) * (1.0 + far * 0.055) * (1.0 - t * 0.85);
    vWorld = vec3(root.x, ground - 0.02, root.y);
    vWorld.xz += bend * t * t * size + across * aBlade.w * width * step(0.02, size);
    vWorld.y += size * t * (1.0 - 0.14 * t);
    vec3 fresh = cover.rgb * vec3(1.06, 1.14, 0.72) + vec3(0.03, 0.05, 0.0);
    vColor = mix(cover.rgb * 0.62, fresh, t) * (0.84 + 0.32 * aRandom.x);
    gl_Position = uViewProjection * vec4(vWorld, 1.0);
}
)";

constexpr char kGrassFragment[] = R"(
in vec3 vWorld;
in vec3 vColor;
uniform vec3 uEye;
out vec4 fragColor;
void main() {
    float sun = sunlight(vWorld, vec3(0.0, 1.0, 0.0));
    vec3 color = vColor * mix(uShadow * 1.02, uLight * 1.05, sun);
    fragColor = vec4(fogged(color, distance(uEye, vWorld)), 1.0);
}
)";

std::string surface() {
    return std::string("#version 300 es\nprecision highp float;\n") + kLightCode + kSurfaceFragment + kFinishCode + kSurfaceMain;
}

std::string lit(const char* fragment) {
    return std::string("#version 300 es\nprecision highp float;\n") + kLightCode + fragment;
}

// The same shader for things without holes. Phones draw it faster, because it never throws
// pixels away and so hides what is behind it before any work is done.
std::string solid(std::string fragment, const char* define = "SOLID") {
    const std::string first = "#version 300 es\n";
    return first + "#define " + define + "\n" + fragment.substr(first.size());
}

float chance(int seed) {
    auto n = static_cast<uint32_t>(seed) * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    n = (n >> 22u) ^ n;
    return static_cast<float>(n & 0xFFFFFFu) / 16777215.0f;
}

}  // namespace

bool SceneRenderer::create(const std::vector<uint8_t>& pictures, bool small) {
    ShaderProgram::forgetCurrent();
    textures_.create(pictures, small);
    if (!skyProgram_.create(kSkyVertex, kSkyFragment) ||
        !plateProgram_.create(kSkyVertex, lit(kPlateFragment).c_str()) ||
        !waterProgram_.create(kWaterVertex, lit(kWaterFragment).c_str()) ||
        !surfaceProgram_.create(kSurfaceVertex, surface().c_str()) ||
        !solidProgram_.create(kSurfaceVertex, solid(surface()).c_str()) ||
        !leafDepthProgram_.create(kSurfaceVertex, kLeafDepthFragment) ||
        !leafProgram_.create(kSurfaceVertex, lit(kLeafFragment).c_str()) ||
        !solidDepthProgram_.create(kDepthVertex, solid(kDepthFragment).c_str()) ||
        !haloProgram_.create(kHaloVertex, kHaloFragment) ||
        !spotProgram_.create(kSpotVertex, kSpotFragment) ||
        !depthProgram_.create(kDepthVertex, kDepthFragment) ||
        !grassProgram_.create(kGrassVertex, lit(kGrassFragment).c_str()) ||
        !characters_.create(kLightCode, kFinishCode) || !effects_.create()) {
        return false;
    }
    // Made while loading: in the middle of a match a change to the simple graphics would stop the picture.
    haveLow_ = lowSurfaceProgram_.create(kSurfaceVertex, solid(surface(), "LOW").c_str()) &&
               lowSolidProgram_.create(kSurfaceVertex, solid(solid(surface()), "LOW").c_str());
    glGenVertexArrays(1, &emptyArray_);
    noise_ = makeNoisePicture();
    leaves_ = makeLeafPicture();
    buildGrassPatch();

    // Rings that get wider with distance, so the far edge reaches the horizon cheaply.
    MeshBuilder water;
    constexpr int kSides = 24;
    const float rings[] = {0.0f, 20.0f, 90.0f, 400.0f, 2400.0f};
    for (int ring = 0; ring < 4; ++ring) {
        for (int i = 0; i < kSides; ++i) {
            const auto point = [&](int side, float radius) {
                const float angle = static_cast<float>(side) * 6.2831853f / kSides;
                return Vec3{std::cos(angle) * radius, 0.0f, -std::sin(angle) * radius};
            };
            water.quad(point(i, rings[ring]), point(i, rings[ring + 1]),
                       point(i + 1, rings[ring + 1]), point(i + 1, rings[ring]));
        }
    }
    waterMesh_.upload(water);
    return true;
}

void SceneRenderer::destroy() {
    for (ShaderProgram* program : {&skyProgram_, &plateProgram_, &waterProgram_, &surfaceProgram_, &solidProgram_, &leafDepthProgram_, &leafProgram_, &solidDepthProgram_, &haloProgram_,
                                   &spotProgram_, &depthProgram_, &grassProgram_, &lowSurfaceProgram_, &lowSolidProgram_}) {
        program->destroy();
    }
    glDeleteVertexArrays(1, &emptyArray_);
    glDeleteVertexArrays(1, &grassArray_);
    glDeleteBuffers(1, &grassBlades_);
    glDeleteBuffers(1, &grassPlaces_);
    glDeleteTextures(1, &noise_);
    glDeleteTextures(1, &leaves_);
    for (const auto& [name, picture] : finishPictures_) {
        glDeleteTextures(1, &picture);
    }
    finishPictures_.clear();
    textures_.destroy();
    characters_.destroy();
    effects_.destroy();
    live_.destroy();
    freeShadowMap(&shadowMap_);
    freeShadowMap(&still_.map[0]);
    freeShadowMap(&still_.map[1]);
    still_ = {};
    emptyArray_ = grassArray_ = grassBlades_ = grassPlaces_ = noise_ = leaves_ = 0;
    waterMesh_.destroy();
}

void SceneRenderer::setQuality(int quality) {
    quality_ = quality;
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();
    constexpr int kSizes[] = {0, 1536, 2048};
    const int size = kSizes[quality];
    if (size == shadowMap_.size) {
        return;
    }
    freeShadowMap(&shadowMap_);
    freeShadowMap(&still_.map[0]);
    freeShadowMap(&still_.map[1]);
    still_.shown = still_.next = -1;
    if (size > 0) {
        shadowMap_ = makeShadowMap(size, true);
    }
}

void SceneRenderer::freeShadowMap(ShadowMap* map) {
    glDeleteTextures(1, &map->depth);
    glDeleteFramebuffers(1, &map->buffer);
    *map = {};
}

SceneRenderer::ShadowMap SceneRenderer::makeShadowMap(int size, bool compared) {
    ShadowMap map;
    GLint before = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGenTextures(1, &map.depth);
    bind(kShadowUnit, map.depth);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, size, size);
    const GLint filter = compared ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (compared) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    }
    glGenFramebuffers(1, &map.buffer);
    glBindFramebuffer(GL_FRAMEBUFFER, map.buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, map.depth, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        map.size = size;
    } else {
        LOG_ERROR("This phone cannot draw shadows");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    return map;
}

void SceneRenderer::begin(const Camera& camera, const Environment& environment, float aspect,
                          float seconds) {
    camera_ = camera;
    environment_ = environment;
    environment_.sunDirection = normalize(environment.sunDirection);
    aspect_ = aspect;
    seconds_ = seconds;
    haveShadows_ = false;
    mirror_ = false;
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();

    const float radians = camera.verticalDegrees * 3.14159265f / 180.0f;
    tanY_ = std::tan(radians * 0.5f);
    forward_ = normalize(camera.target - camera.eye);
    right_ = normalize(cross(forward_, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    up_ = cross(right_, forward_);
    viewProjection_ = Mat4::translation({camera.shiftX, camera.shiftY, 0.0f}) *
                      Mat4::perspective(radians, aspect, 0.25f, 3000.0f) *
                      Mat4::lookAt(camera.eye, camera.target, {0.0f, 1.0f, 0.0f});
    occlusion_.begin({camera.eye, forward_, right_, up_, tanY_ * aspect, tanY_, camera.shiftX, camera.shiftY});
}

bool SceneRenderer::seesBox(Vec3 low, Vec3 high) const {
    if (drawingShadows_) {
        return sees((low + high) * 0.5f, length(high - low) * 0.5f);
    }
    return mirror_ || occlusion_.visible(low, high);
}

void SceneRenderer::aimShadows(Vec3 center, float radius) {
    // Moves in whole shadow pixels, so edges do not crawl when the camera moves.
    const Vec3 sun = environment_.sunDirection;
    const Vec3 side = normalize(cross({0.0f, 1.0f, 0.0f}, sun), {1.0f, 0.0f, 0.0f});
    const Vec3 top = cross(sun, side);
    shadowSide_ = side;
    shadowTop_ = top;
    const float pixel = radius * 2.0f / static_cast<float>(shadowMap_.size);
    const auto snap = [pixel](float value) { return std::round(value / pixel) * pixel; };
    shadowCenter_ = side * snap(dot(center, side)) + top * snap(dot(center, top)) +
                    sun * dot(center, sun);
    shadowRadius_ = radius;
    const float reach = radius * 2.0f + 40.0f;
    Mat4 view;
    const Vec3 rows[3] = {side * (1.0f / radius), top * (1.0f / radius), sun * (-1.0f / reach)};
    for (int i = 0; i < 3; ++i) {
        const auto row = static_cast<std::size_t>(i);
        view.m[row] = rows[i].x;
        view.m[4 + row] = rows[i].y;
        view.m[8 + row] = rows[i].z;
        view.m[12 + row] = -dot(rows[i], shadowCenter_);
    }
    view.m[15] = 1.0f;
    shadowView_ = view;
    shadowMatrix_ = Mat4::translation({0.5f, 0.5f, 0.5f}) * Mat4::scaling({0.5f, 0.5f, 0.5f}) * view;
}

void SceneRenderer::drawShadowsInto(const ShadowMap& map, bool clear, const std::function<void()>& drawThings) {
    glBindFramebuffer(GL_FRAMEBUFFER, map.buffer);
    glViewport(0, 0, map.size, map.size);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    culling_ = false;
    if (clear) {
        glClear(GL_DEPTH_BUFFER_BIT);
    }
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.6f, 3.0f);
    solidDepthProgram_.use();
    solidDepthProgram_.set("uShadowView", shadowView_);
    depthProgram_.use();
    depthProgram_.set("uShadowView", shadowView_);
    depthProgram_.set("uLeaves", kLeafUnit);
    bind(kLeafUnit, leaves_);
    drawingShadows_ = true;
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();
    drawThings();
    drawingShadows_ = false;
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void SceneRenderer::shadows(Vec3 center, float radius, const std::function<void()>& drawThings) {
    if (shadowMap_.size == 0) {
        return;
    }
    GLint before = 0;
    GLint port[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGetIntegerv(GL_VIEWPORT, port);
    aimShadows(center, radius);
    drawShadowsInto(shadowMap_, true, drawThings);
    haveShadows_ = true;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glViewport(port[0], port[1], port[2], port[3]);
}

void SceneRenderer::shadows(Vec3 center, float radius, unsigned world, const std::function<void()>& drawStill, const std::function<void()>& drawMoving) {
    StillShadows& s = still_;
    if (shadowMap_.size > 0 && !s.refused && s.map[0].size == 0) {
        s.map[0] = makeShadowMap(shadowMap_.size, false);
        s.map[1] = makeShadowMap(shadowMap_.size, false);
        s.refused = s.map[0].size == 0 || s.map[1].size == 0;
    }
    if (shadowMap_.size == 0 || s.refused) {
        shadows(center, radius, [&] {
            drawStill();
            drawMoving();
        });
        return;
    }
    GLint before = 0;
    GLint port[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGetIntegerv(GL_VIEWPORT, port);
    const Vec3 sun = environment_.sunDirection;
    // How far a kept picture is from what is needed, as a part of its radius.
    const auto off = [&](int i) {
        const float size = radius / s.radius[i];
        return size < 0.75f || size > 1.34f ? 9.0f : length(center - s.center[i]) / s.radius[i];
    };
    const auto keep = [&](int i) {
        s.center[i] = center;
        s.radius[i] = radius;
        aimShadows(center, radius);
    };
    if (s.shown < 0 || s.world != world || length(s.sun - sun) > 0.0005f || off(s.shown) > 0.80f) {
        // Another place: everything at once.
        s.shown = 0;
        s.next = -1;
        s.world = world;
        s.sun = sun;
        keep(0);
        drawShadowsInto(s.map[0], true, drawStill);
    } else {
        if (s.next < 0 && (off(s.shown) > 0.11f || s.radius[s.shown] != radius)) {
            s.next = 1 - s.shown;
            s.slice = 0;
            keep(s.next);
        }
        if (s.next >= 0) {
            // One quarter in each picture, so no single picture takes longer than the others.
            aimShadows(s.center[s.next], s.radius[s.next]);
            const int half = shadowMap_.size / 2;
            slice_ = s.slice;
            glEnable(GL_SCISSOR_TEST);
            glScissor(slice_ % 2 * half, slice_ / 2 * half, half, half);
            drawShadowsInto(s.map[s.next], true, drawStill);
            glDisable(GL_SCISSOR_TEST);
            slice_ = -1;
            if (++s.slice == kSlices) {
                s.shown = s.next;
                s.next = -1;
            }
        }
    }
    aimShadows(s.center[s.shown], s.radius[s.shown]);
    while (!s.refused && !triedCopy_ && glGetError() != GL_NO_ERROR) {
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s.map[s.shown].buffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, shadowMap_.buffer);
    glBlitFramebuffer(0, 0, shadowMap_.size, shadowMap_.size, 0, 0, shadowMap_.size, shadowMap_.size, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    if (!triedCopy_) {
        triedCopy_ = true;
        if (glGetError() != GL_NO_ERROR) {
            LOG_ERROR("This phone cannot copy shadows");
            s.refused = true;
        }
    }
    drawShadowsInto(shadowMap_, false, drawMoving);
    haveShadows_ = true;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glViewport(port[0], port[1], port[2], port[3]);
}

void SceneRenderer::startPicture() {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    culling_ = false;
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();
    glClearColor(environment_.skyLow.x, environment_.skyLow.y, environment_.skyLow.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    bind(kNoiseUnit, noise_);
    bind(kLeafUnit, leaves_);
    bind(kShadowUnit, shadowMap_.depth);
    sparks_.clear();
    dragons_.clear();
    flames_.clear();
    GLint port[4];
    glGetIntegerv(GL_VIEWPORT, port);
    effects_.camera(viewProjection_, camera_.eye, static_cast<float>(port[3]) * 0.5f / tanY_);
    textures_.bindCharacters();
}

const char* SceneRenderer::finishCode() { return kFinishCode; }

std::string SceneRenderer::withLight(const char* fragment) { return lit(fragment); }

void SceneRenderer::lightFor(const ShaderProgram& program) const {
    useCamera(program);
    useLight(program);
    program.set("uTop", environment_.skyTop);
}

void SceneRenderer::drawSparks(bool alpha) {
    cull(false);
    for (const DragonLight& dragon : dragons_) {
        effects_.dragon(dragon, seconds_, alpha);
    }
    dragons_.clear();
    for (const FlameLight& flames : flames_) {
        effects_.flames(flames, seconds_, alpha);
    }
    flames_.clear();
    effects_.clouds(clouds_, right_, up_, environment_.sunDirection, environment_.light, seconds_);
    clouds_.clear();
    effects_.sparks(sparks_);
    live_.draw(viewProjection_, effects_.pixels(), seconds_, quality_);
    sparks_.clear();
}

void SceneRenderer::cull(bool on) {
    if (culling_ != on) {
        culling_ = on;
        on ? glEnable(GL_CULL_FACE) : glDisable(GL_CULL_FACE);
    }
}

bool SceneRenderer::sees(Vec3 center, float radius) const {
    if (drawingShadows_) {
        const Vec3 to = center - shadowCenter_;
        if (slice_ >= 0) {
            const float x = dot(to, shadowSide_) * (slice_ % 2 == 0 ? -1.0f : 1.0f);
            const float y = dot(to, shadowTop_) * (slice_ / 2 == 0 ? -1.0f : 1.0f);
            return x > -radius && y > -radius && x < shadowRadius_ + radius && y < shadowRadius_ + radius;
        }
        const Vec3 flat = to - environment_.sunDirection * dot(to, environment_.sunDirection);
        return length(flat) < shadowRadius_ * 1.42f + radius;
    }
    const Vec3 to = center - camera_.eye;
    const float depth = dot(to, forward_);
    if (depth < -radius) {
        return false;
    }
    // Distance to the slanted sides of the view. The slope makes them count for more.
    const float tanX = tanY_ * aspect_;
    const float sideways = std::fabs(dot(to, right_)) - depth * tanX;
    const float upwards = std::fabs(dot(to, up_)) - depth * tanY_;
    return sideways < radius * std::sqrt(1.0f + tanX * tanX) &&
           upwards < radius * std::sqrt(1.0f + tanY_ * tanY_);
}

bool SceneRenderer::project(Vec3 world, float* x, float* y) const {
    const float w = dot(world - camera_.eye, forward_);
    if (w < 0.1f) {
        return false;
    }
    const Vec3 to = world - camera_.eye;
    *x = 0.5f + 0.5f * (dot(to, right_) / (w * tanY_ * aspect_) + camera_.shiftX);
    *y = 0.5f - 0.5f * (dot(to, up_) / (w * tanY_) + camera_.shiftY);
    return true;
}

void SceneRenderer::useCamera(const ShaderProgram& program) const {
    program.use();
    program.set("uViewProjection", viewProjection_);
    program.set("uEye", camera_.eye);
}

void SceneRenderer::useLight(const ShaderProgram& program) const {
    program.set("uSun", environment_.sunDirection);
    program.set("uLight", environment_.light);
    program.set("uShadow", environment_.shadow);
    program.set("uLow", environment_.skyLow);
    program.set("uFog", environment_.fogStart, environment_.fogEnd);
    program.set("uShadowMatrix", shadowMatrix_);
    program.set("uShadowMap", kShadowUnit);
    program.set("uShadowTexel", haveShadows_ ? 1.0f / static_cast<float>(shadowMap_.size) : 0.0f);
}

void SceneRenderer::sky(GLuint skyTexture) {
    skyProgram_.use();
    skyProgram_.set("uForward", forward_);
    skyProgram_.set("uRight", right_);
    skyProgram_.set("uUp", up_);
    skyProgram_.set("uTan", tanY_ * aspect_, tanY_);
    skyProgram_.set("uShift", camera_.shiftX, camera_.shiftY);
    skyProgram_.set("uTop", environment_.skyTop);
    skyProgram_.set("uLow", environment_.skyLow);
    skyProgram_.set("uCloud", environment_.cloud);
    skyProgram_.set("uSun", environment_.sunDirection);
    skyProgram_.set("uTime", seconds_);
    skyProgram_.set("uPainted", skyTexture != 0 ? 1 : 0);
    skyProgram_.set("uPicture", kSkyUnit);
    skyProgram_.set("uNoise", kNoiseUnit);
    bind(kSkyUnit, skyTexture);
    glDepthMask(GL_FALSE);
    cull(false);
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
}

void SceneRenderer::plate(GLuint picture, Plate part, float stage) {
    plateProgram_.use();
    plateProgram_.set("uForward", forward_);
    plateProgram_.set("uRight", right_);
    plateProgram_.set("uUp", up_);
    plateProgram_.set("uTan", tanY_ * aspect_, tanY_);
    plateProgram_.set("uShift", camera_.shiftX, camera_.shiftY);
    useLight(plateProgram_);
    plateProgram_.set("uEye", camera_.eye);
    plateProgram_.set("uPicture", kSkyUnit);
    plateProgram_.set("uNoise", kNoiseUnit);
    plateProgram_.set("uPart", static_cast<int>(part));
    plateProgram_.set("uStage", stage);
    plateProgram_.set("uTime", seconds_);
    bind(kSkyUnit, picture);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    cull(false);
    if (part != Plate::kAll) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    }
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
}

void SceneRenderer::water(float height, const GroundPictures* ground) {
    useCamera(waterProgram_);
    useLight(waterProgram_);
    waterProgram_.set("uHeight", height);
    waterProgram_.set("uDeep", environment_.waterDeep);
    waterProgram_.set("uShine", environment_.waterShine);
    waterProgram_.set("uTop", environment_.skyTop);
    waterProgram_.set("uTime", seconds_);
    waterProgram_.set("uNoise", kNoiseUnit);
    waterProgram_.set("uHeightPicture", kHeightUnit);
    waterProgram_.set("uMap", ground != nullptr ? Vec3{ground->halfSize, ground->heightCells, 0.0f} : Vec3{});
    bind(kHeightUnit, ground != nullptr ? ground->height : 0);
    cull(false);
    waterMesh_.draw();
}

void SceneRenderer::mirror(bool on, float height) {
    ++picture_;
    boundFinish_ = nullptr;
    live_.clear();
    mirror_ = on;
    mirrorHeight_ = height;
    glFrontFace(on ? GL_CW : GL_CCW);
}

Mat4 SceneRenderer::mirrored(const Mat4& model) const {
    return mirror_ ? Mat4::translation({0.0f, 2.0f * mirrorHeight_, 0.0f}) *
                         Mat4::scaling({1.0f, -1.0f, 1.0f}) * model
                   : model;
}

void SceneRenderer::useSurface(const Mat4& model, float opacity, bool holes) {
    holes = holes || mirror_;
    const bool low = quality_ == 0 && haveLow_;
    const ShaderProgram& program = low ? (holes ? lowSurfaceProgram_ : lowSolidProgram_) : holes ? surfaceProgram_ : solidProgram_;
    Sent& sent = sent_[(low ? 2 : 0) + (holes ? 1 : 0)];
    program.use();
    if (sent.picture != picture_) {
        // Everything that stays the same for the whole picture is sent only once.
        sent = {};
        sent.picture = picture_;
        useCamera(program);
        useLight(program);
        program.set("uTop", environment_.skyTop);
        program.set("uTime", seconds_);
        program.set("uTopmost", mirror_ ? mirrorHeight_ : 1.0e6f);
        program.set("uNoise", kNoiseUnit);
        program.set("uLeaves", kLeafUnit);
        program.set("uRelief", quality_ > 0 ? 1.0f : 0.0f);
        program.set("uFinish", 0);
        program.set("uFinishPicture", kFinishUnit);
        program.set("uOpacity", 1.0f);
    }
    program.set("uModel", model);
    if (sent.opacity != opacity) {
        sent.opacity = opacity;
        program.set("uOpacity", opacity);
    }
    if (sent.finish != finish_ || sent.finishOn != finishOn_) {
        sent.finish = finish_;
        sent.finishOn = finishOn_;
        program.set("uFinish", finish_ != nullptr ? static_cast<int>(finish_->pattern) : 0);
        if (finish_ != nullptr) {
            program.set("uFinishOn", finishOn_);
            program.set("uFinishDark", finish_->dark.toVec3());
            program.set("uFinishMain", finish_->main.toVec3());
            program.set("uFinishLight", finish_->light.toVec3());
            program.set("uFinishForm", finish_->size, finish_->metal);
            bindFinish(program, finish_);
        }
    } else if (finish_ != nullptr && boundFinish_ != finish_ && (finish_->picture != nullptr || finish_->pattern == Pattern::kCode)) {
        // Something else with a picture was drawn in between.
        bindFinish(program, finish_);
    }
}

void SceneRenderer::character(const character::SkinnedMesh& mesh, const std::array<Mat4, character::kBoneCount>& bones, const character::CharacterLook& look, bool simple) {
    if (mesh.empty()) {
        return;
    }
    cull(false);
    if (drawingShadows_) {
        characters_.drawShadow(mesh, bones, shadowView_);
        return;
    }
    if (sentCharacters_ != picture_) {
        sentCharacters_ = picture_;
        characters_.newPicture();
    }
    const Finish* finish = look.finish;
    const auto setup = [this, finish](const ShaderProgram& program) {
        useCamera(program);
        useLight(program);
        program.set("uTop", environment_.skyTop);
        program.set("uNoise", kNoiseUnit);
        bindFinish(program, finish);
    };
    simple = simple || quality_ == 0;
    if (!mirror_) {
        characters_.draw(mesh, bones, look, setup, seconds_, simple);
        return;
    }
    std::array<Mat4, character::kBoneCount> turned;
    for (std::size_t i = 0; i < turned.size(); ++i) {
        turned[i] = mirrored(bones[i]);
    }
    characters_.draw(mesh, turned, look, setup, seconds_, simple);
}

void SceneRenderer::bindFinish(const ShaderProgram& program, const Finish* finish) {
    // Always its own place, also when it is not used: two kinds of pictures at one place are an error on some phones.
    program.set("uFinishPicture", kFinishUnit);
    if (finish == nullptr) {
        return;
    }
    if (finish->pattern == Pattern::kCode) {
        boundFinish_ = finish;
        GLuint picture = live_.picture(finish->effect, finish, {finish->dark.toVec3(), finish->main.toVec3(), finish->light.toVec3()}, finishPower_);
        program.use();
        if (picture == 0) {
            // The code does not work on this phone: one plain color.
            GLuint& plain = finishPictures_[std::string("!") + finish->id];
            if (plain == 0) {
                const Color c = finish->main;
                const uint8_t pixel[4] = {c.r, c.g, c.b, 0};
                glGenTextures(1, &plain);
                bind(kFinishUnit, plain);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            }
            picture = plain;
        }
        bind(kFinishUnit, picture);
        return;
    }
    if (finish->picture == nullptr) {
        return;
    }
    boundFinish_ = finish;
    const auto known = finishPictures_.find(finish->picture);
    GLuint picture = known != finishPictures_.end() ? known->second : 0;
    if (known == finishPictures_.end()) {
        const std::vector<uint8_t> file = loadFinish_ ? loadFinish_(finish->picture) : std::vector<uint8_t>();
        character::GltfPicture image;
        if (!file.empty() && character::decodePng(file.data(), file.size(), &image) && image.width <= 2048 && image.height <= 2048) {
            glGenTextures(1, &picture);
            bind(kFinishUnit, picture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            // Every second copy is turned over, so no picture shows a seam.
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
        } else {
            LOG_ERROR("%s is no picture for a skin", finish->picture);
        }
        finishPictures_[finish->picture] = picture;
    }
    bind(kFinishUnit, picture);
}

void SceneRenderer::finishSparks(const Finish* finish, LiveEffects::Around around, const Mat4& place, float length, float power, float amount) {
    if (finish != nullptr && finish->effect != nullptr && !drawingShadows_ && !mirror_) {
        live_.sparks(finish->effect, around, place, length, {finish->dark.toVec3(), finish->main.toVec3(), finish->light.toVec3()}, power, amount);
    }
}

void SceneRenderer::finish(const Finish* finish, int material) {
    finish_ = finish != nullptr && finish->pattern != Pattern::kNone ? finish : nullptr;
    finishOn_ = material;
}

void SceneRenderer::mesh(const Mesh& mesh, const Mat4& place) {
    if (drawingShadows_) {
        const ShaderProgram& program = mesh.hasLeaves() ? depthProgram_ : solidDepthProgram_;
        program.use();
        program.set("uModel", place);
        mesh.draw();
        return;
    }
    cull(true);
    useSurface(mirrored(place), 1.0f, mesh.hasLeaves());
    mesh.draw();
}

void SceneRenderer::leafSurface() {
    const ShaderProgram& program = pass_ == Pass::kLeafDepth ? leafDepthProgram_ : leafProgram_;
    program.use();
    if (leafPass_ == pass_) {
        return;
    }
    leafPass_ = pass_;
    cull(true);
    useCamera(program);
    if (pass_ == Pass::kLeaves) {
        useLight(program);
        program.set("uTop", environment_.skyTop);
    }
    program.set("uTime", seconds_);
    program.set("uLeaves", kLeafUnit);
    program.set("uModel", Mat4::identity());
}

void SceneRenderer::layers(const std::function<void(bool leaves)>& drawFields) {
    pass_ = Pass::kSolid;
    drawFields(false);
    pass_ = Pass::kLeafDepth;
    leafPass_ = Pass::kAll;
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    drawFields(true);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    pass_ = Pass::kLeaves;
    glDepthFunc(GL_EQUAL);
    glDepthMask(GL_FALSE);
    drawFields(true);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    pass_ = Pass::kAll;
}

void SceneRenderer::fields(const Mesh& mesh) { fields(mesh, {}, -1.0f, 1.0e9f); }

void SceneRenderer::fields(const Mesh& mesh, Vec3 eye, float from, float to) {
    // Neighbours in the list are drawn together.
    GLsizei first = 0;
    GLsizei count = 0;
    bool leaves = false;
    const ShaderProgram* depth = nullptr;
    int surface = -1;
    const auto flush = [&] {
        if (count == 0) {
            return;
        }
        if (pass_ != Pass::kAll) {
            if (leaves) {
                leafSurface();
            } else if (surface != 0) {
                surface = 0;
                cull(true);
                useSurface(Mat4::identity(), 1.0f, false);
            }
        } else if (drawingShadows_) {
            const ShaderProgram& program = leaves ? depthProgram_ : solidDepthProgram_;
            if (depth != &program) {
                depth = &program;
                program.use();
                program.set("uModel", Mat4::identity());
            }
        } else if (surface != (leaves ? 1 : 0)) {
            surface = leaves ? 1 : 0;
            cull(true);
            useSurface(mirrored(Mat4::identity()), 1.0f, leaves);
        }
        mesh.draw(first, count);
        count = 0;
    };
    const auto around = [&](const Mesh::Part& part) {
        const Vec3 eye = camera_.eye;
        return !part.leaves && eye.x > part.low.x && eye.x < part.high.x && eye.z > part.low.z && eye.z < part.high.z;
    };
    for (const bool closest : {true, false}) {
        for (const Mesh::Part& part : mesh.parts()) {
            if (around(part) != closest || (pass_ != Pass::kAll && part.leaves == (pass_ == Pass::kSolid))) {
                continue;
            }
            if (from >= 0.0f || to < 1.0e8f) {
                const float far = part.distance(eye);
                if (far < from || far >= to) {
                    continue;
                }
            }
            if (!seesBox(part.low, part.high)) {
                continue;
            }
            if (count > 0 && part.leaves == leaves && part.first == first + count) {
                count += part.count;
                continue;
            }
            flush();
            first = part.first;
            count = part.count;
            leaves = part.leaves;
        }
        flush();
    }
}

void SceneRenderer::clearMesh(const Mesh& mesh, const Mat4& model, float opacity, bool solid, const std::vector<std::pair<GLsizei, GLsizei>>* parts) {
    useSurface(model, opacity, mesh.hasLeaves());
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    cull(true);
    glDepthMask(solid ? GL_TRUE : GL_FALSE);
    if (parts != nullptr) {
        for (const auto& [first, count] : *parts) {
            mesh.draw(first, count);
        }
    } else {
        mesh.draw();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void SceneRenderer::halo(const Mesh& mesh, const Mat4& place, Vec3 color, float width) {
    if (drawingShadows_) {
        return;
    }
    useCamera(haloProgram_);
    haloProgram_.set("uModel", mirrored(place));
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    cull(true);
    constexpr int kLayers = 5;
    for (int i = 1; i <= kLayers; ++i) {
        const float t = static_cast<float>(i) / kLayers;
        haloProgram_.set("uWidth", width * t);
        haloProgram_.set("uHalo", color * (0.16f * (1.15f - t)));
        mesh.draw();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void SceneRenderer::groundShadow(Vec3 center, float radius, Vec3 normal) {
    useCamera(spotProgram_);
    spotProgram_.set("uCenter", center);
    spotProgram_.set("uNormal", normal);
    spotProgram_.set("uRadius", radius);
    // Only a hint of contact when real shadows are there.
    spotProgram_.set("uStrength", haveShadows_ ? 0.40f : 0.62f);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glDepthMask(GL_FALSE);
    cull(false);
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void SceneRenderer::buildGrassPatch() {
    // Each blade is two steps and a tip. Random but fixed places keep the patches seamless.
    struct Vertex {
        float x, z, t, side;
        float turn, size;
    };
    std::vector<Vertex> vertices;
    constexpr int kBlades = 300;
    for (int i = 0; i < kBlades; ++i) {
        const float x = chance(i * 4) * kGrassPatch;
        const float z = chance(i * 4 + 1) * kGrassPatch;
        const float turn = chance(i * 4 + 2);
        const float size = chance(i * 4 + 3);
        const auto at = [&](float t, float side) { vertices.push_back({x, z, t, side, turn, size}); };
        at(0.0f, -1.0f); at(0.0f, 1.0f); at(0.5f, 1.0f);
        at(0.0f, -1.0f); at(0.5f, 1.0f); at(0.5f, -1.0f);
        at(0.5f, -1.0f); at(0.5f, 1.0f); at(1.0f, 0.0f);
    }
    grassVertices_ = static_cast<GLsizei>(vertices.size());
    glGenVertexArrays(1, &grassArray_);
    glGenBuffers(1, &grassBlades_);
    glGenBuffers(1, &grassPlaces_);
    glBindVertexArray(grassArray_);
    glBindBuffer(GL_ARRAY_BUFFER, grassBlades_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, turn)));
    glBindBuffer(GL_ARRAY_BUFFER, grassPlaces_);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(2, 1);
    glBindVertexArray(0);
}

void SceneRenderer::grass(const GroundPictures& ground, float range) {
    // Patches in view, near and far ones apart: far patches use only a part of the blades.
    std::vector<Point2> lists[2];
    const int reach = static_cast<int>(range / kGrassPatch) + 1;
    const int middleX = static_cast<int>(std::floor(camera_.eye.x / kGrassPatch));
    const int middleZ = static_cast<int>(std::floor(camera_.eye.z / kGrassPatch));
    for (int row = -reach; row <= reach; ++row) {
        for (int column = -reach; column <= reach; ++column) {
            const float x = static_cast<float>(middleX + column) * kGrassPatch;
            const float z = static_cast<float>(middleZ + row) * kGrassPatch;
            const float dx = x + kGrassPatch * 0.5f - camera_.eye.x;
            const float dz = z + kGrassPatch * 0.5f - camera_.eye.z;
            const float far = std::hypot(dx, dz);
            if (far > range + kGrassPatch * 0.7f) {
                continue;
            }
            // Height is not known here, so only the direction counts, with a wide margin.
            const Vec3 flat = normalize({forward_.x, 0.0f, forward_.z}, {0.0f, 0.0f, -1.0f});
            const float ahead = dx * flat.x + dz * flat.z;
            const float aside = std::fabs(dx * flat.z - dz * flat.x);
            if (far > 7.0f && std::fabs(forward_.y) < 0.6f &&
                aside > std::max(ahead, 0.0f) * tanY_ * aspect_ * 1.15f + 5.0f) {
                continue;
            }
            if (far > 7.0f && std::fabs(forward_.y) < 0.6f && ahead < -4.0f) {
                continue;
            }
            if (ground.heights != nullptr) {
                const int cells = static_cast<int>(ground.heightCells);
                const int c = static_cast<int>(std::floor((x + kGrassPatch * 0.5f + ground.halfSize) / kGrassPatch));
                const int r = static_cast<int>(std::floor((z + kGrassPatch * 0.5f + ground.halfSize) / kGrassPatch));
                if (c < 0 || r < 0 || c >= cells || r >= cells) {
                    continue;
                }
                const auto corner = [&](int column, int line) { return (*ground.heights)[static_cast<std::size_t>(line * (cells + 1) + column)]; };
                const float heights[] = {corner(c, r), corner(c + 1, r), corner(c, r + 1), corner(c + 1, r + 1)};
                const auto [lowest, highest] = std::minmax_element(std::begin(heights), std::end(heights));
                if (!seesBox({x - 0.3f, *lowest - 0.1f, z - 0.3f}, {x + kGrassPatch + 0.3f, *highest + 1.1f, z + kGrassPatch + 0.3f})) {
                    continue;
                }
            }
            lists[far < range * 0.42f ? 0 : 1].push_back({x, z});
        }
    }
    useCamera(grassProgram_);
    useLight(grassProgram_);
    grassProgram_.set("uRange", range);
    grassProgram_.set("uTime", seconds_);
    grassProgram_.set("uHeightPicture", kHeightUnit);
    grassProgram_.set("uCover", kCoverUnit);
    grassProgram_.set("uNoise", kNoiseUnit);
    grassProgram_.set("uMap", Vec3{ground.halfSize, ground.heightCells, 0.0f});
    bind(kHeightUnit, ground.height);
    bind(kCoverUnit, ground.cover);
    cull(false);
    glBindVertexArray(grassArray_);
    glBindBuffer(GL_ARRAY_BUFFER, grassPlaces_);
    for (int i = 0; i < 2; ++i) {
        if (lists[i].empty()) {
            continue;
        }
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(lists[i].size() * sizeof(Point2)),
                     lists[i].data(), GL_STREAM_DRAW);
        const GLsizei count = i == 0 ? grassVertices_ : grassVertices_ / 3 / 9 * 9;
        glDrawArraysInstanced(GL_TRIANGLES, 0, count, static_cast<GLsizei>(lists[i].size()));
    }
    glBindVertexArray(0);
}

}  // namespace totoyo
