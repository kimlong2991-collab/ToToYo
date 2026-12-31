#include "character/gltf_character.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "render/textures.h"
namespace totoyo::character {
namespace {

constexpr int kBoneUnit = 0;
constexpr int kColorUnit = 13;
constexpr int kNormalUnit = 14;
constexpr int kMetalUnit = 15;
constexpr int kGlowUnit = 6;  // the grass uses it too, and binds its own picture again

// In the order of Bone. Empty: nothing in a file moves with it.
constexpr const char* kBoneNames[kBoneCount] = {
    "hips", "chest", "head", "upperArmLeft", "upperArmRight", "forearmLeft", "forearmRight", "thighLeft", "thighRight", "shinLeft", "shinRight", "footLeft", "footRight",
    "hair0", "hair1", "hair2", "hair3", "tail0", "tail1", "tail2", "tail3", "lockLeft0", "lockLeft1", "lockRight0", "lockRight1", "ribbon0", "ribbon1", "ribbon2",
    "skirtFrontLeft0", "skirtFrontRight0", "skirtBackLeft0", "skirtBackRight0", "skirtFrontLeft1", "skirtFrontRight1", "skirtBackLeft1", "skirtBackRight1", "sleeveLeft", "sleeveRight"};

// Bones lie in a picture with three pixels for each one, so there is no small limit.
// Models with few bones get them as plain numbers, exactly like the built-in characters. That works on every phone.
constexpr std::size_t kMostPlain = 38;
constexpr char kVertexHead[] = R"(#version 300 es
#define PLAIN %
precision highp float;
precision highp int;
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aTangent;
layout(location = 3) in vec2 aUv;
layout(location = 4) in uvec4 aBone;
layout(location = 5) in vec4 aWeight;
#if PLAIN
uniform vec4 uRows[114];
#else
uniform highp sampler2D uBones;
#endif
mat3x4 skin() {
    mat3x4 m = mat3x4(0.0);
    for (int i = 0; i < 4; ++i) {
        int b = int(aBone[i]) * 3;
#if PLAIN
        m += mat3x4(uRows[b], uRows[b + 1], uRows[b + 2]) * aWeight[i];
#else
        m += mat3x4(texelFetch(uBones, ivec2(b, 0), 0), texelFetch(uBones, ivec2(b + 1, 0), 0), texelFetch(uBones, ivec2(b + 2, 0), 0)) * aWeight[i];
#endif
    }
    return m;
}
)";
constexpr char kVertexMain[] = R"(
uniform mat4 uViewProjection;
out vec3 vWorld;
out vec3 vNormal;
out vec4 vTangent;
out vec2 vUv;
out float vCloth;
out float vTip;
uniform float uTall;  // where the hair begins and how long it is
uniform float uLong;
uniform int uBareHead;  // the bone of a head without any clothes, or -1
void main() {
    vCloth = 1.0;
    vTip = (uTall - aPosition.y) / uLong;
    for (int i = 0; i < 4; ++i) {
        if (int(aBone[i]) == uBareHead) vCloth -= aWeight[i];
    }
    mat3x4 m = skin();
    vWorld = vec4(aPosition, 1.0) * m;
    vNormal = vec4(aNormal, 0.0) * m;
    vTangent = vec4(vec4(aTangent.xyz, 0.0) * m, aTangent.w);
    vUv = aUv;
    gl_Position = uViewProjection * vec4(vWorld, 1.0);
}
)";
constexpr char kDepthMain[] = R"(
uniform mat4 uShadowView;
void main() { gl_Position = uShadowView * vec4(vec4(aPosition, 1.0) * skin(), 1.0); }
)";
constexpr char kDepthFragment[] = "#version 300 es\nprecision mediump float;\nvoid main() {}\n";

