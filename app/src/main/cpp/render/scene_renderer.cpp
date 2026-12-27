#include "render/scene_renderer.h"

#include <cmath>

namespace totoyo {
namespace {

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
out vec4 fragColor;
float hash(vec2 p) {
    p = fract(p * vec2(0.1031, 0.1030));
    p += dot(p, p.yx + 33.33);
    return fract((p.x + p.y) * p.x);
}
float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float puffs(vec2 p) {
    return noise(p) * 0.55 + noise(p * 2.1) * 0.28 + noise(p * 4.3) * 0.17;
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
        color = mix(uLow, uTop, pow(up, 0.55));
        vec2 p = d.xz / (up + 0.22) * 1.35 + vec2(uTime * 0.006, 0.0);
        float here = puffs(p);
        float lit = here - puffs(p + uSun.xz * 0.16);
        float cover = smoothstep(0.54, 0.60, here) * smoothstep(0.02, 0.16, d.y);
        vec3 cloud = mix(uCloud * vec3(0.74, 0.84, 0.97), uCloud, smoothstep(-0.02, 0.03, lit));
        color = mix(color, cloud, cover * 0.95);
        color += vec3(1.0, 0.93, 0.75) * (smoothstep(0.9985, 0.9990, sun) + pow(sun, 90.0) * 0.5);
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

constexpr char kWaterFragment[] = R"(#version 300 es
precision highp float;
in vec3 vWorld;
uniform vec3 uEye;
uniform vec3 uDeep;
uniform vec3 uShine;
uniform vec3 uLow;
uniform float uTime;
out vec4 fragColor;
float wave(vec2 p) {
    return sin(p.x * 0.9 + uTime * 0.7 + sin(p.y * 0.55 + uTime * 0.4) * 1.7) *
           sin(p.y * 1.5 - uTime * 0.5 + sin(p.x * 0.35) * 1.9);
}
void main() {
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
    float facing = toEye.y / far;
    vec3 color = mix(mix(uDeep, uLow, 0.72), uDeep, smoothstep(0.0, 0.32, facing));
    float ripple = wave(vWorld.xz * 0.55) * 0.6 + wave(vWorld.zx * 1.23 + 4.0) * 0.4;
    float detail = 1.0 - smoothstep(18.0, 130.0, far);
    color += uShine * smoothstep(0.42, 0.50, ripple) * 0.30 * detail;
    color -= uShine * smoothstep(0.35, 0.60, -ripple) * 0.07 * detail;
    color = mix(color, uLow, smoothstep(120.0, 1400.0, far));
    fragColor = vec4(color, 1.0);
}
)";

constexpr char kToonVertex[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aNormal;
layout(location = 3) in vec4 aColor;
uniform mat4 uViewProjection;
uniform mat4 uModel;
out vec3 vWorld;
out vec3 vNormal;
out vec4 vColor;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(uModel) * aNormal.xyz;
    vColor = aColor;
    gl_Position = uViewProjection * world;
}
)";

constexpr char kToonFragment[] = R"(#version 300 es
precision highp float;
in vec3 vWorld;
in vec3 vNormal;
in vec4 vColor;
uniform vec3 uEye;
uniform vec3 uSun;
uniform vec3 uLight;
uniform vec3 uShadow;
uniform vec3 uLow;
uniform vec2 uFog;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    vec3 toEye = uEye - vWorld;
    float far = length(toEye);
    float sun = dot(n, uSun);
    vec3 tone = mix(uShadow, uLight, smoothstep(-0.02, 0.06, sun));
    tone += uLight * smoothstep(0.62, 0.68, sun) * 0.10;
    tone *= 0.93 + 0.07 * n.y;
    float rim = 1.0 - max(dot(n, toEye / far), 0.0);
    vec3 color = vColor.rgb * tone;
    color += uLight * smoothstep(0.72, 0.80, rim) * smoothstep(-0.2, 0.4, sun) * 0.10;
    color = mix(color, vColor.rgb, vColor.a);
    color = mix(color, uLow, smoothstep(uFog.x, uFog.y, far) * 0.85);
    fragColor = vec4(color, 1.0);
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
    vec3 ink = vColor.rgb * 0.22 + vec3(0.02, 0.02, 0.06);
    fragColor = vec4(mix(ink, uHalo, uFixed), 1.0);
}
)";

