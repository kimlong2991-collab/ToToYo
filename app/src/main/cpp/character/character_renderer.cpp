#include "character/character_renderer.h"

#include <string>

namespace totoyo::character {
namespace {

// Three rows for each bone: a matrix without its last row, which is always 0 0 0 1.
constexpr char kSkinCode[] = R"(#version 300 es
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aColor;
layout(location = 4) in uvec4 aBone;
layout(location = 5) in vec4 aWeight;
uniform vec4 uBones[114];
mat3x4 skin() {
    mat3x4 m = mat3x4(0.0);
    for (int i = 0; i < 4; ++i) {
        if (aWeight[i] > 0.0) {
            int b = int(aBone[i]) * 3;
            m += mat3x4(uBones[b], uBones[b + 1], uBones[b + 2]) * aWeight[i];
        }
    }
    return m;
}
)";

constexpr char kVertex[] = R"(
uniform mat4 uViewProjection;
out vec3 vWorld;
out vec3 vLocal;
out vec3 vNormal;
out vec3 vTangent;
out vec4 vColor;
out vec2 vUv;
flat out int vKind;
void main() {
    mat3x4 m = skin();
    vWorld = vec4(aPosition, 1.0) * m;
    vNormal = vec4(aNormal.xyz / 127.0, 0.0) * m;
    vTangent = vec4(aColor.rgb * 2.0 - 1.0, 0.0) * m;
    vLocal = aPosition;
    vColor = aColor;
    vUv = aUv;
    vKind = int(aNormal.w + 0.5);
    gl_Position = uViewProjection * vec4(vWorld, 1.0);
}
)";

constexpr char kDepthVertex[] = R"(
uniform mat4 uShadowView;
void main() { gl_Position = uShadowView * vec4(vec4(aPosition, 1.0) * skin(), 1.0); }
)";
constexpr char kDepthFragment[] = "#version 300 es\nprecision mediump float;\nvoid main() {}\n";

constexpr char kInputs[] = R"(
in vec3 vWorld;
in vec3 vLocal;
in vec3 vNormal;
in vec3 vTangent;
in vec4 vColor;
in vec2 vUv;
flat in int vKind;
uniform vec3 uEye;
uniform vec3 uTop;
uniform vec3 uAura;
uniform float uTime;
uniform sampler2D uNoise;
out vec4 fragColor;
vec3 glowingEdge(vec3 color, vec3 n, vec3 v) {
    // Light of an energy that flows upwards around the body.
    float edge = pow(1.0 - max(dot(n, v), 0.0), 2.2);
    float flow = 0.55 + 0.45 * sin(vWorld.y * 11.0 - uTime * 4.0 + sin(vWorld.x * 9.0 + uTime) * 1.5);
    return color + uAura * edge * flow;
}
)";

// Skin, clothes and metal.
constexpr char kSolidFragment[] = R"(
uniform sampler2D uFace1;
uniform sampler2D uFace2;
uniform sampler2D uIris;
uniform sampler2D uThreads;
uniform vec3 uHair;
uniform vec3 uThread;
uniform vec3 uIrisColor;
uniform vec3 uLips;
uniform vec3 uMark;
uniform vec4 uEyes;    // closed, look x, look y, 1 for women
uniform vec3 uMouth;   // smile, brow, open

