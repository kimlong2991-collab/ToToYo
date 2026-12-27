// Plays through the menus with taps, checks what happens and saves a picture of every screen.
//   play_tests assets_folder pictures_folder [data_pack]
// With a real data pack the pictures also show the downloaded skies.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "game/game.h"
#include "tests/check.h"

using namespace totoyo;

namespace {

constexpr int kWidth = 1310;
constexpr int kHeight = 600;
constexpr float kFrame = 1.0f / 30.0f;

class TestHost : public Host {
public:
    TestHost(std::string assets, std::string folder)
        : assets_(std::move(assets)), save_(folder + "/play_tests.save") {
        std::remove(save_.c_str());
    }

    std::vector<uint8_t> loadAsset(const char* name) override {
        std::ifstream file(assets_ + "/" + name, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), {}};
    }
    std::string saveFile() const override { return save_; }
    std::string dataFile() const override {
        return status.state == DownloadStatus::State::kReady ? pack : "";
    }
    DownloadStatus downloadStatus() const override { return status; }
    void startDownload() override { status.state = DownloadStatus::State::kRunning; }
    void pauseDownload() override { status.state = DownloadStatus::State::kPaused; }
    bool connectionCostsMoney() const override { return true; }
    int64_t today() const override { return 20000; }
    uint32_t randomSeed() const override { return 12345; }
    void quit() override { hasQuit = true; }

    DownloadStatus status{DownloadStatus::State::kIdle, 0, 9437376};
    std::string pack;
    bool hasQuit = false;

private:
    std::string assets_;
    std::string save_;
};

// A tiny but valid pack, so the test does not need the real download.
std::string makeTinyPack(const std::string& folder) {
    const std::string path = folder + "/tiny.pak";
    std::ofstream file(path, std::ios::binary);
    const auto number = [&](uint32_t value) {
        file.write(reinterpret_cast<const char*>(&value), 4);
    };
    file.write("TTYPAK1\0", 8);
    number(3);
    uint32_t offset = 12 + 3 * 56;
    constexpr uint32_t kSize = 4 + 4 * 2 * 3;
    for (const char* name : {"sky/day", "sky/sunset", "sky/night"}) {
        char field[48] = "";
        std::strncpy(field, name, sizeof(field) - 1);
        file.write(field, sizeof(field));
        number(offset);
        number(kSize);
        offset += kSize;
    }
    for (int sky = 0; sky < 3; ++sky) {
        number(4u | 2u << 16);
        for (int i = 0; i < 4 * 2 * 3; ++i) {
            file.put(static_cast<char>(60 + sky * 50 + i * 2));
        }
    }
    return path;
}

class Tester {
public:
    Tester(Game& game, std::string folder) : game_(game), folder_(std::move(folder)) {}

    void frame(const std::vector<PointerEvent>& events = {}) {
        // The first frame also shows that a camera hole on the left moves the buttons.
        const ScreenSize screen{kWidth, kHeight, 40, 0};
        game_.frame(kFrame, screen, events, 0);
        CHECK(glGetError() == GL_NO_ERROR);
    }
    void wait(float seconds) {
        for (float t = 0.0f; t < seconds; t += kFrame) {
            frame();
        }
    }
    // Place in design units: 900 high, the right side counted from the right edge if negative.
    void tap(float x, float y) {
        const float scale = static_cast<float>(kHeight) / 900.0f;
        const float width = static_cast<float>(kWidth) / scale;
        const Point2 at{(x < 0.0f ? width + x : x) * scale, y * scale};
        frame({{PointerEvent::Type::kDown, 0, at}});
        frame({{PointerEvent::Type::kUp, 0, at}});
        wait(0.6f);
    }
    float width() const { return static_cast<float>(kWidth) / kHeight * 900.0f; }
    float middle() const { return static_cast<float>(kWidth) / kHeight * 450.0f; }

    void picture(const char* name) {
        frame();
        std::vector<uint8_t> pixels(static_cast<std::size_t>(kWidth * kHeight * 4));
        glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        std::ofstream file(folder_ + "/" + name + ".ppm", std::ios::binary);
        file << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
        long total = 0;
        for (int y = kHeight - 1; y >= 0; --y) {
            for (int x = 0; x < kWidth; ++x) {
                const uint8_t* p = &pixels[static_cast<std::size_t>((y * kWidth + x) * 4)];
                file.write(reinterpret_cast<const char*>(p), 3);
                total += p[0] + p[1] + p[2];
            }
        }
        // Neither black nor blank white.
        const long average = total / (kWidth * kHeight * 3);
        CHECK(average > 20 && average < 235);
    }

private:
    Game& game_;
    std::string folder_;
};

EGLDisplay display = EGL_NO_DISPLAY;
EGLConfig config = nullptr;
EGLSurface surface = EGL_NO_SURFACE;