constexpr char kFragment[] = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUv;
in float vCloth;
in float vTip;
uniform vec3 uEye;
uniform vec3 uTop;
uniform sampler2D uColorPicture;
uniform sampler2D uNormalPicture;
uniform sampler2D uMetalPicture;
uniform sampler2D uGlowPicture;
uniform sampler2D uNoise;
uniform vec3 uAura;
uniform float uTime;
uniform vec4 uColor;
uniform vec3 uGlow;
uniform float uLift;  // more light of the sky in the shade, for buildings
uniform vec4 uForm;    // metal, rough, cutoff, 1 with a normal picture
uniform vec4 uHair;    // another color for hair, w: how much
uniform vec3 uHairTips;
uniform float uDetail; // 1 where the hero stands close and the phone is fast
out vec4 fragColor;
)";
constexpr char kFragmentMain[] = R"(
void main() {
    vec4 base = texture(uColorPicture, vUv, -0.8 * uDetail) * uColor;
    if (base.a < uForm.z) discard;
    if (uHair.w > 0.0) {
        // The alpha of the picture tells hair from skin, gold and cloth.
        float strand = dot(base.rgb, vec3(0.3, 0.59, 0.11));
        vec3 dyed = mix(uHair.rgb, uHairTips, smoothstep(0.30, 1.0, vTip)) * (0.42 + 5.2 * strand);
        base.rgb = mix(base.rgb, min(dyed, vec3(1.0)), uHair.w * (1.0 - smoothstep(0.30, 0.70, base.a)));
    }
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    float close = uDetail * (1.0 - smoothstep(4.5, 9.0, length(uEye - vWorld)));
    if (close > 0.0) {
        // Fine lines of the picture get crisp, and the light sees them as real relief.
        vec3 wide = texture(uColorPicture, vUv, 2.2).rgb * uColor.rgb;
        vec3 fine = clamp(base.rgb - wide, vec3(-0.22), vec3(0.22));
        base.rgb = max(base.rgb + fine * 0.42 * close, vec3(0.0));
        float height = dot(fine, vec3(0.3, 0.59, 0.11)) * 0.0048 * close;
        vec3 px = dFdx(vWorld);
        vec3 py = dFdy(vWorld);
        vec3 a = cross(py, n);
        vec3 b = cross(n, px);
        float size = dot(px, a);
        vec3 push = sign(size) * (dFdx(height) * a + dFdy(height) * b);
        n = normalize(max(abs(size), 1e-9) * n - push);
    }
    if (uForm.w > 0.5) {
        vec3 t = normalize(vTangent.xyz - n * dot(n, vTangent.xyz) + vec3(1e-5));
        vec3 bump = texture(uNormalPicture, vUv).xyz * 2.0 - 1.0;
        n = normalize(t * bump.x + cross(n, t) * vTangent.w * bump.y + n * max(bump.z, 0.1));
    }
    vec4 form = texture(uMetalPicture, vUv);
    float metal = uForm.x * form.b;
    float rough = clamp(uForm.y * form.g, 0.06, 1.0);
    vec3 glow = texture(uGlowPicture, vUv).rgb * uGlow;
    if (uFinish > 0) {
        // The finish goes on the clothes. Skin keeps its color, and flames burn in the light of the finish.
        float shine;
        vec3 cover = finishAt(vWorld.xy * 0.5 + vUv * 3.0, shine);
        float lum = dot(base.rgb, vec3(0.3, 0.59, 0.11));
        float skin = smoothstep(0.42, 0.52, base.r) * smoothstep(0.24, 0.32, base.b) * smoothstep(0.02, 0.08, base.r - base.b);
        float flame = 0.9 * smoothstep(0.1, 0.4, max(glow.r, glow.g));
        float amount = 0.80 * (1.0 - skin) * (1.0 - flame) * smoothstep(0.45, 0.75, vCloth);
        base.rgb = mix(base.rgb, uFinishLight * (0.35 + 1.1 * lum), flame);
        glow = mix(glow, uFinishLight * max(glow.r, glow.g), flame);
        base.rgb = mix(base.rgb, cover * (0.45 + 1.3 * lum), amount);
        glow += cover * shine * amount;
        metal = mix(metal, uFinishForm.y, amount * 0.7);
        rough = mix(rough, 0.45, amount);
    }
    vec3 v = uEye - vWorld;
    float far = length(v);
    v /= far;
    // Fire is never still.
    glow *= 0.72 + 0.42 * texture(uNoise, vec2(vUv.x * 3.0 + vWorld.x, vWorld.y * 1.3 - uTime * 0.75)).r + 0.10 * sin(uTime * 7.0 + vWorld.y * 9.0);
    glow += uAura * pow(1.0 - max(dot(n, v), 0.0), 2.2) * (0.55 + 0.45 * sin(vWorld.y * 11.0 - uTime * 4.0));
    vec3 albedo = toLight(base.rgb);
    float facing = dot(n, uSun);
    float open = sunlight(vWorld, n);
    vec3 sunColor = toLight(uLight) * 1.9;
    vec3 skyColor = toLight(mix(uTop, uLow, 0.5));
    vec3 around = toLight(uShadow) * (1.05 + 0.65 * n.y) + skyColor * 0.10 * max(n.y, 0.0) + sunColor * vec3(0.060, 0.052, 0.036) * (1.0 - n.y) * 0.8 + skyColor * uLift;
    vec3 color = albedo * (1.0 - metal * 0.72) * (sunColor * smoothstep(-0.25, 1.0, facing) * open + around);
    vec3 h = normalize(uSun + v);
    float nv = max(dot(n, v), 0.0);
    // The usual model of tiny mirrors (GGX).
    float a = rough * rough;
    float nh = max(dot(n, h), 0.0);
    float d = nh * nh * (a * a - 1.0) + 1.0;
    float spread = a * a / (3.14159265 * d * d);
    float hide = 0.25 / max(mix(nv, 1.0, a * 0.5) * mix(max(facing, 0.0), 1.0, a * 0.5), 0.05);
    vec3 mirror = mix(vec3(0.04), albedo, metal);
    vec3 fresnel = mirror + (1.0 - mirror) * pow(1.0 - max(dot(h, v), 0.0), 5.0);
    color += sunColor * open * max(facing, 0.0) * min(spread * hide, 12.0) * fresnel;
    vec3 r = reflect(-v, n);
    vec3 seen = mix(toLight(uShadow) * 0.55, toLight(mix(uLow, uTop, clamp(r.y, 0.0, 1.0))) * 1.25, smoothstep(-0.25 - rough, 0.25 + rough, r.y));
    color += seen * (mirror + (max(vec3(1.0 - rough), mirror) - mirror) * pow(1.0 - nv, 5.0)) * (1.0 - rough * 0.8);
    // Light from behind draws a bright line around the hero.
    float behind = max(dot(n, normalize(vec3(-uSun.x, 0.35, -uSun.z))), 0.0);
    color += (skyColor * 0.9 + sunColor * 0.25) * (0.35 + 0.65 * albedo) * pow(1.0 - nv, 3.5) * (0.25 + 0.75 * behind) * 0.75 * uDetail;
    fragColor = vec4(fogged(min(film(color * 0.62) * (1.0 - 0.45 * clamp(glow.r, 0.0, 1.0)) + glow * 0.50, vec3(1.0, 0.95, 0.90)), far), 1.0);
}
)";

