// Records how the game draws its skins, for the 3D pictures on the admin page:
//   show_export assets_folder output_folder
// Every call to OpenGL that draws a model is written down with its shader, its points, its numbers and its pictures.
// The page plays the same calls again in the browser with other colors, so a skin looks there as it does in the game.
// scripts/pack_show.py makes the small files of server/web/show from this.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <dlfcn.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#define private public
#include "game/game.h"
#include "scenes/thumbnails.h"
#undef private

using namespace totoyo;

namespace {

std::string folder;
bool recording = false;

struct Attribute {
    std::string name;
    int place, size, type, normalized, whole, offset;
};
struct Draw {
    int program = 0;
    std::vector<Attribute> attributes;
    int stride = 0;
    std::vector<uint8_t> points;
    std::vector<uint32_t> indices;
    std::map<std::string, std::vector<float>> numbers;
    std::map<std::string, std::string> pictures;
    std::map<std::string, int> kinds;
    bool blend = false, depth = true, cull = false;
    int from = 0, to = 0;
};
std::vector<Draw> draws;
std::vector<std::pair<std::string, std::string>> programs;
std::set<std::string> written;
std::map<GLuint, std::string> sources;                         // by shader
std::map<GLuint, std::pair<std::string, std::string>> built;  // by program

std::string sumOf(const std::vector<uint8_t>& bytes) {
    uint64_t h = 1469598103934665603ull;
    for (const uint8_t b : bytes) {
        h = (h ^ b) * 1099511628211ull;
    }
    char text[20];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(h));
    return text;
}

std::string pictureOf(GLuint id) {
    using Level = void (*)(GLenum, GLint, GLenum, GLint*);
    static const auto level = reinterpret_cast<Level>(eglGetProcAddress("glGetTexLevelParameteriv"));
    static std::map<GLuint, std::string> known;
    if (const auto found = known.find(id); found != known.end()) {
        return found->second;
    }
    GLint w = 0, h = 0, wrap = 0, buffer = 0;
    level(GL_TEXTURE_2D, 0, 0x1000, &w);
    level(GL_TEXTURE_2D, 0, 0x1001, &h);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &wrap);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &buffer);
    std::vector<uint8_t> pixels(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
    GLuint reader = 0;
    glGenFramebuffers(1, &reader);
    glBindFramebuffer(GL_FRAMEBUFFER, reader);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, id, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(buffer));
    glDeleteFramebuffers(1, &reader);
    const std::string name = sumOf(pixels) + "-" + std::to_string(w) + "x" + std::to_string(h) + (wrap == GL_REPEAT ? "-r" : "-c");
    if (written.insert(name).second) {
        std::ofstream(folder + "/" + name + ".rgba", std::ios::binary).write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    }
    known[id] = name;
    return name;
}