// Everything painted on a face, in millimeters from the middle of the head.
void paintFace(inout vec3 base, inout float gloss, inout float shine, vec3 n, vec3 v, out float wet) {
    wet = 0.0;
    vec2 f = vUv * 100.0;
    if (f.x > 95.0) return;
    float side = f.x < 0.0 ? -1.0 : 1.0;
    float x = abs(f.x);
    float y = f.y;
    float woman = uEyes.w;
    // A smile lifts the corners of the mouth, and brows move by themselves.
    float mouth = 1.0 - smoothstep(9.0, 20.0, abs(y + 61.0));
    y -= mouth * (uMouth.x - 0.35) * 4.2 * smoothstep(3.0, 17.0, x);
    y += mouth * uMouth.z * 3.5 * (y < -60.5 ? 1.0 : -0.25) * (1.0 - smoothstep(8.0, 18.0, x));
    float browPart = smoothstep(8.0, 14.0, y) * (1.0 - smoothstep(28.0, 36.0, y)) * smoothstep(6.0, 14.0, x);
    y -= browPart * uMouth.y * (3.0 - 3.4 * smoothstep(16.0, 48.0, x));
    // The lid comes down: the picture of the open eye is pressed onto its lower line.
    float t = (x - 33.0) / 20.5;
    float near = 1.0 - smoothstep(1.35, 1.75, abs(t));
    float low = -5.0 + 2.0 * t + 0.5 * t * t - (woman > 0.5 ? 6.4 : 5.2) * pow(clamp(1.0 - t * t, 0.0, 1.0), 0.86) * 0.92;
    float open = 1.0 - max(uEyes.x * 0.94, woman > 0.5 ? 0.17 : 0.10);
    float d = y - low;
    if (near > 0.0 && d > 0.0 && d < 27.0) {
        const float kHigh = 18.5;
        float pressed = d < kHigh * open ? d / open : kHigh + (d - kHigh * open) * (27.0 - kHigh) / (27.0 - kHigh * open);
        y = low + mix(d, pressed, near);
    }
    vec2 at = vec2(min(x / 80.0, 0.996) * 0.5 + (woman > 0.5 ? 0.0 : 0.5), (y + 100.0) / 160.0);
    vec4 one = texture(uFace1, at);
    vec4 two = texture(uFace2, at);
    base = mix(base, base * vec3(1.0, 0.62, 0.64), one.a * 0.72);
    base *= 1.0 - two.g * vec3(0.50, 0.68, 0.66);
    shine += two.b;
    base = mix(base, uMark, two.a * 0.88);
    vec3 lips = mix(uLips, uLips * vec3(0.72, 0.52, 0.56), clamp(1.3 - one.b * 1.3, 0.0, 1.0));
    base = mix(base, lips * (1.0 - two.g * 0.62), one.b * 0.90);
    gloss = mix(gloss, 0.28, one.b);
    if (two.r > 0.01) {
        // The eye itself. The iris lies a little behind the surface.
        float radius = woman > 0.5 ? 10.2 : 8.9;
        vec2 look = vec2(uEyes.y * 3.2 - v.x * 1.1, uEyes.z * 2.2 - v.y * 0.8);
        vec2 q = vec2(f.x - side * 32.6, y + 3.4) - look;
        vec2 iris = q / radius;
        float r = length(iris);
        vec3 white = mix(vec3(0.95, 0.94, 0.95), vec3(0.66, 0.58, 0.64), smoothstep(-1.0, 8.0, y + 1.5));
        white = mix(white, vec3(0.90, 0.60, 0.58), smoothstep(0.72, 1.0, abs(t)) * 0.55);
        vec3 ball = white;
        if (r < 1.02) {
            vec3 i = texture(uIris, iris * 0.5 + 0.5).rgb;
            vec3 bright = mix(uIrisColor * 0.55, uIrisColor * 1.15 + 0.05, i.r);
            bright = mix(bright, vec3(0.045, 0.03, 0.06), i.g * 0.94);
            ball = mix(white, bright, 1.0 - smoothstep(0.95, 1.02, r));
            ball += i.b * vec3(1.0);
            ball += uIrisColor * 0.35 * smoothstep(-0.15, -0.75, iris.y) * (1.0 - smoothstep(0.7, 1.0, r));
        }
        base = mix(base, ball, two.r);
        wet = two.r;
        gloss = mix(gloss, 0.12, two.r);
    }
    vec3 brow = mix(uHair * 0.62, vec3(0.20, 0.13, 0.14), 0.45);
    base = mix(base, brow, one.g * 0.90);
    base = mix(base, vec3(0.075, 0.035, 0.045), one.r * 0.97);
}

