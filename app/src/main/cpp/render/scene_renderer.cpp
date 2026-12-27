#include "render/scene_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "core/log.h"
#include "render/pictures.h"

namespace totoyo {
namespace {

// Texture places. The user interface uses 0 and 1.
constexpr int kSkyUnit = 0;
constexpr int kNoiseUnit = 2;
constexpr int kLeafUnit = 3;
constexpr int kShadowUnit = 4;
constexpr int kHeightUnit = 5;
constexpr int kCoverUnit = 6;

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
    return mix(color, uLow, smoothstep(uFog.x, uFog.y, far) * 0.88);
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
    body *= 0.86 + 0.28 * a.r;

    // Flat views mirror the sky, steep views look into the water.
    float mirror = 0.03 + 0.80 * pow(1.0 - max(dot(n, v), 0.0), 4.0);
    vec3 r = reflect(-v, n);
    vec3 reflected = mix(uLow, uTop, pow(clamp(r.y, 0.0, 1.0), 0.55));
    vec3 color = mix(body, reflected, clamp(mirror, 0.0, 0.85));

    float shine = pow(max(dot(normalize(uSun + v), n), 0.0), 160.0);
    color += uLight * shine * 1.1;
    float crest = smoothstep(0.62, 0.78, a.r * 0.55 + c.g * 0.45) * calm;
    color += uShine * crest * 0.06;

    // Foam rolls in towards the beach.
    float roll = depth + (b.r - 0.5) * 0.9 + sin(uTime * 0.7 + b.g * 9.0) * 0.16;
    float foam = (1.0 - smoothstep(0.05, 0.42, roll)) + (1.0 - smoothstep(0.0, 0.10, abs(roll - 0.85))) * 0.45;
    foam *= smoothstep(0.30, 0.62, c.r + 0.22);
    color = mix(color, uLight * vec3(0.96, 0.99, 1.0), clamp(foam, 0.0, 0.92));