void record(GLsizei count, GLenum type, const void* start) {
    Draw d;
    GLint program = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    const std::pair<std::string, std::string> both = built[static_cast<GLuint>(program)];
    const auto old = std::find(programs.begin(), programs.end(), both);
    d.program = static_cast<int>(old - programs.begin());
    if (old == programs.end()) {
        programs.push_back(both);
    }
    d.blend = glIsEnabled(GL_BLEND) == GL_TRUE;
    d.cull = glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    GLboolean mask = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
    d.depth = mask == GL_TRUE;
    glGetIntegerv(GL_BLEND_SRC_RGB, &d.from);
    glGetIntegerv(GL_BLEND_DST_RGB, &d.to);

    GLint total = 0;
    glGetProgramiv(static_cast<GLuint>(program), GL_ACTIVE_UNIFORMS, &total);
    for (GLint i = 0; i < total; ++i) {
        char name[80];
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(static_cast<GLuint>(program), static_cast<GLuint>(i), sizeof(name), nullptr, &size, &type, name);
        std::string plain = name;
        plain = plain.substr(0, plain.find('['));
        d.kinds[plain] = static_cast<int>(type);
        if (type == GL_SAMPLER_2D) {
            GLint unit = 0, active = 0, texture = 0;
            glGetUniformiv(static_cast<GLuint>(program), glGetUniformLocation(static_cast<GLuint>(program), name), &unit);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
            glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
            if (texture != 0) {
                d.pictures[plain] = pictureOf(static_cast<GLuint>(texture));
            }
            glActiveTexture(static_cast<GLenum>(active));
            continue;
        }
        if (type == GL_SAMPLER_2D_SHADOW) {
            continue;
        }
        std::vector<float>& values = d.numbers[plain];
        const int each = type == GL_FLOAT_MAT4 ? 16 : type == GL_FLOAT_VEC4 ? 4 : type == GL_FLOAT_VEC3 ? 3 : type == GL_FLOAT_VEC2 ? 2 : 1;
        for (GLint k = 0; k < size; ++k) {
            float v[16] = {};
            const std::string one = size > 1 ? plain + "[" + std::to_string(k) + "]" : plain;
            glGetUniformfv(static_cast<GLuint>(program), glGetUniformLocation(static_cast<GLuint>(program), one.c_str()), v);
            values.insert(values.end(), v, v + each);
        }
    }

    GLint indexBuffer = 0;
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &indexBuffer);
    const bool small = type == GL_UNSIGNED_SHORT;
    const void* from = glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, reinterpret_cast<GLintptr>(start), count * (small ? 2 : 4), GL_MAP_READ_BIT);
    if (small) {
        d.indices.assign(static_cast<const uint16_t*>(from), static_cast<const uint16_t*>(from) + count);
    } else {
        d.indices.assign(static_cast<const uint32_t*>(from), static_cast<const uint32_t*>(from) + count);
    }
    glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
    GLint inputs = 0, before = 0;
    glGetProgramiv(static_cast<GLuint>(program), GL_ACTIVE_ATTRIBUTES, &inputs);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &before);
    GLint buffer = 0;
    for (GLint i = 0; i < inputs; ++i) {
        char name[80];
        GLint size = 0;
        GLenum type = 0;
        glGetActiveAttrib(static_cast<GLuint>(program), static_cast<GLuint>(i), sizeof(name), nullptr, &size, &type, name);
        const GLint place = glGetAttribLocation(static_cast<GLuint>(program), name);
        if (place < 0) {
            continue;
        }
        Attribute a{name, place, 0, 0, 0, 0, 0};
        void* offset = nullptr;
        const auto at = static_cast<GLuint>(place);
        GLint on = 0;
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &on);
        if (on == 0) {
            continue;  // the same for all points: 0, 0, 0, 1
        }
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_SIZE, &a.size);
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_TYPE, &a.type);
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &a.normalized);
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_INTEGER, &a.whole);
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &d.stride);
        glGetVertexAttribiv(at, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &buffer);
        glGetVertexAttribPointerv(at, GL_VERTEX_ATTRIB_ARRAY_POINTER, &offset);
        a.offset = static_cast<int>(reinterpret_cast<std::intptr_t>(offset));
        d.attributes.push_back(a);
    }
    // Only the points that are really used, with new numbers.
    std::map<uint32_t, uint32_t> number;
    for (uint32_t& i : d.indices) {
        i = number.emplace(i, static_cast<uint32_t>(number.size())).first->second;
    }
    d.points.resize(number.size() * static_cast<std::size_t>(d.stride));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(buffer));
    GLint bytes = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &bytes);
    const auto* all = static_cast<const uint8_t*>(glMapBufferRange(GL_ARRAY_BUFFER, 0, bytes, GL_MAP_READ_BIT));
    for (const auto& [was, is] : number) {
        std::memcpy(&d.points[is * static_cast<std::size_t>(d.stride)], all + was * static_cast<std::size_t>(d.stride), static_cast<std::size_t>(d.stride));
    }
    glUnmapBuffer(GL_ARRAY_BUFFER);
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(before));
    draws.push_back(std::move(d));
}

}  // namespace

// The words of a shader are gone once it is ready, so they are kept here.
extern "C" void glShaderSource(GLuint shader, GLsizei count, const GLchar* const* text, const GLint* length) {
    using Real = void (*)(GLuint, GLsizei, const GLchar* const*, const GLint*);
    static const auto real = reinterpret_cast<Real>(dlsym(RTLD_NEXT, "glShaderSource"));
    std::string& all = sources[shader];
    all.clear();
    for (GLsizei i = 0; i < count; ++i) {
        all += length != nullptr && length[i] >= 0 ? std::string(text[i], static_cast<std::size_t>(length[i])) : std::string(text[i]);
    }
    real(shader, count, text, length);
}
extern "C" void glAttachShader(GLuint program, GLuint shader) {
    using Real = void (*)(GLuint, GLuint);
    static const auto real = reinterpret_cast<Real>(dlsym(RTLD_NEXT, "glAttachShader"));
    GLint type = 0;
    glGetShaderiv(shader, GL_SHADER_TYPE, &type);
    (type == GL_VERTEX_SHADER ? built[program].first : built[program].second) = sources[shader];
    real(program, shader);
}