bool newContext() {
    if (display == EGL_NO_DISPLAY) {
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglInitialize(display, nullptr, nullptr);
        const EGLint wanted[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
                                 EGL_SURFACE_TYPE,    EGL_PBUFFER_BIT,
                                 EGL_RED_SIZE,        8,
                                 EGL_GREEN_SIZE,      8,
                                 EGL_BLUE_SIZE,       8,
                                 EGL_ALPHA_SIZE,      8,
                                 EGL_NONE};
        EGLint count = 0;
        if (eglChooseConfig(display, wanted, &config, 1, &count) != EGL_TRUE || count < 1) {
            return false;
        }
        const EGLint size[] = {EGL_WIDTH, kWidth, EGL_HEIGHT, kHeight, EGL_NONE};
        surface = eglCreatePbufferSurface(display, config, size);
    }
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    const EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    return eglMakeCurrent(display, surface, surface, context) == EGL_TRUE;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3 || !newContext()) {
        std::fprintf(stderr, "Could not open an OpenGL ES 3.0 context: 0x%x\n", eglGetError());
        return 1;
    }
    const std::string pictures = argv[2];
    using Screen = Game::Screen;
    using Popup = Game::Popup;
    using State = DownloadStatus::State;

    TestHost host(argv[1], pictures);
    host.pack = argc > 3 ? argv[3] : makeTinyPack(pictures);
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, pictures);
    const float middle = player.middle();

    player.wait(1.6f);
    CHECK(game.screen() == Screen::kLoading);
    player.picture("01-loading");
    player.wait(2.4f);

    // The first start offers the game data. Download, pause, continue, finish.
    CHECK(game.screen() == Screen::kTitle);
    CHECK(game.popup() == Popup::kGameData);
    const float dataY = 710.0f;
    player.tap(middle + 180.0f, dataY);
    CHECK(host.status.state == State::kRunning);
    for (int i = 0; i < 45; ++i) {
        host.status.done += 70000;
        player.frame();
    }
    player.picture("02-game-data");
    player.tap(middle + 180.0f, dataY);
    CHECK(host.status.state == State::kPaused);
    player.tap(middle + 180.0f, dataY);
    CHECK(host.status.state == State::kRunning);
    player.tap(middle - 180.0f, dataY);
    CHECK(game.popup() == Popup::kNone);
    player.picture("03-title");

    // Back asks before leaving.
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kQuit);
    player.tap(middle + 160.0f, 610.0f);
    CHECK(game.popup() == Popup::kNone && !host.hasQuit);

    player.tap(middle, 690.0f);
    CHECK(game.screen() == Screen::kLobby);
    player.picture("04-lobby");
    CHECK(game.save().wornOn(Shelf::kSky) == 0);
    host.status.state = State::kReady;
    player.wait(0.1f);
    CHECK(game.save().wornOn(Shelf::kSky) == 1);

    // Daily gift, once.
    const float left = 64.0f;
    player.tap(left + 120.0f, 365.0f);
    CHECK(game.popup() == Popup::kGift);
    player.picture("05-gift");
    player.tap(middle, 610.0f);
    CHECK(game.save().coins == 1000 + kDailyGift);

    // Buy and wear an outfit from the character panel.
    player.tap(left + 130.0f, 836.0f);
    player.tap(-351.0f, 290.0f);
    player.picture("06-character");
    player.tap(-350.0f, 810.0f);
    CHECK(game.save().wornOn(Shelf::kOutfit) == 1);
    CHECK(game.save().coins == 1200 - kOutfits[1].price);
    // Too expensive: nothing changes.
    player.tap(-146.0f, 474.0f);
    player.tap(-350.0f, 810.0f);
    CHECK(game.save().wornOn(Shelf::kOutfit) == 1);
    CHECK(game.save().coins == 1200 - kOutfits[1].price);

    // Skies are free once the data is there.
    player.tap(left + 120.0f, 447.0f);
    player.tap(-146.0f, 290.0f);
    player.tap(-350.0f, 810.0f);
    CHECK(game.save().wornOn(Shelf::kSky) == 2);
    player.picture("07-sky");
    player.tap(left + 120.0f, 283.0f);
    player.wait(2.0f);
    player.picture("08-store");
    game.backPressed();
    player.wait(0.8f);
    CHECK(game.screen() == Screen::kLobby);

    // Settings.
    player.tap(690.0f, 58.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.picture("09-settings");
    player.tap(middle + 40.0f, 337.0f);
    CHECK(game.fpsLimit() == 30);
    player.tap(middle + 335.0f, 253.0f);
    CHECK(game.save().quality == 2);
    player.tap(middle + 335.0f, 421.0f);
    CHECK(game.save().lookSpeed == 2);
    player.tap(middle, 719.0f);
    CHECK(game.popup() == Popup::kNone);

    // Team size, then search, cancel and search again until the match loads.
    player.tap(-85.0f, 594.0f);
    CHECK(game.save().teamSize == 4);
    player.tap(-220.0f, 775.0f);
    player.wait(1.5f);
    player.picture("10-finding-players");
    player.tap(-220.0f, 775.0f);
    player.wait(12.0f);
    CHECK(game.screen() == Screen::kLobby);
    CHECK(game.popup() == Popup::kNone);
    player.tap(-220.0f, 775.0f);
    float waited = 0.0f;
    while (game.screen() == Screen::kLobby && waited < 20.0f) {
        player.wait(0.1f);
        waited += 0.1f;
    }
    CHECK(game.screen() == Screen::kMatchLoading);
    player.wait(1.5f);
    player.picture("11-match-loading");
    for (float t = 0.0f; t < 30.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }

    // Out of the plane, down to the island.
    CHECK(game.screen() == Screen::kMatch);
    const Player& hero = game.match().player();
    CHECK(hero.travel() == Travel::kPlane);
    player.wait(9.0f);
    player.picture("12-plane");
    player.tap(-214.0f, 690.0f);
    CHECK(hero.travel() == Travel::kFalling);
    player.wait(0.5f);
    player.picture("13-falling");
    for (float t = 0.0f; t < 40.0f && hero.travel() != Travel::kGliding; t += 0.2f) {
        player.wait(0.2f);
    }
    CHECK(hero.travel() == Travel::kGliding);
    for (float t = 0.0f; t < 40.0f && hero.travel() == Travel::kGliding; t += 0.2f) {
        player.wait(0.2f);
    }

    // Walk with the stick, turn with a second finger, then use every movement button.
    game.match().player().placeOnGround(game.world(), 20.0f, 40.0f);
    game.match().lookTo(0.0f, -0.1f);
    const Vec3 before = hero.position();
    const float scale = static_cast<float>(kHeight) / 900.0f;
    const auto at = [scale](float x, float y) { return Point2{x * scale, y * scale}; };
    const float stick = 40.0f * 900.0f / kHeight + 210.0f;
    player.frame({{PointerEvent::Type::kDown, 1, at(stick, 690.0f)}});
    player.frame({{PointerEvent::Type::kMove, 1, at(stick, 590.0f)}});
    player.wait(1.0f);
    CHECK(hero.position().z < before.z - 3.0f);
    const float yaw = game.match().yaw();
    player.frame({{PointerEvent::Type::kDown, 2, at(1200.0f, 300.0f)}});
    player.frame({{PointerEvent::Type::kMove, 2, at(1300.0f, 300.0f)}});
    CHECK(game.match().yaw() > yaw + 0.3f);
    player.picture("14-walking");
    player.frame({{PointerEvent::Type::kUp, 1, {}}, {PointerEvent::Type::kUp, 2, {}}});
    player.wait(0.5f);
    player.tap(-120.0f, 745.0f);
    CHECK(hero.stance() == Stance::kCrouch);
    player.tap(-286.0f, 800.0f);
    CHECK(hero.stance() == Stance::kProne);
    player.picture("15-prone");
    player.tap(-120.0f, 560.0f);  // jump first gets up
    CHECK(hero.stance() == Stance::kStand);
    player.frame({{PointerEvent::Type::kDown, 3, at(player.width() - 120.0f, 560.0f)}});
    player.frame({{PointerEvent::Type::kUp, 3, {}}});
    CHECK(hero.travel() == Travel::kAir);
    player.wait(1.0f);

    // The big map, and pause with the way back to the lobby.
    player.tap(188.0f, 138.0f);
    CHECK(game.popup() == Popup::kMap);
    player.picture("16-map");
    player.tap(middle, 450.0f);
    CHECK(game.popup() == Popup::kNone);
    game.paused();
    CHECK(game.popup() == Popup::kPause);
    const Vec3 still = hero.position();
    player.wait(0.3f);
    CHECK_NEAR(hero.position().z, still.z);
    player.picture("17-pause");
    player.tap(middle, 480.0f);
    CHECK(game.popup() == Popup::kSettings);
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kPause);

    // Android may throw the OpenGL context away. The game must come back by itself.
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    game.releaseGpu();
    player.wait(0.1f);
    CHECK(newContext());
    CHECK(game.createGpu());
    player.wait(0.2f);
    player.picture("18-match-restored");
    player.tap(middle, 598.0f);
    CHECK(game.screen() == Screen::kLobby);
    CHECK(game.popup() == Popup::kNone);

    // A new start finds the saved choices.
    game.paused();
    Game again(host);
    CHECK(again.save().toText() == game.save().toText());

    game.releaseGpu();
    CHECK(glGetError() == GL_NO_ERROR);
    return finishTests("play_tests");
}