// For a phone that refuses the full one: the picture, the sun and the shade.
constexpr char kSimpleMain[] = R"(
in vec3 vWorld;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUv;
uniform vec3 uEye;
uniform sampler2D uColorPicture;
uniform vec4 uColor;
uniform vec4 uForm;
out vec4 fragColor;
void main() {
    vec4 base = texture(uColorPicture, vUv) * uColor;
    if (base.a < uForm.z) discard;
    vec3 n = normalize(vNormal);
    float lit = smoothstep(-0.2, 0.8, dot(n, uSun)) * sunlight(vWorld, n);
    fragColor = vec4(fogged(base.rgb * mix(uShadow, uLight, lit), distance(uEye, vWorld)), 1.0);
}
)";

struct GpuVertex {
    Vec3 position;
    Vec3 normal;
    float tangent[4];
    float u;
    float v;
    uint8_t bone[4];
    uint8_t weight[4];
};

GLuint upload(GltfPicture picture, bool small) {
    while (small && picture.width * picture.height > 1024 * 1024 && picture.width > 1024) {
        const int w = picture.width / 2;
        const int h = picture.height / 2;
        std::vector<uint8_t> half(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w * 4; ++x) {
                const auto at = [&](int px, int py) { return picture.rgba[static_cast<std::size_t>(((py * picture.width) + px / 4) * 4 + px % 4)]; };
                const int c = x % 4;
                const int px = x / 4 * 8 + c;
                half[static_cast<std::size_t>(y * w * 4 + x)] = static_cast<uint8_t>((at(px, y * 2) + at(px + 4, y * 2) + at(px, y * 2 + 1) + at(px + 4, y * 2 + 1) + 2) / 4);
            }
        }
        picture = {w, h, std::move(half)};
    }
    GLuint texture = 0;
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture.width, picture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    sharpenAslant(GL_TEXTURE_2D, small ? 2.0f : 8.0f);
    return texture;
}

}  // namespace