// Every model of the game is drawn with this call. The real one follows after it was written down.
extern "C" void glDrawElements(GLenum mode, GLsizei count, GLenum type, const void* start) {
    using Real = void (*)(GLenum, GLsizei, GLenum, const void*);
    static const auto real = reinterpret_cast<Real>(dlsym(RTLD_NEXT, "glDrawElements"));
    if (recording && mode == GL_TRIANGLES && count > 0) {
        record(count, type, start);
    }
    real(mode, count, type, start);
}

namespace {

class Files : public Host {
public:
    explicit Files(std::string assets) : assets_(std::move(assets)) {}
    std::vector<uint8_t> loadAsset(const char* name) override {
        for (const char* more : {"/", "/../../../../content/"}) {
            std::ifstream file(assets_ + more + name, std::ios::binary);
            if (file) {
                return {std::istreambuf_iterator<char>(file), {}};
            }
        }
        return {};
    }
    std::string saveFile() const override { return folder + "/none.save"; }
    std::string contentFolder() const override { return folder + "/none"; }
    DownloadStatus downloadStatus() const override { return {}; }
    void startDownload() override {}
    void pauseDownload() override {}
    bool connectionCostsMoney() const override { return false; }
    void lookForUpdate() override {}
    int fastestScreen() const override { return 60; }
    int64_t today() const override { return 0; }
    uint32_t randomSeed() const override { return 1; }
    void quit() override {}

private:
    std::string assets_;
};

template <typename T>
void list(std::ostream& out, const std::vector<T>& values) {
    out << "[";
    for (std::size_t i = 0; i < values.size(); ++i) {
        out << (i > 0 ? "," : "") << values[i];
    }
    out << "]";
}

using Take = std::vector<Draw>;

// -1: no skin goes on this part. 0: everywhere. Else only on this material.
int wearOf(const Draw& d) {
    const auto finish = d.numbers.find("uFinish");
    const auto on = d.numbers.find("uFinishOn");
    return finish == d.numbers.end() || finish->second[0] < 0.5f ? -1 : on == d.numbers.end() ? 0 : static_cast<int>(on->second[0]);
}

// variants: the same with other colors. [0] black and black, [1] white as the first color, [2] white as the second one.
// worn: the same with a skin on it, to see which parts it covers.
void save(const std::string& name, const Take& first, const Take& worn, const std::vector<Take>& frames, const std::vector<Take>& variants, float middle, float size) {
    std::ofstream data(folder + "/" + name + ".bin", std::ios::binary);
    std::ofstream out(folder + "/" + name + ".json");
    std::size_t place = 0;
    const auto put = [&](const void* bytes, std::size_t count) {
        data.write(static_cast<const char*>(bytes), static_cast<std::streamsize>(count));
        const std::size_t at = place;
        place += count;
        for (; place % 4 != 0; ++place) {
            data.put(0);
        }
        return at;
    };
    out << "{\"middle\":" << middle << ",\"size\":" << size << ",\"draws\":[";
    for (std::size_t n = 0; n < first.size(); ++n) {
        const Draw& d = first[n];
        out << (n > 0 ? ",\n" : "\n") << "{\"program\":" << d.program << ",\"stride\":" << d.stride << ",\"points\":[" << put(d.points.data(), d.points.size()) << "," << d.points.size() << "],\"indices\":["
            << put(d.indices.data(), d.indices.size() * 4) << "," << d.indices.size() << "],\"blend\":" << (d.blend ? 1 : 0) << ",\"from\":" << d.from << ",\"to\":" << d.to << ",\"depth\":" << (d.depth ? 1 : 0)
            << ",\"cull\":" << (d.cull ? 1 : 0) << ",\"wear\":" << wearOf(worn[n]) << ",\"attributes\":[";
        for (std::size_t i = 0; i < d.attributes.size(); ++i) {
            const Attribute& a = d.attributes[i];
            out << (i > 0 ? "," : "") << "[" << a.place << "," << a.size << "," << a.type << "," << a.normalized << "," << a.whole << "," << a.offset << "]";
        }
        out << "],\"pictures\":{";
        const char* between = "";
        for (const auto& [key, picture] : d.pictures) {
            out << between << "\"" << key << "\":\"" << picture << "\"";
            between = ",";
        }
        out << "},\"numbers\":{";
        between = "";
        for (const auto& [key, values] : d.numbers) {
            out << between << "\"" << key << "\":[" << d.kinds.at(key) << ",";
            list(out, values);
            out << "]";
            between = ",";
        }
        out << "}";
        // What moves.
        out << ",\"moving\":{";
        between = "";
        for (const auto& [key, values] : d.numbers) {
            if (frames.empty() || key == "uTime" || std::all_of(frames.begin(), frames.end(), [&, k = key, &v = values](const Take& f) { return f[n].numbers.at(k) == v; })) {
                continue;
            }
            std::vector<float> all;
            for (const Take& f : frames) {
                const std::vector<float>& v = f[n].numbers.at(key);
                all.insert(all.end(), v.begin(), v.end());
            }
            out << between << "\"" << key << "\":[" << put(all.data(), all.size() * 4) << "," << values.size() << "," << frames.size() << "]";
            between = ",";
        }
        out << "}";
        if (variants.size() == 3 && variants[0].size() == first.size()) {
            // How much of both colors is in each number, and in each point.
            out << ",\"tints\":{";
            between = "";
            for (const auto& [key, dark] : variants[0][n].numbers) {
                const std::vector<float>& a = variants[1][n].numbers.at(key);
                const std::vector<float>& b = variants[2][n].numbers.at(key);
                if (a == dark && b == dark) {
                    continue;
                }
                out << between << "\"" << key << "\":[";
                list(out, dark);
                out << ",";
                list(out, a);
                out << ",";
                list(out, b);
                out << "]";
                between = ",";
            }
            out << "}";
            const auto& p = variants[0][n].points;
            const auto& q = variants[1][n].points;
            const auto& r = variants[2][n].points;
            if (p.size() == q.size() && p.size() == r.size() && (p != q || p != r)) {
                out << ",\"colors\":[" << put(p.data(), p.size()) << "," << put(q.data(), q.size()) << "," << put(r.data(), r.size()) << "]";
            }
        }
        out << "}";
    }
    out << "\n]}\n";
    std::printf("%s: %zu draws, %zu bytes\n", name.c_str(), first.size(), place);
}

std::string hex(Color c) {
    char text[8];
    std::snprintf(text, sizeof(text), "#%02x%02x%02x", c.r, c.g, c.b);
    return text;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "show_export assets_folder output_folder\n");
        return 2;
    }
    folder = argv[2];
    std::filesystem::create_directories(folder);
    const EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(display, nullptr, nullptr);
    const EGLint wanted[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RED_SIZE, 8, EGL_NONE};
    const EGLint size[] = {EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE};
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (eglChooseConfig(display, wanted, &config, 1, &count) != EGL_TRUE || count < 1) {
        return 1;
    }
    const EGLSurface surface = eglCreatePbufferSurface(display, config, size);
    eglMakeCurrent(display, surface, surface, eglCreateContext(display, config, EGL_NO_CONTEXT, version));

    Files host(argv[1]);
    Game game(host);
    if (!game.createGpu()) {
        return 1;
    }
    game.save_.quality = 2;
    if (!game.loadStep(0) || !game.gpu_->sceneReady) {
        return 1;
    }
    game.gpu_->head = game.loadModel("characters/male_head.glb", 0.0f);
    Hero::useHead(game.gpu_->head);
    SceneRenderer& renderer = game.gpu_->scene;
    renderer.setQuality(2);
    GearModels gear;
    gear.build();
    VehicleModels vehicles;
    vehicles.build();
    vehicles.useTurtle(game.loadModel("models/turtle.glb", 0.0f));
    Thumbnails::Sheet sheet;
    sheet.width = 256;
    sheet.height = 256;
    sheet.columns = 1;
    glGenTextures(1, &sheet.picture);
    glBindTexture(GL_TEXTURE_2D, sheet.picture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, 256, 256);
    const auto shoot = [&](const std::function<void()>& model) {
        draws.clear();
        recording = true;
        Thumbnails::render(renderer, sheet, 0, {{}, 1.0f, 0.0f, 0.0f}, [&](const Mat4&) { model(); });
        recording = false;
        return std::move(draws);
    };
    const Mat4 here = Mat4::identity();
    const Color black = rgb(0x000000);
    const Color white = rgb(0xFFFFFF);
    const Color pairs[3][2] = {{black, black}, {white, black}, {black, white}};
    Finish light = kFinishes[0];
    light.pattern = Pattern::kPaint;
    light.dark = light.main = light.light = white;

    // Guns: one of each kind, and the two that bring another body.
    int shotgun = 1;
    while (gunOf(shotgun).section != Section::kSG) {
        ++shotgun;
    }
    const std::pair<const char*, int> guns[] = {{"gun-rifle", kDragonId}, {"gun-smg", 2}, {"gun-sniper", 3}, {"gun-shotgun", shotgun}, {"gun-qbz", -1}, {"gun-ak", -2}};
    for (const auto& [name, id] : guns) {
        const int gun = id < 0 ? kDragonId : id;
        Finish own = light;
        own.body = id < 0 ? -id : 0;
        own.dragon = true;
        const Take one = shoot([&] {
            renderer.finish(GearModels::paintOf(gun, &own));
            if (own.body > 0) {
                renderer.mesh(gear.gun(gun, &own), here);
            } else {
                renderer.mesh(gear.gunBody(gun), here);
                renderer.mesh(gear.gunMagazine(gun), here);
            }
            renderer.finish(nullptr);
            if (gun != shotgun) {
                renderer.mesh(gear[gun == 3 ? Gear::kScope8 : gun == kDragonId ? Gear::kRedDot : Gear::kHolo], here);
            }
            GearModels::dragon(renderer, gun, &own, here);
        });
        const float end = gunOf(gun).muzzle;
        save(name, one, one, {}, {}, (end - 0.30f) * 0.5f, (end + 0.42f) * 0.5f);
    }
    {
        // The rifle that is painted all over. No other skin goes on it.
        gear.useFile("khmerdragon", game.loadModel("models/khmerdragon.glb", 0.25f), 0);
        const Finish& own = kFinishes[kFinishes.find("khmerdragon")];
        if (!GearModels::fromFile(kDragonId, &own)) {
            return 1;
        }
        const Take one = shoot([&] { gear.drawFile(renderer, &own, here, &here, nullptr, true, 0, 0.0f, 0.0f); });
        const float end = gunOf(kDragonId).muzzle;
        save("gun-khmer", one, one, {}, {}, (end - 0.30f) * 0.5f, (end + 0.42f) * 0.5f);
    }
    for (std::size_t i = 1; i < kCharms.size(); ++i) {
        const Take one = shoot([&] { renderer.mesh(gear.charm(i), here); });
        save(std::string("charm-") + kCharms[i].id, one, one, {}, {}, -0.05f, 0.06f);
    }
    {
        const Vehicle turtle(Vehicle::Kind::kTurtle, 0, {}, 0.0f);
        const Take one = shoot([&] { vehicles.drawAt(renderer, turtle, here, &light); });
        save("turtle", one, one, {}, {}, 0.95f, 1.9f);
    }
    // Things that are built from two colors.
    const std::vector<Item> packs(kPacks.data(), kPacks.data() + kPacks.size());
    std::vector<std::vector<Take>> tinted(packs.size());
    for (const auto& pair : pairs) {
        for (std::size_t i = 0; i < packs.size(); ++i) {
            Item& item = const_cast<Item&>(kPacks[i]);
            item.main = pair[0];
            item.accent = pair[1];
        }
        GearModels other;
        other.build();
        for (std::size_t i = 0; i < packs.size(); ++i) {
            tinted[i].push_back(shoot([&] {
                renderer.finish(&light);
                renderer.mesh(other.backpack(i, 3), here);
                renderer.finish(nullptr);
            }));
        }
    }
    for (std::size_t i = 0; i < packs.size(); ++i) {
        if (packs[i].like == nullptr) {
            const Take one = shoot([&] {
                renderer.finish(&light);
                renderer.mesh(gear.backpack(i, 3), here);
                renderer.finish(nullptr);
            });
            save(std::string("pack-") + packs[i].id, one, one, {}, tinted[i], 0.245f, 0.30f);
        }
    }
    {
        const auto blade = [&](Color main, Color accent) {
            Item item = kBlades[1];
            item.main = main;
            item.accent = accent;
            BladeModel model;
            model.build(item);
            return shoot([&] { model.draw(renderer, here, &light); });
        };
        const Take one = blade(kBlades[1].main, kBlades[1].accent);
        save("blade", one, one, {}, {blade(black, black), blade(white, black), blade(black, white)}, 0.44f, 0.62f);
    }
    // People stand and breathe. The page plays the steps there and back.
    constexpr int kFrames = 18;
    const auto person = [&](const Item& outfit, const Item* hair, bool moves, const Finish* wears = nullptr) {
        Hero hero;
        hero.build(outfit, kBlades[0], 2, hair);
        hero.useModel(outfit.model != nullptr || outfit.shape() == std::string_view("own") ? game.modelOf(outfit) : nullptr);
        Skins skins;
        skins.outfit = wears;
        std::vector<Take> frames;
        for (int i = 0; i < (moves ? kFrames : 1); ++i) {
            HeroPose pose;
            pose.breath = static_cast<float>(i) * 0.14f;
            pose.seconds = pose.breath;
            pose.pack = 1;  // no blade in the way
            frames.push_back(shoot([&] { hero.draw(renderer, here, pose, nullptr, &skins); }));
        }
        return frames;
    };
    std::set<std::string> models;
    for (std::size_t i = 0; i < kFirstOutfits.size(); ++i) {
        const Item& outfit = kFirstOutfits[i];
        if (outfit.model != nullptr ? !models.insert(outfit.model).second : outfit.like != nullptr) {
            continue;
        }
        const std::vector<Take> frames = person(outfit, nullptr, true);
        std::vector<Take> variants;
        for (const auto& pair : pairs) {
            Item other = outfit;
            other.main = pair[0];
            other.accent = pair[1];
            variants.push_back(person(other, nullptr, false)[0]);
        }
        save(std::string("clothes-") + outfit.id, frames[0], person(outfit, nullptr, false, &light)[0], frames, variants, 0.90f, 1.0f);
    }
    {
        std::vector<Take> variants;
        for (const auto& pair : pairs) {
            Item other = kHairs[2];
            other.main = pair[0];
            other.accent = pair[1];
            variants.push_back(person(kOutfits[8], &other, false)[0]);
        }
        const std::vector<Take> frames = person(kOutfits[8], &kHairs[2], true);
        save("hair", frames[0], person(kOutfits[8], &kHairs[2], false, &light)[0], frames, variants, 1.36f, 0.46f);
    }
    for (std::size_t i = 0; i < programs.size(); ++i) {
        std::ofstream(folder + "/program" + std::to_string(i) + ".vert") << programs[i].first;
        std::ofstream(folder + "/program" + std::to_string(i) + ".frag") << programs[i].second;
    }
    // How everything inside the app looks.
    std::ofstream out(folder + "/looks.json");
    out << "{";
    const char* between = "\n";
    for (std::size_t i = 1; i < kFirstFinishes.size(); ++i) {
        const Finish& f = kFirstFinishes[i];
        out << between << "\"finish/" << f.id << "\":{\"pattern\":" << static_cast<int>(f.pattern) << ",\"quality\":" << static_cast<int>(f.quality) << ",\"dark\":\"" << hex(f.dark) << "\",\"main\":\"" << hex(f.main)
            << "\",\"light\":\"" << hex(f.light) << "\",\"size\":" << f.size << ",\"metal\":" << f.metal << ",\"dragon\":" << (f.dragon ? 1 : 0) << ",\"body\":" << f.body << "}";
        between = ",\n";
    }
    const auto items = [&](const char* kind, const auto& all) {
        for (const Item& item : all) {
            out << between << "\"" << kind << "/" << item.id << "\":{\"main\":\"" << hex(item.main) << "\",\"accent\":\"" << hex(item.accent) << "\",\"like\":\"" << item.shape() << "\"";
            if (item.model != nullptr) {
                out << ",\"model\":\"" << item.model << "\"";
            }
            if (item.dress != nullptr) {
                out << ",\"dress\":\"" << item.dress << "\"";
            }
            if (item.file != nullptr) {
                out << ",\"picture\":\"" << item.file << "\"";
            }
            out << ",\"woman\":" << (item.woman ? 1 : 0) << "}";
            between = ",\n";
        }
    };
    items("outfit", kFirstOutfits);
    items("pack", kFirstPacks);
    items("blade", kFirstBlades);
    items("hair", kFirstHairs);
    items("drop", kFirstDrops);
    items("sky", kFirstSkies);
    out << "\n}\n";
    return 0;
}