    color = mix(color, uLow, smoothstep(140.0, 1400.0, far));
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
uniform sampler2D uNoise;
uniform sampler2D uLeaves;
out vec4 fragColor;
void main() {
#ifndef SOLID
    // A reflection ends at the mirror.
    if (vWorld.y > uTopmost) discard;
#endif
    vec3 n = normalize(vNormal);
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
    vec3 v = toEye / far;
    vec3 base = vColor.rgb;

    // Flat place on the surface for the detail pictures.
    vec3 side = abs(vLocalNormal);
    vec2 p = side.y > max(side.x, side.z) ? vLocal.xz : (side.x > side.z ? vLocal.zy : vLocal.xy);
    float shine = 0.0;
    float polish = 24.0;
    float softness = 0.30;
    float back = 0.0;
    if (vMaterial == 1) {
        vec4 wide = texture(uNoise, p * 0.021);
        vec4 near = texture(uNoise, p * 0.17);
        vec4 fine = texture(uNoise, p * 0.71);
        float detail = 1.0 - smoothstep(20.0, 110.0, far);
        base *= 0.80 + 0.40 * wide.r;
        base *= mix(1.0, 0.68 + 0.36 * near.r + 0.28 * fine.g, detail);
        base += vec3(0.05, 0.05, -0.01) * (near.g - 0.5) * detail;
        softness = 0.55;
    } else if (vMaterial == 2) {
        vec4 near = texture(uNoise, p * 0.23);
        vec4 fine = texture(uNoise, p * 0.9);
        base *= 0.72 + 0.34 * near.r + 0.20 * fine.g;
        base *= 0.80 + 0.20 * near.a;
        shine = 0.05;
    } else if (vMaterial == 3) {
        vec4 grain = texture(uNoise, vec2(p.x * 0.22, p.y * 0.95));
        base *= 0.70 + 0.45 * grain.b + 0.12 * texture(uNoise, p * 0.8).g;
        base *= 0.78 + 0.22 * smoothstep(0.0, 0.07, abs(fract(p.y * 3.1) - 0.5));
    } else if (vMaterial == 4) {
        vec4 leaf = texture(uLeaves, vLeaf);
#ifndef SOLID
        if (leaf.g < 0.42) discard;
#endif
        base *= 0.55 + 0.68 * leaf.r;
        softness = 0.80;
        back = 0.35;
    } else if (vMaterial == 5) {
        vec4 folds = texture(uNoise, p * vec2(1.9, 1.1));
        base *= 0.84 + 0.22 * folds.r + 0.12 * texture(uNoise, p * 9.0).g;
        softness = 0.40;
    } else if (vMaterial == 6) {
        base *= 0.86 + 0.20 * texture(uNoise, p * vec2(2.0, 0.4)).b;
        shine = 0.85;
        polish = 46.0;
        base = mix(base, mix(uLow, uTop, clamp(reflect(-v, n).y * 0.5 + 0.5, 0.0, 1.0)), 0.16);
    } else if (vMaterial == 7) {
        softness = 0.26;
        back = 0.10;
    } else if (vMaterial == 8) {
        vec4 wide = texture(uNoise, p * 0.11);
        vec4 near = texture(uNoise, p * 0.53);
        base *= 0.84 + 0.14 * wide.r + 0.14 * near.g;
        // Weather marks: old plaster gets darker in stains.
        base *= mix(vec3(1.0), vec3(0.80, 0.78, 0.76), smoothstep(0.60, 0.82, wide.r) * 0.55);
        base *= 0.92 + 0.08 * near.a;
    } else if (vMaterial == 9) {
        base *= 0.88 + 0.18 * texture(uNoise, p * vec2(7.0, 1.2)).b;
        shine = 0.30;
        polish = 30.0;
        softness = 0.34;
    } else if (vMaterial == 10) {
        base *= 0.90 + 0.14 * texture(uNoise, p * 0.17).r;
        shine = 0.55;
        polish = 90.0;
    }

    float facing = dot(n, uSun);
    float sun = smoothstep(-0.06 - back, softness, facing);
    float open = sunlight(vWorld, n);
    // Locks of hair would throw harsh stripes on each other.
    if (vMaterial == 9) open = 0.45 + 0.55 * open;
    sun *= open;
    // The sky lights from above, sunny ground lights a little from below.
    vec3 shade = uShadow * (0.80 + 0.26 * n.y) + vec3(0.05, 0.06, 0.02) * max(-n.y, 0.0);
    vec3 color = base * mix(shade, uLight * 1.05, sun);
    float gloss = pow(max(dot(normalize(uSun + v), n), 0.0), polish) * shine;
    color += uLight * gloss * (0.25 + 0.75 * sun);
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.5);
    color += uTop * rim * 0.16 * (0.4 + 0.6 * max(n.y + 0.3, 0.0));
    color = mix(color, vColor.rgb, vColor.a);
    float opacity = uOpacity;
    if (uOpacity < 1.0) opacity = clamp(uOpacity + rim * -0.5, 0.35, 1.0);
    fragColor = vec4(fogged(color, far), opacity);
}
)";

// Grows the mesh along its outline directions. Also used for soft halos.
constexpr char kOutlineVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec4 aOutline;
layout(location = 3) in vec4 aColor;
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform vec3 uEye;
uniform float uWidth;
uniform float uFixed;
out vec4 vColor;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vec3 direction = normalize(mat3(uModel) * aOutline.xyz);
    // Keeps the line about as thick on screen near and far.
    float size = mix(uWidth * clamp(length(uEye - world.xyz) * 0.22, 0.6, 4.0), uWidth, uFixed);
    world.xyz += direction * size;
    vColor = aColor;
    gl_Position = uViewProjection * world;
}
)";

constexpr char kOutlineFragment[] = R"(#version 300 es
precision highp float;
in vec4 vColor;
uniform vec3 uHalo;
uniform float uFixed;
out vec4 fragColor;
void main() {
    vec3 ink = vColor.rgb * 0.30 + vec3(0.02, 0.02, 0.05);
    fragColor = vec4(mix(ink, uHalo, uFixed), 1.0);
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

std::string lit(const char* fragment) {
    return std::string("#version 300 es\nprecision highp float;\n") + kLightCode + fragment;
}

// The same shader for things without holes. Phones draw it faster, because it never throws
// pixels away and so hides what is behind it before any work is done.
std::string solid(std::string fragment) {
    const std::string first = "#version 300 es\n";
    return first + "#define SOLID\n" + fragment.substr(first.size());
}

float chance(int seed) {
    auto n = static_cast<uint32_t>(seed) * 747796405u + 2891336453u;
    n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u;
    n = (n >> 22u) ^ n;
    return static_cast<float>(n & 0xFFFFFFu) / 16777215.0f;
}

}  // namespace