int GltfCharacter::clipFor(const GltfModel& model, Action action) {
    const auto first = [&model](std::initializer_list<std::string_view> words) { return model.clip(words); };
    int clip = -1;
    switch (action) {
        case Action::kIdle: break;
        case Action::kWalk: clip = first({"walk", "run"}); break;
        case Action::kRun: clip = first({"run", "jog", "sprint", "walk"}); break;
        case Action::kSprint: clip = first({"sprint", "run", "walk"}); break;
        case Action::kJump: clip = first({"jump", "fall"}); break;
        case Action::kFall: clip = first({"fall", "jump"}); break;
        case Action::kLand: clip = first({"land"}); break;
        case Action::kCrouch: clip = first({"crouch", "sneak"}); break;
        case Action::kSlide: clip = first({"slide", "crouch"}); break;
        case Action::kProne: clip = first({"prone", "crawl", "crouch"}); break;
        case Action::kSwim: clip = first({"swim", "fall"}); break;
        case Action::kRide: clip = first({"ride", "sit", "drive"}); break;
        case Action::kAim: clip = first({"aim", "combat", "fight"}); break;
        case Action::kAttack: clip = first({"attack", "slash", "sword", "punch"}); break;
        case Action::kSwitch: clip = first({"switch", "equip", "draw"}); break;
        case Action::kReload: clip = first({"reload"}); break;
        case Action::kHit: clip = first({"hit", "damage", "hurt"}); break;
        case Action::kDeath: clip = first({"death", "die", "dead"}); break;
        case Action::kVictory: clip = first({"victory", "win", "dance", "cheer"}); break;
    }
    if (clip < 0) {
        clip = first({"idle", "stand"});
    }
    return clip >= 0 ? clip : model.clips.empty() ? -1 : 0;
}

bool GltfCharacter::load(const std::vector<uint8_t>& file, SceneRenderer& renderer, bool small, std::string* error) {
    GltfModel model;
    return loadGlb(file, &model, error) && load(std::move(model), renderer, small, error);
}