void main() {
    vec3 n = normalize(vNormal);
    vec3 v = uEye - vWorld;
    float far = length(v);
    v /= far;
    if (dot(n, v) < 0.0 && !gl_FrontFacing) n = -n;
    vec3 base = vColor.rgb;
    float gloss = 0.78;
    float metal = 0.0;
    float shine = 0.0;
    float wet = 0.0;
    float own = 0.0;
    float detail = 1.0 - smoothstep(5.0, 22.0, far);
    bool skin = vKind == 3 || vKind == 4;
    vec3 way = abs(vNormal);
    vec2 p = way.x > way.z ? vLocal.zy : vLocal.xy;
    if (vKind == 4) {
        paintFace(base, gloss, shine, n, v, wet);
        if (abs(vUv.x) > 0.95) gloss = 0.6;
        gloss = min(gloss, 0.52);
    } else if (vKind == 3) {
        gloss = 0.55;
    } else if (vKind == 6) {
        // Crystal: dark inside, bright at the edge.
        float edge = 1.0 - abs(dot(n, v));
        base = mix(base * 0.7, base * 1.3 + 0.35, edge * edge);
        gloss = 0.08;
        own = 0.35;
    } else {
        vec4 silk = texture(uThreads, vec2(p.x * 1.9, p.y * 1.9));
        if (vKind == 0 || vKind == 7) {
            vec4 folds = texture(uNoise, p * vec2(2.4, 1.0));
            base *= 0.90 + 0.16 * folds.r;
            // Clouds woven tone in tone.
            base = mix(base, base * 1.13 + 0.022, silk.b * detail * 0.8);
            gloss = 0.66 - 0.10 * silk.b;
        } else if (vKind == 1) {
            metal = 0.85;
            gloss = 0.26 + 0.16 * texture(uNoise, p * 3.0).r;
            base *= 0.86 + 0.20 * texture(uNoise, p * vec2(3.0, 0.7)).b;
        } else {
            gloss = 0.34;
            base *= 0.82 + 0.26 * texture(uNoise, p * 2.6).r;
        }
        if (vColor.a > 0.02) {
            // Embroidery stands out from the cloth and shines like gold thread.
            vec4 art = texture(uThreads, vUv);
            float thread = art.r * smoothstep(0.0, 0.5, vColor.a);
            base = mix(base, mix(base, uThread, 0.42), art.a * vColor.a * (1.0 - art.r));
            base = mix(base, uThread * (0.80 + 0.30 * art.g), thread);
            metal = mix(metal, 0.72, thread);
            gloss = mix(gloss, 0.30, thread);
            if (detail > 0.0) {
                vec3 dx = dFdx(vWorld);
                vec3 dy = dFdy(vWorld);
                float h = art.g * 0.0022 * detail;
                vec3 a = cross(dy, n);
                vec3 b = cross(n, dx);
                float size = dot(dx, a);
                n = normalize(abs(size) * n - sign(size) * (dFdx(h) * a + dFdy(h) * b));
            }
        }
        if (uFinish > 0 && vKind != 2) {
            float glow;
            vec3 cover = finishAt(p + vLocal.zx * 0.05, glow);
            float shade = dot(base, vec3(0.3, 0.59, 0.11));
            float amount = vKind == 1 || vColor.a > 0.5 ? 0.45 : 0.88;
            base = mix(base, cover * (0.60 + 0.70 * smoothstep(0.0, 0.6, shade)), amount);
            own = max(own, glow * amount);
            metal = mix(metal, uFinishForm.y, amount * 0.7);
            gloss = mix(gloss, 0.55 - 0.32 * uFinishForm.y, amount);
        }
    }

    vec3 albedo = toLight(base);
    float facing = dot(n, uSun);
    float open = sunlight(vWorld, n);
    vec3 sunColor = toLight(uLight) * 1.9;
    vec3 skyColor = toLight(mix(uTop, uLow, 0.5));
    vec3 around = toLight(uShadow) * (1.05 + 0.65 * n.y) + skyColor * 0.10 * max(n.y, 0.0) + sunColor * vec3(0.060, 0.052, 0.036) * (1.0 - n.y) * 0.8;
    float nv = max(dot(n, v), 0.0);
    vec3 color;
    if (skin) {
        // Drawn light: a wide soft step from light to shade, rosy where they meet.
        float step1 = smoothstep(-0.55, 0.62, facing) * mix(0.55, 1.0, open);
        vec3 tone = mix(vec3(0.60, 0.39, 0.38), vec3(1.0), step1);
        tone += vec3(0.16, 0.025, 0.02) * step1 * (1.0 - step1) * 4.0 * 0.5;
        color = albedo * (sunColor * tone * 0.50 + around * vec3(1.02, 0.92, 0.92) * 0.70);
        // A lamp beside the camera, as for a portrait.
        color += albedo * sunColor * 0.09 * nv;
        color += albedo * vec3(1.0, 0.55, 0.50) * pow(1.0 - nv, 3.0) * 0.14;
    } else {
        float wrap = vKind == 1 ? 0.0 : 0.22;
        float sun = max((facing + wrap) / (1.0 + wrap), 0.0) * open;
        color = albedo * (1.0 - metal * 0.70) * (sunColor * sun + around);
        // Silk lights up at a flat angle.
        color += albedo * (sunColor * 0.18 * open + skyColor * 0.35) * pow(1.0 - nv, 3.0) * (1.0 - metal);
    }
    vec3 h = normalize(uSun + v);
    float nh = max(dot(n, h), 0.0);
    float power = exp2(9.5 * (1.0 - gloss) + 1.0);
    vec3 mirror = mix(vec3(0.04), albedo, metal);
    vec3 fresnel = mirror + (max(vec3(1.0 - gloss), mirror) - mirror) * pow(1.0 - nv, 5.0);
    color += sunColor * mix(0.35, 1.0, open) * mirror * pow(nh, power) * (power + 8.0) * 0.040 * smoothstep(-0.05, 0.25, facing);
    if (gloss < 0.58) {
        vec3 r = reflect(-v, n);
        float up = smoothstep(-0.25 - gloss, 0.25 + gloss, r.y);
        vec3 seen = mix(toLight(uShadow) * 0.55, toLight(mix(uLow, uTop, clamp(r.y, 0.0, 1.0))) * 1.25, up);
        color += seen * fresnel * (1.0 - gloss * 0.8) * (skin ? 0.30 : 1.0);
    }
    color += shine * (skin ? vec3(0.42, 0.36, 0.35) : vec3(0.0)) * 0.36;
    if (wet > 0.0) color = mix(color, albedo * (sunColor * 0.62 + around), wet * 0.85);
    vec3 shown = mix(film(color), base, own);
    fragColor = vec4(fogged(glowingEdge(shown, n, v), far), 1.0);
}
)";