bool SceneRenderer::create() {
    if (!skyProgram_.create(kSkyVertex, kSkyFragment) ||
        !waterProgram_.create(kWaterVertex, lit(kWaterFragment).c_str()) ||
        !surfaceProgram_.create(kSurfaceVertex, lit(kSurfaceFragment).c_str()) ||
        !solidProgram_.create(kSurfaceVertex, solid(lit(kSurfaceFragment)).c_str()) ||
        !solidDepthProgram_.create(kDepthVertex, solid(kDepthFragment).c_str()) ||
        !outlineProgram_.create(kOutlineVertex, kOutlineFragment) ||
        !spotProgram_.create(kSpotVertex, kSpotFragment) ||
        !depthProgram_.create(kDepthVertex, kDepthFragment) ||
        !grassProgram_.create(kGrassVertex, lit(kGrassFragment).c_str())) {
        return false;
    }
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
    for (ShaderProgram* program : {&skyProgram_, &waterProgram_, &surfaceProgram_, &solidProgram_, &solidDepthProgram_, &outlineProgram_,
                                   &spotProgram_, &depthProgram_, &grassProgram_}) {
        program->destroy();
    }
    glDeleteVertexArrays(1, &emptyArray_);
    glDeleteVertexArrays(1, &grassArray_);
    glDeleteBuffers(1, &grassBlades_);
    glDeleteBuffers(1, &grassPlaces_);
    glDeleteTextures(1, &noise_);
    glDeleteTextures(1, &leaves_);
    glDeleteTextures(1, &shadowMap_.depth);
    glDeleteFramebuffers(1, &shadowMap_.buffer);
    shadowMap_ = {};
    emptyArray_ = grassArray_ = grassBlades_ = grassPlaces_ = noise_ = leaves_ = 0;
    waterMesh_.destroy();
}

void SceneRenderer::setQuality(int quality) {
    quality_ = quality;
    constexpr int kSizes[] = {0, 1536, 2048};
    const int size = kSizes[quality];
    if (size == shadowMap_.size) {
        return;
    }
    glDeleteTextures(1, &shadowMap_.depth);
    glDeleteFramebuffers(1, &shadowMap_.buffer);
    shadowMap_ = {};
    if (size == 0) {
        return;
    }
    GLint before = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGenTextures(1, &shadowMap_.depth);
    bind(kShadowUnit, shadowMap_.depth);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, size, size);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shadowMap_.buffer);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMap_.buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowMap_.depth, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        shadowMap_.size = size;
    } else {
        LOG_ERROR("This phone cannot draw shadows");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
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

    const float radians = camera.verticalDegrees * 3.14159265f / 180.0f;
    tanY_ = std::tan(radians * 0.5f);
    forward_ = normalize(camera.target - camera.eye);
    right_ = normalize(cross(forward_, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    up_ = cross(right_, forward_);
    viewProjection_ = Mat4::translation({camera.shiftX, camera.shiftY, 0.0f}) *
                      Mat4::perspective(radians, aspect, 0.25f, 3000.0f) *
                      Mat4::lookAt(camera.eye, camera.target, {0.0f, 1.0f, 0.0f});
}

void SceneRenderer::shadows(Vec3 center, float radius, const std::function<void()>& drawThings) {
    if (shadowMap_.size == 0) {
        return;
    }
    // Moves in whole shadow pixels, so edges do not crawl when the camera moves.
    const Vec3 sun = environment_.sunDirection;
    const Vec3 side = normalize(cross({0.0f, 1.0f, 0.0f}, sun), {1.0f, 0.0f, 0.0f});
    const Vec3 top = cross(sun, side);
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
    shadowMatrix_ = Mat4::translation({0.5f, 0.5f, 0.5f}) * Mat4::scaling({0.5f, 0.5f, 0.5f}) * view;

    GLint before = 0;
    GLint port[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &before);
    glGetIntegerv(GL_VIEWPORT, port);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMap_.buffer);
    glViewport(0, 0, shadowMap_.size, shadowMap_.size);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.6f, 3.0f);
    solidDepthProgram_.use();
    solidDepthProgram_.set("uShadowView", view);
    depthProgram_.use();
    depthProgram_.set("uShadowView", view);
    depthProgram_.set("uLeaves", kLeafUnit);
    bind(kLeafUnit, leaves_);
    drawingShadows_ = true;
    drawThings();
    drawingShadows_ = false;
    haveShadows_ = true;
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(before));
    glViewport(port[0], port[1], port[2], port[3]);
}