bool GltfCharacter::load(GltfModel model, SceneRenderer& renderer, bool small, std::string* error) {
    destroy();
    model_ = std::move(model);
    plain_ = model_.joints.size() <= kMostPlain;
    std::string head = kVertexHead;
    head[head.find('%')] = plain_ ? '1' : '0';
    if ((!program_.create((head + kVertexMain).c_str(), renderer.withLight((std::string(kFragment) + SceneRenderer::finishCode() + kFragmentMain).c_str()).c_str()) &&
         !program_.create((head + kVertexMain).c_str(), renderer.withLight(kSimpleMain).c_str())) ||
        !depth_.create((head + kDepthMain).c_str(), kDepthFragment)) {
        *error = "the shader does not work on this phone";
        destroy();
        return false;
    }
    // Any model gets the height of a hero.
    rigged_ = !model_.joints.empty();
    bone_.clear();
    head_ = -1;
    for (const int joint : model_.joints) {
        const std::string& name = model_.nodes[static_cast<std::size_t>(joint)].name;
        const bool sword = name == "totoyo.sword";
        sword_ = sword_ || sword;
        int bone = sword || name == "totoyo.staff" ? static_cast<int>(kBoneCount) : -1;
        for (int i = 0; i < kBoneCount && bone < 0; ++i) {
            bone = name.compare(0, 7, "totoyo.") == 0 && name.compare(7, std::string::npos, kBoneNames[i]) == 0 ? i : -1;
        }
        head_ = bone == kHead ? static_cast<int>(bone_.size()) : head_;
        bone_.push_back(bone);
        rigged_ = rigged_ && bone >= 0;
    }
    if (rigged_) {
        // Where the left arm begins, seen from the chest.
        const auto find = [this](int bone) { return static_cast<std::size_t>(std::find(bone_.begin(), bone_.end(), bone) - bone_.begin()); };
        const std::size_t chest = find(kChest);
        const std::size_t arm = find(kUpperArmLeft);
        if (chest < bone_.size() && arm < bone_.size()) {
            shoulder_ = std::fabs((model_.inverse[chest] * inverseOf(model_.inverse[arm])).transformPoint({}).x);
        }
    }
    grow_ = model_.height > 0.01f ? 1.78f / model_.height : 1.0f;
    for (GltfPicture& picture : model_.pictures) {
        pictures_.push_back(upload(std::move(picture), small));
    }
    white_ = upload({1, 1, {255, 255, 255, 255}}, false);
    glGenTextures(1, &bones_);
    for (GltfPart& from : model_.parts) {
        std::vector<GpuVertex> vertices;
        vertices.reserve(from.vertices.size());
        for (const GltfVertex& v : from.vertices) {
            GpuVertex g{};
            g.position = v.position;
            g.normal = v.normal;
            std::copy_n(v.tangent, 4, g.tangent);
            g.u = v.u;
            g.v = v.v;
            int left = 255;
            for (int k = 0; k < 4; ++k) {
                g.bone[k] = static_cast<uint8_t>(v.bone[k]);
                const int share = std::min(left, static_cast<int>(std::lround(v.weight[k] * 255.0f)));
                g.weight[k] = static_cast<uint8_t>(share);
                left -= share;
            }
            g.weight[0] = static_cast<uint8_t>(g.weight[0] + left);
            vertices.push_back(g);
        }
        Part part;
        part.count = static_cast<GLsizei>(from.indices.size());
        part.material = from.material;
        part.lod = from.lod;
        part.staff = from.staff;
        glGenVertexArrays(1, &part.array);
        glGenBuffers(2, part.buffers);
        glBindVertexArray(part.array);
        glBindBuffer(GL_ARRAY_BUFFER, part.buffers[0]);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(GpuVertex)), vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, part.buffers[1]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(from.indices.size() * sizeof(uint32_t)), from.indices.data(), GL_STATIC_DRAW);
        const auto place = [](std::size_t offset) { return reinterpret_cast<const void*>(offset); };
        constexpr GLsizei kSize = sizeof(GpuVertex);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kSize, place(offsetof(GpuVertex, position)));
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, kSize, place(offsetof(GpuVertex, normal)));
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, kSize, place(offsetof(GpuVertex, tangent)));
        glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, kSize, place(offsetof(GpuVertex, u)));
        glVertexAttribIPointer(4, 4, GL_UNSIGNED_BYTE, kSize, place(offsetof(GpuVertex, bone)));
        glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, kSize, place(offsetof(GpuVertex, weight)));
        for (GLuint i = 0; i < 6; ++i) {
            glEnableVertexAttribArray(i);
        }
        glBindVertexArray(0);
        parts_.push_back(part);
        // The shape is on the GPU now.
        from.vertices.clear();
        from.vertices.shrink_to_fit();
        from.indices.clear();
        from.indices.shrink_to_fit();
    }
    return true;
}