constexpr char kHairFragment[] = R"(
uniform sampler2D uStrands;
uniform vec3 uHair;
uniform vec3 uTips;
void main() {
    // A minus says that this part is solid, for the hair close to the head.
    vec3 card = texture(uStrands, vec2(vUv.x, 1.0 - abs(vUv.y))).rgb;
    float cover = vUv.y < 0.0 ? 1.0 : card.g;
    if (cover < 0.20) discard;
    // With smooth edges the picture mixes hair and what is behind it.
    float solid = clamp((cover - 0.42) / max(fwidth(cover), 0.02) + 0.5, 0.0, 1.0);
    if (solid <= 0.02) discard;
    vec3 n = normalize(vNormal);
    vec3 v = uEye - vWorld;
    float far = length(v);
    v /= far;
    if (!gl_FrontFacing) n = -n;
    vec3 t = normalize(vTangent);
    float tip = vColor.a;
    vec3 base = mix(uHair, uTips, smoothstep(0.15, 0.95, tip));
    base *= mix(0.50, 1.24, card.r);
    vec3 albedo = toLight(base);
    float open = 0.40 + 0.60 * sunlight(vWorld, n);
    vec3 sunColor = toLight(uLight) * 1.9;
    vec3 around = toLight(uShadow) * (1.10 + 0.55 * n.y) + toLight(mix(uTop, uLow, 0.5)) * 0.12;
    float facing = dot(n, uSun);
    vec3 color = albedo * (sunColor * 0.66 * smoothstep(-0.45, 1.0, facing) * open + around * 0.85);
    // Two bands of light across the strands: a white one and one in the color of the hair.
    vec3 h = normalize(uSun + v * 1.0 + vec3(0.0, 0.35, 0.0));
    float shift = card.b - 0.5;
    float th1 = dot(normalize(t + n * (0.12 + shift * 0.32)), h);
    float th2 = dot(normalize(t + n * (-0.16 + shift * 0.42)), h);
    float one = pow(max(1.0 - th1 * th1, 0.0), 110.0);
    float two = pow(max(1.0 - th2 * th2, 0.0), 26.0);
    float lit = open * smoothstep(-0.35, 0.45, facing);
    color += (sunColor * lit + around * 0.6) * (vec3(0.075) * one + (albedo * 1.0 + 0.012) * two * 0.45) * (0.45 + card.r);
    float nv = max(dot(n, v), 0.0);
    color += (albedo + 0.010) * toLight(mix(uTop, uLow, 0.4)) * pow(1.0 - nv, 3.0) * 0.55;
    fragColor = vec4(fogged(glowingEdge(film(color), n, v), far), solid);
}
)";

