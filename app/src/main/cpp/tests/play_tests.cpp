// Plays through the menus with taps, checks what happens and saves a picture of every screen.
//   play_tests assets_folder pictures_folder [data_pack]
// With a real data pack the pictures also show the downloaded skies.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cmath>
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
    int fastestScreen() const override { return screenRate; }
    int64_t today() const override { return 20000; }
    uint32_t randomSeed() const override { return 12345; }
    void quit() override { hasQuit = true; }

    DownloadStatus status{DownloadStatus::State::kIdle, 0, 9437376};
    std::string pack;
    int screenRate = 144;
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

    // Most frames are small, because drawing without a graphics card is slow. Only pictures are
    // large. Event places always belong to the large size.
    void frame(std::vector<PointerEvent> events = {}, bool large = false, float step = kFrame) {
        constexpr int kSmaller = 5;
        const int part = large ? 1 : kSmaller;
        for (PointerEvent& event : events) {
            event.pixels.x /= static_cast<float>(part);
            event.pixels.y /= static_cast<float>(part);
        }
        // The first frame also shows that a camera hole on the left moves the buttons.
        if (keepAlive) {
            Inventory& bag = game_.match().battle().bag();
            bag.hurt(bag.health() - Inventory::kFullHealth);
        }
        const ScreenSize screen{kWidth / part, kHeight / part, 40 / part, 0};
        game_.frame(step, screen, events, 0);
        CHECK(glGetError() == GL_NO_ERROR);
    }
    void wait(float seconds) {
        // Long waits use larger steps to save time.
        const float step = seconds >= 0.5f ? kFrame * 2.0f : kFrame;
        for (float t = 0.0f; t < seconds; t += step) {
            frame({}, false, step);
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
        frame({}, true);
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

    bool keepAlive = false;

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
    CHECK(game.fpsLimit() == 144);  // without any choice: what the screen can do
    for (float t = 0.0f; t < 30.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.wait(0.5f);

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
    player.tap(left + 120.0f, 415.0f);
    CHECK(game.popup() == Popup::kGift);
    player.picture("05-gift");
    player.tap(middle, 610.0f);
    CHECK(game.save().coins == 1000 + kDailyGift);

    // Buy and wear an outfit. The pages are on the right, then the things, then their finishes.
    const auto item = [&](int place) { player.tap(-253.0f, 253.0f + 134.0f * static_cast<float>(place)); };
    const auto finish = [&](int place) { player.tap(-599.0f, 349.0f + 208.0f * static_cast<float>(place)); };
    const auto page = [&](int place) { player.tap(-83.0f, 118.0f + 84.2f * (static_cast<float>(place) + 0.5f)); };
    const auto back = [&] {
        game.backPressed();
        player.wait(0.8f);
    };
    player.tap(left + 130.0f, 836.0f);
    player.wait(1.0f);
    item(2);  // the warrior is the first one
    player.picture("06-character");
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kOutfit) == 1);
    CHECK(game.save().coins == 1200 - kOutfits[1].price);
    // Too expensive: nothing changes.
    item(4);
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kOutfit) == 1);
    CHECK(game.save().coins == 1200 - kOutfits[1].price);
    // The other character, in the same clothes, and back.
    player.tap(left + 220.0f, 200.0f);
    CHECK(game.save().woman);
    player.picture("33-female");
    player.tap(left + 85.0f, 200.0f);
    CHECK(!game.save().woman && game.save().wornOn(Shelf::kOutfit) == 1);
    // A finish for the outfit, bought and put on.
    item(2);
    finish(2);
    player.picture("32-outfit-finish");
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().finishOn(SkinKind::kOutfit, 1) == 2);
    CHECK(game.save().ownsFinish(2));
    CHECK(game.save().coins == 1200 - kOutfits[1].price - kFinishes[2].price);

    // A free finish on one weapon, then on everything.
    page(2);
    player.wait(1.0f);
    finish(1);
    player.picture("08-weapon-skins");
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().finishOn(SkinKind::kGun, 1) == 1 && game.save().finishOn(SkinKind::kGun, 5) == 0);
    player.tap(-478.0f, 825.0f);
    CHECK(game.save().finishOn(SkinKind::kGun, 5) == 1 && game.save().finishOn(SkinKind::kRide, 0) == 1);
    CHECK(game.save().finishOn(SkinKind::kOutfit, 0) == 0);
    // A finger that scrolls chooses nothing.
    const auto spot = [&](float x, float y) {
        const float scale = static_cast<float>(kHeight) / 900.0f;
        return Point2{(x < 0.0f ? player.width() + x : x) * scale, y * scale};
    };
    player.frame({{PointerEvent::Type::kDown, 0, spot(-599.0f, 700.0f)}});
    for (int i = 1; i <= 10; ++i) {
        player.frame({{PointerEvent::Type::kMove, 0, spot(-599.0f, 700.0f - 40.0f * static_cast<float>(i))}});
    }
    player.frame({{PointerEvent::Type::kUp, 0, spot(-599.0f, 300.0f)}});
    player.wait(0.3f);
    player.picture("34-scrolled");
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().finishOn(SkinKind::kGun, 1) == 1);
    // Another section of weapons, and the ornaments.
    player.tap(-253.0f, 152.0f);
    player.picture("35-sections");
    player.tap(-253.0f, 192.0f + 68.4f * 4.5f);
    player.picture("36-shotguns");
    player.tap(-460.0f, 152.0f);
    finish(0);
    player.tap(-599.0f, 291.0f + 208.0f);
    player.picture("37-ornaments");
    player.tap(-599.0f, 825.0f);
    CHECK(game.save().charm == 1);
    // Hair, and a ride.
    page(1);
    player.wait(0.8f);
    player.tap(-385.0f, 499.0f);
    player.tap(-385.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kHair) == 1);
    page(4);
    player.wait(1.0f);
    player.picture("38-ride");
    // Backpack designs.
    page(5);
    item(1);
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kPack) == 1);
    player.picture("26-backpack-designs");
    item(0);
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kPack) == 0);
    back();
    CHECK(game.screen() == Screen::kLobby && game.popup() == Popup::kNone);

    // The first draw of a day is free, and the prize is kept.
    const int purse = game.save().coins;
    player.tap(left + 120.0f, 493.0f);
    CHECK(game.popup() == Popup::kLucky);
    player.picture("25-lucky-draw");
    player.tap(middle - 245.0f, 790.0f);
    CHECK(game.save().coins >= purse && game.save().lastFreeDraw >= 0);
    player.wait(0.9f);
    player.picture("39-star");
    player.wait(3.0f);
    player.picture("40-prize");
    player.tap(middle - 175.0f, 817.0f);
    // Ten draws are too expensive now.
    const int rest = game.save().coins;
    if (rest < LuckyDraw::kTen) {
        player.tap(middle + 125.0f, 790.0f);
        CHECK(game.save().coins == rest);
    }
    player.tap(left - 4.0f, 58.0f);
    CHECK(game.popup() == Popup::kNone);

    // Drop styles. Skies are free once the data is there.
    player.tap(left + 120.0f, 649.0f);
    player.wait(0.8f);
    player.picture("31-drop-style");
    back();
    player.tap(left + 120.0f, 571.0f);
    player.wait(0.8f);
    player.tap(-385.0f, 707.0f);
    player.tap(-385.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kSky) == 2);
    player.picture("07-sky");
    back();
    CHECK(game.screen() == Screen::kLobby);
    // Turn the event slides with a finger.
    player.frame({{PointerEvent::Type::kDown, 0, spot(-120.0f, 250.0f)}});
    for (int i = 1; i <= 8; ++i) {
        player.frame({{PointerEvent::Type::kMove, 0, spot(-120.0f - 25.0f * static_cast<float>(i), 250.0f)}});
    }
    player.picture("41-slide");
    player.frame({{PointerEvent::Type::kUp, 0, spot(-320.0f, 250.0f)}});
    player.wait(0.6f);
    CHECK(game.popup() == Popup::kNone);

    // The armory shows every section.
    player.tap(left + 120.0f, 337.0f);
    CHECK(game.popup() == Popup::kArmory);
    for (int section = 0; section < 10; ++section) {
        player.tap(middle - std::min(1500.0f, player.width() - 60.0f) * 0.5f + 100.0f, 161.0f + 73.6f * static_cast<float>(section));
        player.picture(("33-armory-" + std::to_string(section)).c_str());
    }
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kNone && game.screen() == Screen::kLobby);

    // Settings.
    player.tap(690.0f, 58.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.picture("09-settings");
    player.tap(middle - 83.0f, 204.0f);
    CHECK(game.fpsLimit() == 30);
    player.tap(middle + 260.0f, 204.0f);
    CHECK(game.fpsLimit() == 120);
    host.screenRate = 90;  // for example on another screen
    CHECK(game.fpsLimit() == 90);
    host.screenRate = 144;
    player.tap(middle + 375.0f, 204.0f);
    CHECK(game.fpsLimit() == 144 && game.save().fps == 0);
    player.tap(middle + 337.0f, 146.0f);
    CHECK(game.save().quality == 2);
    player.tap(middle - 45.0f, 146.0f);
    CHECK(game.save().quality == 3);  // finds the best by itself
    player.tap(middle + 337.0f, 146.0f);
    player.tap(middle - 45.0f, 262.0f);
    CHECK(game.save().sound == 0);
    player.tap(middle + 337.0f, 262.0f);
    CHECK(game.save().sound == 2);
    player.tap(middle - 45.0f, 378.0f);
    CHECK(game.save().bots == 0);
    player.tap(middle + 337.0f, 436.0f);
    CHECK(game.save().lookSpeed == 2);
    player.tap(middle + 3.0f, 320.0f);
    CHECK(!game.save().music);
    player.tap(middle + 280.0f, 320.0f);
    CHECK(game.save().music);
    player.tap(middle + 146.0f, 494.0f);
    CHECK(game.save().reloadStyle == 1);

    // Move the fire button, make it larger and more see-through.
    player.tap(middle + 146.0f, 668.0f);
    CHECK(game.popup() == Popup::kControls);
    const auto place = [&](float x, float y) {
        const float scale = static_cast<float>(kHeight) / 900.0f;
        return Point2{(x < 0.0f ? player.width() + x : x) * scale, y * scale};
    };
    player.frame({{PointerEvent::Type::kDown, 0, place(-286.0f, 606.0f)}});
    player.frame({{PointerEvent::Type::kMove, 0, place(-336.0f, 576.0f)}});
    player.frame({{PointerEvent::Type::kMove, 0, place(-386.0f, 546.0f)}});
    player.frame({{PointerEvent::Type::kUp, 0, place(-386.0f, 546.0f)}});
    const ControlLayout::Change& moved = game.save().controls.change(1);
    CHECK(std::fabs(moved.x + 100.0f) < 1.0f && std::fabs(moved.y + 60.0f) < 1.0f);
    player.tap(middle + 60.0f, 156.0f);
    CHECK(moved.scale > 1.1f && moved.scale < 1.5f);
    player.tap(middle - 60.0f, 216.0f);
    CHECK(moved.opacity > 0.2f && moved.opacity < 0.6f);
    CHECK(game.save().controls.change(2).isNormal());
    player.picture("30-edit-controls");
    player.tap(middle - 188.0f, 301.0f);
    CHECK(moved.isNormal());
    player.tap(middle + 188.0f, 301.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.tap(middle, 806.0f);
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

    // The waiting island: other players come, targets are there to practice.
    CHECK(game.screen() == Screen::kMatch);
    CHECK(game.match().phase() == Match::Phase::kWaiting);
    game.match().holdWaiting();
    player.wait(2.0f);
    game.match().lookTo(-0.5f, -0.12f);
    player.picture("11-waiting-island");
    const auto at = [](float x, float y) {
        const float scale = static_cast<float>(kHeight) / 900.0f;
        return Point2{x * scale, y * scale};
    };
    // Weapons: pick up, aim, shoot, reload, change, bag, grenade.
    Battle& battle = game.match().battle();
    CHECK(battle.bag().current() == Slot::kMelee);
    CHECK(battle.loot()[0].loot == Loot::kMainGun);
    const Vec3 rifle = battle.loot()[0].place;
    battle.bag().take(Loot::kBackpack, 3);
    battle.bag().take(Loot::kMainGun, 30);
    battle.bag().take(Loot::kSideGun, 12);
    battle.bag().take(Loot::kRifleAmmo, 60);
    battle.bag().take(Loot::kGrenade, 2);
    battle.bag().take(Loot::kMedkit, 1);
    CHECK(rifle.y > 0.0f);
    const Target target = battle.targets()[0];
    game.match().player().placeOnGround(game.waitingWorld(), target.place.x + std::sin(target.turn) * 9.0f,
                                        target.place.z - std::cos(target.turn) * 9.0f);
    player.wait(0.5f);
    const auto aimAt = [&](float height) {
        for (int i = 0; i < 25; ++i) {
            const Vec3 way = normalize(target.place + Vec3{0.0f, height, 0.0f} - game.match().eye());
            game.match().lookTo(std::atan2(way.x, -way.z), std::asin(way.y));
            player.frame();
        }
    };
    aimAt(1.0f);
    player.tap(-104.0f, 470.0f);
    aimAt(1.0f);
    player.picture("16-aiming");
    const Point2 fire = at(player.width() - 286.0f, 606.0f);
    player.frame({{PointerEvent::Type::kDown, 4, fire}});
    player.wait(0.15f);
    player.picture("17-shooting");
    player.wait(0.5f);
    player.frame({{PointerEvent::Type::kUp, 4, fire}});
    CHECK(battle.bag().loaded(Slot::kMain) < 27);
    CHECK(battle.knockedDown() == 1);
    player.tap(-104.0f, 470.0f);
    player.tap(-460.0f, 560.0f);
    CHECK(battle.bag().reloading());
    player.picture("18-reloading");
    player.wait(2.0f);
    CHECK(battle.bag().loaded(Slot::kMain) == 30);
    player.tap(-290.0f, 200.0f);
    CHECK(battle.bag().current() == Slot::kSide);
    player.tap(122.0f, 336.0f);
    CHECK(game.popup() == Popup::kBag);
    battle.bag().take(Loot::kDrink, 2);
    player.picture("19-bag");
    // Rifle ammo is the sixth tile: drop 30, then all of it.
    const float bag = middle - 590.0f;
    const auto tile = [&](int column, int row) {
        player.tap(bag + 326.0f + 80.0f + static_cast<float>(column) * 169.0f, 240.0f + static_cast<float>(row) * 149.0f);
    };
    tile(1, 1);
    const int rounds = battle.bag().spare(Slot::kMain);
    player.tap(bag + 400.0f, 840.0f);
    CHECK(battle.bag().spare(Slot::kMain) == rounds - 30);
    player.tap(bag + 130.0f, 840.0f);
    CHECK(battle.bag().spare(Slot::kMain) == 0);
    // Equip the rifle, change the design, look at the other pages.
    tile(1, 0);
    player.tap(bag + 160.0f, 716.0f);
    CHECK(battle.bag().current() == Slot::kMain);
    player.tap(bag + 1098.0f, 354.0f);
    player.picture("27-bag-character");
    player.tap(bag + 1098.0f, 504.0f);
    CHECK(game.popup() == Popup::kArmory);
    player.picture("28-armory-in-match");
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kBag);
    player.tap(bag + 1098.0f, 654.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.tap(middle, 806.0f);
    CHECK(game.popup() == Popup::kBag);
    player.tap(bag + 1130.0f, 60.0f);
    CHECK(game.popup() == Popup::kNone);
    // What was dropped is in the list. Take it back.
    CHECK(!battle.nearby().empty());
    player.picture("29-item-list");
    player.tap(-760.0f, 290.0f);
    CHECK(battle.bag().spare(Slot::kMain) >= rounds);  // practice also gives new rounds
    game.match().lookTo(0.0f, 0.25f);
    player.tap(-444.0f, 742.0f);
    CHECK(battle.bag().grenades() == 1);
    player.wait(3.0f);
    // A scope: looking through it, changing how much it enlarges.
    {
        Inventory& bag = game.match().battle().bag();
        bag.take(Loot::kMainGun, 30);
        bag.take(Loot::kScope, 2);
        bag.select(Slot::kMain);
        player.wait(0.4f);
        player.tap(-80.0f, 470.0f);
        player.wait(0.4f);
        CHECK(game.match().scoped() && bag.sight() == 2);
        player.picture("37-scope");
        player.tap(-190.0f, 440.0f);
        CHECK(bag.sight() == 0 && !game.match().scoped());
        player.tap(-190.0f, 440.0f);
        player.tap(-190.0f, 440.0f);
        CHECK(bag.sight() == 2);
        player.tap(-80.0f, 470.0f);
        player.wait(0.3f);
        CHECK(!game.match().scoped());
    }
    // Cars and motorcycles: get in, drive, honk, get out.
    for (const std::size_t number : {std::size_t{0}, std::size_t{1}}) {
        Match& match = game.match();
        const Vehicle& vehicle = match.vehicles()[number];
        const Vec3 start = vehicle.position();
        match.player().placeOnGround(game.waitingWorld(), start.x, start.z - vehicle.data().halfWidth - 0.7f);
        player.wait(0.2f);
        player.tap(-590.0f, 650.0f);
        CHECK(match.driving() == &vehicle);
        CHECK(match.player().travel() == Travel::kDriving);
        player.frame({{PointerEvent::Type::kDown, 1, at(270.0f, 690.0f)}});
        player.frame({{PointerEvent::Type::kMove, 1, at(270.0f, 570.0f)}});
        player.wait(1.6f);
        CHECK(vehicle.speed() > 6.0f);
        CHECK(length(match.player().position() - vehicle.position()) < 1.2f);
        player.picture(number == 0 ? "38-car" : "39-motorcycle");
        player.frame({{PointerEvent::Type::kUp, 1, at(270.0f, 570.0f)}});
        player.tap(-80.0f, 470.0f);
        // Rolls out by itself.
        player.wait(5.0f);
        player.tap(-74.0f, 620.0f);
        CHECK(match.driving() == nullptr);
        CHECK(match.player().travel() == Travel::kGround);
        CHECK(!vehicle.touches(match.player().position(), 1.8f, Player::kRadius * 0.5f));
        player.wait(0.3f);
    }
    // Lean to both sides and back.
    player.tap(60.0f + 178.0f, 344.0f);
    CHECK(game.match().lean() < -0.9f);
    player.tap(60.0f + 284.0f, 344.0f);
    CHECK(game.match().lean() > 0.9f);
    player.picture("32-lean");
    player.tap(60.0f + 284.0f, 344.0f);
    CHECK(std::fabs(game.match().lean()) < 0.1f);
    // A menu in the middle of a throw keeps the grenade.
    player.frame({{PointerEvent::Type::kDown, 4, at(player.width() - 444.0f, 742.0f)}});
    player.wait(0.2f);
    player.picture("20-throwing");
    game.backPressed();
    player.wait(0.2f);
    CHECK(game.popup() == Popup::kPause);
    player.frame({{PointerEvent::Type::kUp, 4, {}}});
    game.backPressed();
    player.wait(0.5f);
    CHECK(battle.bag().grenades() == 1);
    // Hurt, heal.
    battle.bag().hurt(100.0f);
    player.tap(122.0f, 458.0f);
    CHECK(battle.bag().healing());
    player.wait(1.0f);
    player.picture("33-healing");
    player.wait(2.0f);
    player.picture("34-healed");
    player.wait(0.4f);
    CHECK_NEAR(battle.bag().health(), 175.0f);

    // Out of the plane, down to the island.
    // START NOW ends the waiting. Nothing from the practice is kept.
    player.tap(middle, 196.0f);
    CHECK(game.match().phase() == Match::Phase::kPlaying);
    CHECK(!battle.bag().owns(Slot::kMain) && battle.bag().health() == Inventory::kFullHealth);
    CHECK(game.match().fightersAlive() == 32);
    player.keepAlive = true;  // bots may shoot during the next steps
    const Player& hero = game.match().player();
    CHECK(hero.travel() == Travel::kPlane);
    player.wait(8.0f);
    player.picture("12-plane");
    player.tap(-444.0f, 392.0f);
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
    player.tap(-116.0f, 780.0f);
    CHECK(hero.stance() == Stance::kCrouch);
    player.tap(-278.0f, 812.0f);
    CHECK(hero.stance() == Stance::kProne);
    player.picture("15-prone");
    player.tap(-98.0f, 620.0f);  // jump first gets up
    CHECK(hero.stance() == Stance::kStand);
    player.frame({{PointerEvent::Type::kDown, 3, at(player.width() - 98.0f, 620.0f)}});
    player.frame({{PointerEvent::Type::kUp, 3, {}}});
    CHECK(hero.travel() == Travel::kAir);
    player.wait(1.0f);

    // The big map, and pause with the way back to the lobby.
    player.tap(188.0f, 138.0f);
    CHECK(game.popup() == Popup::kMap);
    player.picture("21-map");
    player.tap(middle, 450.0f);
    CHECK(game.popup() == Popup::kNone);
    game.paused();
    CHECK(game.popup() == Popup::kPause);
    const Vec3 still = hero.position();
    player.wait(0.3f);
    CHECK_NEAR(hero.position().z, still.z);
    player.picture("22-pause");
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
    player.picture("23-match-restored");
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kNone);

    // Without health the match is over. PLAY AGAIN starts a new one.
    player.keepAlive = false;
    const int coins = game.save().coins;
    battle.bag().hurt(500.0f);
    player.wait(2.4f);
    CHECK(game.popup() == Popup::kOut);
    CHECK(!game.match().won() && game.match().rank() > 1);
    CHECK(game.save().coins > coins);
    player.picture("24-eliminated");
    player.tap(middle + 168.0f, 684.0f);
    CHECK(game.popup() == Popup::kNone);
    for (float t = 0.0f; t < 10.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }
    CHECK(game.screen() == Screen::kMatch);
    CHECK(!game.match().eliminated() && battle.bag().health() == Inventory::kFullHealth);
    // The last one on the island wins.
    player.tap(middle, 196.0f);
    game.match().player().placeOnGround(game.world(), 20.0f, 40.0f);
    player.keepAlive = true;
    player.wait(0.6f);
    CHECK(!game.match().won());
    for (Bot& bot : game.match().bots().list()) {
        bot.alive = false;
    }
    player.wait(1.0f);
    CHECK(game.match().won() && game.match().rank() == 1);
    player.picture("35-won");
    player.wait(3.0f);
    CHECK(game.popup() == Popup::kOut && game.save().wins == 1);
    player.picture("36-winner");
    player.tap(middle - 168.0f, 684.0f);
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