void GltfCharacter::destroy() {
    for (Part& part : parts_) {
        glDeleteVertexArrays(1, &part.array);
        glDeleteBuffers(2, part.buffers);
    }
    parts_.clear();
    if (!pictures_.empty()) {
        glDeleteTextures(static_cast<GLsizei>(pictures_.size()), pictures_.data());
        pictures_.clear();
    }
    if (bones_ != 0) {
        glDeleteTextures(1, &bones_);
        glDeleteTextures(1, &white_);
        program_.destroy();
        depth_.destroy();
    }
    bones_ = white_ = 0;
    model_ = {};
    rigged_ = false;
    sword_ = false;
    shoulder_ = 0.0f;
}

void GltfCharacter::draw(SceneRenderer& renderer, const Mat4& place, Action before, Action now, float since, float seconds, int lod) const {
    if (parts_.empty()) {
        return;
    }
    const auto timeOf = [&](Action action, int clip, float time) {
        if (clip < 0) {
            return 0.0f;
        }
        const float length = model_.clips[static_cast<std::size_t>(clip)].length;
        // These happen once and then stay as they are.
        const bool once = action == Action::kDeath || action == Action::kJump || action == Action::kLand || action == Action::kHit || action == Action::kAttack ||
                          action == Action::kSwitch || action == Action::kReload || action == Action::kSlide;
        return once ? std::min(time, length) : length > 0.0f ? std::fmod(seconds, length) : 0.0f;
    };
    const int first = clipFor(model_, before);
    const int second = clipFor(model_, now);
    const float share = std::clamp(since / 0.20f, 0.0f, 1.0f);
    static thread_local std::vector<Mat4> bones;
    static thread_local std::vector<float> rows;
    model_.pose(share < 1.0f ? first : second, timeOf(share < 1.0f ? before : now, share < 1.0f ? first : second, share < 1.0f ? 1.0e6f : since), share < 1.0f ? second : -1,
                timeOf(now, second, since), share * share * (3.0f - 2.0f * share), &bones);
    const Mat4 whole = renderer.turned(place * Mat4::scaling({grow_, grow_, grow_}));
    rows.resize(bones.size() * 12);
    for (std::size_t i = 0; i < bones.size(); ++i) {
        const Mat4 m = whole * bones[i];
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 4; ++c) {
                rows[i * 12 + r * 4 + c] = m.m[c * 4 + r];
            }
        }
    }
    drawParts(renderer, rows, lod, true, nullptr);
}

void GltfCharacter::drawRigged(SceneRenderer& renderer, const std::array<Mat4, kBoneCount>& bones, const Mat4* staff, const CharacterLook& look, int lod) const {
    if (parts_.empty() || !rigged_) {
        return;
    }
    static thread_local std::vector<float> rows;
    rows.assign(bone_.size() * 12, 0.0f);
    for (std::size_t i = 0; i < bone_.size(); ++i) {
        const bool own = bone_[i] >= static_cast<int>(kBoneCount);
        if (own && staff == nullptr) {
            continue;
        }
        const Mat4 m = renderer.turned(own ? *staff : bones[static_cast<std::size_t>(bone_[i])]) * model_.inverse[i];
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 4; ++c) {
                rows[i * 12 + r * 4 + c] = m.m[c * 4 + r];
            }
        }
    }
    drawParts(renderer, rows, lod, staff != nullptr, &look);
}