constexpr char kShadowVertex[] = R"(#version 300 es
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

constexpr char kShadowFragment[] = R"(#version 300 es
precision highp float;
in vec2 vPlace;
out vec4 fragColor;
void main() {
    float strength = (1.0 - smoothstep(0.55, 1.0, length(vPlace))) * 0.42;
    fragColor = vec4(0.03, 0.04, 0.16, strength);
}
)";

}  // namespace

bool SceneRenderer::create() {
    if (!skyProgram_.create(kSkyVertex, kSkyFragment) ||
        !waterProgram_.create(kWaterVertex, kWaterFragment) ||
        !toonProgram_.create(kToonVertex, kToonFragment) ||
        !outlineProgram_.create(kOutlineVertex, kOutlineFragment) ||
        !shadowProgram_.create(kShadowVertex, kShadowFragment)) {
        return false;
    }
    glGenVertexArrays(1, &emptyArray_);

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
    for (ShaderProgram* program :
         {&skyProgram_, &waterProgram_, &toonProgram_, &outlineProgram_, &shadowProgram_}) {
        program->destroy();
    }
    glDeleteVertexArrays(1, &emptyArray_);
    emptyArray_ = 0;
    waterMesh_.destroy();
}

void SceneRenderer::begin(const Camera& camera, const Environment& environment, float aspect,
                          float seconds) {
    camera_ = camera;
    environment_ = environment;
    environment_.sunDirection = normalize(environment.sunDirection);
    aspect_ = aspect;
    seconds_ = seconds;

    const float radians = camera.verticalDegrees * 3.14159265f / 180.0f;
    tanY_ = std::tan(radians * 0.5f);
    forward_ = normalize(camera.target - camera.eye);
    right_ = normalize(cross(forward_, {0.0f, 1.0f, 0.0f}), {1.0f, 0.0f, 0.0f});
    up_ = cross(right_, forward_);
    viewProjection_ = Mat4::translation({camera.shiftX, camera.shiftY, 0.0f}) *
                      Mat4::perspective(radians, aspect, 0.25f, 3000.0f) *
                      Mat4::lookAt(camera.eye, camera.target, {0.0f, 1.0f, 0.0f});
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
}

bool SceneRenderer::sees(Vec3 center, float radius) const {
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

void SceneRenderer::useCamera(const ShaderProgram& program) const {
    program.use();
    program.set("uViewProjection", viewProjection_);
    program.set("uEye", camera_.eye);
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
    skyProgram_.set("uPicture", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, skyTexture);
    glDepthMask(GL_FALSE);
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
}

void SceneRenderer::water(float height) {
    useCamera(waterProgram_);
    waterProgram_.set("uHeight", height);
    waterProgram_.set("uDeep", environment_.waterDeep);
    waterProgram_.set("uShine", environment_.waterShine);
    waterProgram_.set("uLow", environment_.skyLow);
    waterProgram_.set("uTime", seconds_);
    waterMesh_.draw();
}

void SceneRenderer::mesh(const Mesh& mesh, const Mat4& model, float outlineWidth) {
    glEnable(GL_CULL_FACE);
    if (outlineWidth > 0.0f) {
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
    useCamera(toonProgram_);
    toonProgram_.set("uModel", model);
    toonProgram_.set("uSun", environment_.sunDirection);
    toonProgram_.set("uLight", environment_.light);
    toonProgram_.set("uShadow", environment_.shadow);
    toonProgram_.set("uLow", environment_.skyLow);
    toonProgram_.set("uFog", environment_.fogStart, environment_.fogEnd);
    glCullFace(GL_BACK);
    mesh.draw();
    glDisable(GL_CULL_FACE);
}

void SceneRenderer::halo(const Mesh& mesh, const Mat4& model, Vec3 color, float width) {
    useCamera(outlineProgram_);
    outlineProgram_.set("uModel", model);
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
    useCamera(shadowProgram_);
    shadowProgram_.set("uCenter", center);
    shadowProgram_.set("uNormal", normal);
    shadowProgram_.set("uRadius", radius);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

}  // namespace totoyo