// For phones with little power: the same colors with one soft light.
constexpr char kSimpleFragment[] = R"(
uniform sampler2D uStrands;
uniform sampler2D uFace1;
uniform sampler2D uFace2;
uniform sampler2D uThreads;
uniform vec3 uHair;
uniform vec3 uTips;
uniform vec3 uThread;
uniform vec3 uIrisColor;
uniform vec3 uLips;
uniform vec4 uEyes;
void main() {
    vec3 base = vColor.rgb;
    if (vKind == 5) {
        vec2 card = texture(uStrands, vec2(vUv.x, 1.0 - abs(vUv.y))).rg;
        if (vUv.y >= 0.0 && card.g < 0.38) discard;
        base = mix(uHair, uTips, smoothstep(0.15, 0.95, vColor.a)) * mix(0.55, 1.25, card.r);
    } else if (vKind == 4 && abs(vUv.x) < 0.95) {
        vec2 f = vec2(abs(vUv.x), vUv.y) * 100.0;
        vec2 at = vec2(min(f.x / 80.0, 0.996) * 0.5 + (uEyes.w > 0.5 ? 0.0 : 0.5), (f.y + 100.0) / 160.0);
        vec4 one = texture(uFace1, at);
        vec4 two = texture(uFace2, at);
        base *= 1.0 - one.a * vec3(0.0, 0.26, 0.24) - two.g * vec3(0.35, 0.5, 0.5);
        base = mix(base, uLips, one.b * 0.85);
        float r = length(vec2(f.x - 32.6, f.y + 3.4)) / 9.6;
        base = mix(base, r < 0.42 ? vec3(0.04) : r < 1.0 ? uIrisColor : vec3(0.92), two.r * (1.0 - step(0.6, uEyes.x)));
        base = mix(base, vec3(0.10, 0.05, 0.06), max(one.r, one.g * 0.8));
    } else if (vColor.a > 0.02) {
        base = mix(base, uThread, texture(uThreads, vUv).r * smoothstep(0.0, 0.5, vColor.a));
    }
    if (uFinish > 0 && (vKind == 0 || vKind == 7)) {
        float glow;
        base = mix(base, finishAt(vLocal.xy, glow), 0.85);
    }
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    float light = 0.5 + 0.5 * dot(n, uSun);
    vec3 color = toLight(base) * (toLight(uLight) * 1.9 * light * light * sunlight(vWorld, n) + toLight(uShadow) * 1.1) * (vKind == 3 || vKind == 4 ? 0.62 : 0.85);
    fragColor = vec4(fogged(film(color) + uAura * 0.3 * (1.0 - light), length(uEye - vWorld)), 1.0);
}
)";

}  // namespace