int GltfCharacter::jointOf(std::string_view name) const {
    for (std::size_t i = 0; i < model_.joints.size(); ++i) {
        if (model_.nodes[static_cast<std::size_t>(model_.joints[i])].name == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void GltfCharacter::drawPosed(SceneRenderer& renderer, const std::vector<Mat4>& joints, const Finish* finish, int lod, bool crisp) const {
    if (parts_.empty() || joints.size() != model_.inverse.size()) {
        return;
    }
    static thread_local std::vector<float> rows;
    rows.resize(joints.size() * 12);
    for (std::size_t i = 0; i < joints.size(); ++i) {
        const Mat4 m = renderer.turned(joints[i]) * model_.inverse[i];
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 4; ++c) {
                rows[i * 12 + r * 4 + c] = m.m[c * 4 + r];
            }
        }
    }
    CharacterLook look;
    look.finish = finish;
    drawParts(renderer, rows, lod, true, &look, crisp);
}

bool GltfCharacter::hasStaff() const {
    return !sword_ && std::any_of(parts_.begin(), parts_.end(), [](const Part& part) { return part.staff; });
}

void GltfCharacter::drawParts(SceneRenderer& renderer, const std::vector<float>& rows, int lod, bool withStaff, const CharacterLook* look, bool crisp) const {
    if (!plain_) {
        glActiveTexture(GL_TEXTURE0 + kBoneUnit);
        glBindTexture(GL_TEXTURE_2D, bones_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, static_cast<GLsizei>(rows.size() / 4), 1, 0, GL_RGBA, GL_FLOAT, rows.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    const bool shadow = renderer.drawingShadows();
    const ShaderProgram& program = shadow ? depth_ : program_;
    if (shadow) {
        depth_.use();
        depth_.set("uShadowView", renderer.shadowView());
    } else {
        renderer.lightFor(program_);
        program_.set("uColorPicture", kColorUnit);
        program_.set("uNormalPicture", kNormalUnit);
        program_.set("uMetalPicture", kMetalUnit);
        program_.set("uGlowPicture", kGlowUnit);
        program_.set("uNoise", SceneRenderer::kNoisePlace);
        program_.set("uTime", renderer.seconds());
        program_.set("uLift", lift_);
        program_.set("uDetail", crisp && look != nullptr && renderer.quality() > 0 && lod == 0 ? 1.0f : 0.0f);
        program_.set("uTall", 1.72f);
        program_.set("uLong", 0.62f);
        program_.set("uHair", look != nullptr ? look->hair.x : 0.0f, look != nullptr ? look->hair.y : 0.0f, look != nullptr ? look->hair.z : 0.0f, look != nullptr ? look->dyed : 0.0f);
        program_.set("uHairTips", look != nullptr ? look->tips : Vec3{});
        program_.set("uAura", look != nullptr ? look->aura : Vec3{});
        const Finish* finish = look != nullptr ? look->finish : nullptr;
        program_.set("uFinish", finish != nullptr ? static_cast<int>(finish->pattern) : 0);
        if (finish != nullptr) {
            program_.set("uFinishDark", finish->dark.toVec3());
            program_.set("uFinishMain", finish->main.toVec3());
            program_.set("uFinishLight", finish->light.toVec3());
            program_.set("uFinishForm", finish->size, finish->metal);
        }
        renderer.bindFinish(program_, finish);
    }
    if (plain_) {
        program.setVectors("uRows", rows.data(), static_cast<int>(rows.size() / 4));
    } else {
        program.set("uBones", kBoneUnit);
    }
    renderer.cull(false);
    lod = std::min(lod, model_.lods() - 1);
    for (const Part& part : parts_) {
        if (part.lod != lod || (part.staff && !withStaff)) {
            continue;
        }
        if (!shadow) {
            static const GltfMaterial kPlain;
            const GltfMaterial& m = part.material < 0 ? kPlain : model_.materials[static_cast<std::size_t>(part.material)];
            const auto bind = [this](int unit, int picture) {
                glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
                glBindTexture(GL_TEXTURE_2D, picture < 0 ? white_ : pictures_[static_cast<std::size_t>(picture)]);
            };
            bind(kColorUnit, m.colorPicture);
            bind(kNormalUnit, m.normalPicture);
            bind(kMetalUnit, m.metalRoughPicture);
            bind(kGlowUnit, m.glowPicture);
            program_.set("uColor", m.color[0], m.color[1], m.color[2], m.color[3]);
            program_.set("uGlow", m.glow);
            program_.set("uBareHead", m.bareHead ? head_ : -1);
            program_.set("uForm", m.metal, m.rough, m.cutoff, m.normalPicture >= 0 ? 1.0f : 0.0f);
        }
        glBindVertexArray(part.array);
        glDrawElements(GL_TRIANGLES, part.count, GL_UNSIGNED_INT, nullptr);
    }
}

}  // namespace totoyo::character