void SceneRenderer::startPicture() {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClearColor(environment_.skyLow.x, environment_.skyLow.y, environment_.skyLow.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    bind(kNoiseUnit, noise_);
    bind(kLeafUnit, leaves_);
    bind(kShadowUnit, shadowMap_.depth);
}

bool SceneRenderer::sees(Vec3 center, float radius) const {
    if (drawingShadows_) {
        const Vec3 to = center - shadowCenter_;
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
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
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
    waterMesh_.draw();
}

void SceneRenderer::mirror(bool on, float height) {
    mirror_ = on;
    mirrorHeight_ = height;
    glFrontFace(on ? GL_CW : GL_CCW);
}

Mat4 SceneRenderer::mirrored(const Mat4& model) const {
    return mirror_ ? Mat4::translation({0.0f, 2.0f * mirrorHeight_, 0.0f}) *
                         Mat4::scaling({1.0f, -1.0f, 1.0f}) * model
                   : model;
}

void SceneRenderer::useSurface(const Mat4& model, float opacity, bool holes) const {
    const ShaderProgram& program = holes || mirror_ ? surfaceProgram_ : solidProgram_;
    useCamera(program);
    useLight(program);
    program.set("uModel", model);
    program.set("uTop", environment_.skyTop);
    program.set("uTime", seconds_);
    program.set("uOpacity", opacity);
    program.set("uTopmost", mirror_ ? mirrorHeight_ : 1.0e6f);
    program.set("uNoise", kNoiseUnit);
    program.set("uLeaves", kLeafUnit);
}

void SceneRenderer::mesh(const Mesh& mesh, const Mat4& place, float outlineWidth) {
    if (drawingShadows_) {
        const ShaderProgram& program = mesh.hasLeaves() ? depthProgram_ : solidDepthProgram_;
        program.use();
        program.set("uModel", place);
        mesh.draw();
        return;
    }
    const Mat4 model = mirrored(place);
    glEnable(GL_CULL_FACE);
    if (outlineWidth > 0.0f && !mirror_) {
        useCamera(outlineProgram_);
        outlineProgram_.set("uModel", model);
        outlineProgram_.set("uWidth", outlineWidth);
        outlineProgram_.set("uFixed", 0.0f);
        glCullFace(GL_FRONT);
        // Pushed back a little, so lines show around shapes but not between joined blocks.
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(2.0f, 12.0f);
        mesh.draw();
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    useSurface(model, 1.0f, mesh.hasLeaves());
    glCullFace(GL_BACK);
    mesh.draw();
    glDisable(GL_CULL_FACE);
}

void SceneRenderer::clearMesh(const Mesh& mesh, const Mat4& model, float opacity, bool solid) {
    useSurface(model, opacity, mesh.hasLeaves());
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDepthMask(solid ? GL_TRUE : GL_FALSE);
    mesh.draw();
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
}

void SceneRenderer::halo(const Mesh& mesh, const Mat4& place, Vec3 color, float width) {
    if (drawingShadows_) {
        return;
    }
    useCamera(outlineProgram_);
    outlineProgram_.set("uModel", mirrored(place));
    outlineProgram_.set("uFixed", 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    constexpr int kLayers = 5;
    for (int i = 1; i <= kLayers; ++i) {
        const float t = static_cast<float>(i) / kLayers;
        outlineProgram_.set("uWidth", width * t);
        outlineProgram_.set("uHalo", color * (0.16f * (1.15f - t)));
        mesh.draw();
    }
    glDisable(GL_CULL_FACE);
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
    glDisable(GL_CULL_FACE);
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