bool CharacterRenderer::create(const char* light, const char* finish) {
    const std::string head = "#version 300 es\nprecision highp float;\n";
    const std::string vertex = std::string(kSkinCode) + kVertex;
    return solid_.create(vertex.c_str(), (head + light + kInputs + finish + kSolidFragment).c_str()) &&
           hair_.create(vertex.c_str(), (head + light + kInputs + kHairFragment).c_str()) &&
           simple_.create(vertex.c_str(), (head + light + kInputs + finish + kSimpleFragment).c_str()) &&
           depth_.create((std::string(kSkinCode) + kDepthVertex).c_str(), kDepthFragment);
}

void CharacterRenderer::destroy() {
    for (ShaderProgram* program : {&solid_, &hair_, &simple_, &depth_}) {
        program->destroy();
    }
}

void CharacterRenderer::sendBones(const ShaderProgram& program, const std::array<Mat4, kBoneCount>& bones) {
    std::array<float, kBoneCount * 12> rows;
    for (std::size_t i = 0; i < kBoneCount; ++i) {
        const auto& m = bones[i].m;
        for (std::size_t r = 0; r < 3; ++r) {
            float* row = &rows[i * 12 + r * 4];
            row[0] = m[r];
            row[1] = m[4 + r];
            row[2] = m[8 + r];
            row[3] = m[12 + r];
        }
    }
    program.setVectors("uBones", rows.data(), static_cast<int>(kBoneCount) * 3);
}

void CharacterRenderer::draw(const SkinnedMesh& mesh, const std::array<Mat4, kBoneCount>& bones, const CharacterLook& look,
                             const Setup& setup, float seconds, bool simple) {
    static_assert(kBoneCount * 3 == 114, "the shader has a list of this size");
    const auto prepare = [&](const ShaderProgram& program, std::size_t which) {
        program.use();
        if (sent_[which] != picture_) {
            sent_[which] = picture_;
            setup(program);
            program.set("uTime", seconds);
            program.set("uFace1", Textures::kFace1Unit);
            program.set("uFace2", Textures::kFace2Unit);
            program.set("uIris", Textures::kIrisUnit);
            program.set("uThreads", Textures::kClothUnit);
            program.set("uStrands", Textures::kHairUnit);
        }
        sendBones(program, bones);
        program.set("uHair", look.hair);
        program.set("uTips", look.tips);
        program.set("uThread", look.thread);
        program.set("uAura", look.aura);
    };
    const auto faceAndFinish = [&](const ShaderProgram& program) {
        program.set("uIrisColor", look.iris);
        program.set("uLips", look.lips);
        program.set("uMark", look.mark);
        program.set("uEyes", look.face.blink, look.face.lookX, look.face.lookY, look.woman ? 1.0f : 0.0f);
        program.set("uMouth", Vec3{look.face.smile, look.face.brow, look.face.open});
        const Finish* finish = look.finish;
        program.set("uFinish", finish != nullptr ? static_cast<int>(finish->pattern) : 0);
        if (finish != nullptr) {
            program.set("uFinishDark", finish->dark.toVec3());
            program.set("uFinishMain", finish->main.toVec3());
            program.set("uFinishLight", finish->light.toVec3());
            program.set("uFinishForm", finish->size, finish->metal);
        }
    };
    if (simple) {
        prepare(simple_, 2);
        faceAndFinish(simple_);
        mesh.draw(2);
        return;
    }
    prepare(solid_, 0);
    faceAndFinish(solid_);
    mesh.draw(0);
    prepare(hair_, 1);
    glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    mesh.draw(1);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
}

void CharacterRenderer::drawShadow(const SkinnedMesh& mesh, const std::array<Mat4, kBoneCount>& bones, const Mat4& shadowView) {
    depth_.use();
    depth_.set("uShadowView", shadowView);
    sendBones(depth_, bones);
    mesh.draw(2);
}

}  // namespace totoyo::character
