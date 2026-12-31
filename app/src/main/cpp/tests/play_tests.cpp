// Plays through the menus with taps, checks what happens and saves a picture of every screen.
//   play_tests assets_folder pictures_folder
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The test of the effects looks inside.
#define private public
#include "game/game.h"
#include "scenes/props.h"
#undef private
#include "tests/check.h"

using namespace totoyo;

namespace {

constexpr int kWidth = 1310;
constexpr int kHeight = 600;
constexpr float kFrame = 1.0f / 30.0f;

class TestHost : public Host {
public:
    TestHost(std::string assets, std::string folder)
        : assets_(std::move(assets)), save_(folder + "/play_tests.save"), content_(folder + "/content") {
        std::remove(save_.c_str());
        std::remove((save_ + ".trying").c_str());
        std::filesystem::remove_all(content_);
    }

    std::vector<uint8_t> loadAsset(const char* name) override {
        std::ifstream file(assets_ + "/" + name, std::ios::binary);
        std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
        if (bytes.empty() && !bare) {
            // The game data of the download, as if it was inside the app.
            std::ifstream data(assets_ + "/../../../../content/" + name, std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(data), {});
        }
        return bytes;
    }
    std::string saveFile() const override { return save_; }
    std::string contentFolder() const override { return content_; }
    // What the downloader does at its end.
    void finishDownload() {
        std::filesystem::copy_file(content_ + "/available.txt", content_ + "/installed.txt", std::filesystem::copy_options::overwrite_existing);
        status.state = DownloadStatus::State::kReady;
        status.done = status.total;
    }
    DownloadStatus downloadStatus() const override { return status; }
    void startDownload() override { status.state = DownloadStatus::State::kRunning; }
    void pauseDownload() override { status.state = DownloadStatus::State::kPaused; }
    bool connectionCostsMoney() const override { return !wifi; }
    void lookForUpdate() override { ++looks; }
    AppUpdate appUpdate() const override { return app; }
    void lookForApp() override { ++appLooks; }
    void startApp() override { app.state = AppUpdate::State::kRunning; }
    void pauseApp() override { app.state = AppUpdate::State::kPaused; }
    void installApp() override { app.state = allowed ? AppUpdate::State::kInstalling : AppUpdate::State::kAllow; }
    AppUpdate app;
    int appLooks = 0;
    bool allowed = false;
    int fastestScreen() const override { return screenRate; }
    int64_t today() const override { return day; }
    uint32_t randomSeed() const override { return 12345; }
    void quit() override { hasQuit = true; }
    void setMic(bool on) override { mic = on ? MicState::kAsking : MicState::kOff; }
    MicState micState() const override { return mic; }
    void micTake(std::vector<int16_t>* to, int* rate) override {
        *rate = 48000;
        for (int i = 0; i < 1600 && mic == MicState::kOn; ++i) {
            to->push_back(static_cast<int16_t>(8000.0 * std::sin(static_cast<double>(micAt++) * 0.03)));
        }
    }
    MicState mic = MicState::kOff;
    long micAt = 0;

    DownloadStatus status{DownloadStatus::State::kIdle, 0, 9437376, 3};
    // A server of the test: it keeps what the game sends, and the test writes the answers.
    NetStatus netStatus() const override { return {net, 24}; }
    bool netSend(const std::string& message) override {
        sent.push_back(message);
        return net == NetStatus::State::kOpen;
    }
    std::vector<std::string> netTake() override { return std::exchange(answers, {}); }
    bool hasSent(std::string_view words) {
        const bool found = std::any_of(sent.begin(), sent.end(), [&](const std::string& m) { return m.find(words) != std::string::npos; });
        sent.clear();
        return found;
    }

    NetStatus::State net = NetStatus::State::kNone;
    std::vector<std::string> sent;
    std::vector<std::string> answers;
    int screenRate = 144;
    int looks = 0;
    bool wifi = false;
    bool bare = false;  // only what is really inside the app
    int64_t day = 20820;
    bool hasQuit = false;

private:
    std::string assets_;
    std::string save_;
    std::string content_;
};

// A small but complete picture: PNG without compression.
std::vector<uint8_t> tinyPicture(uint32_t width, uint32_t height, uint8_t red) {
    std::vector<uint8_t> png{137, 80, 78, 71, 13, 10, 26, 10};
    const auto big = [](std::vector<uint8_t>& to, uint32_t v) {
        for (int k = 3; k >= 0; --k) {
            to.push_back(static_cast<uint8_t>(v >> (k * 8)));
        }
    };
    const auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        big(png, static_cast<uint32_t>(data.size()));
        std::vector<uint8_t> body(type, type + 4);
        body.insert(body.end(), data.begin(), data.end());
        uint32_t crc = 0xFFFFFFFFu;
        for (const uint8_t b : body) {
            crc ^= b;
            for (int k = 0; k < 8; ++k) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
        png.insert(png.end(), body.begin(), body.end());
        big(png, ~crc);
    };
    std::vector<uint8_t> head;
    big(head, width);
    big(head, height);
    head.insert(head.end(), {8, 2, 0, 0, 0});
    chunk("IHDR", head);
    std::vector<uint8_t> raw;
    for (uint32_t y = 0; y < height; ++y) {
        raw.push_back(0);
        for (uint32_t x = 0; x < width; ++x) {
            raw.insert(raw.end(), {red, static_cast<uint8_t>(60 + x * 20), static_cast<uint8_t>(120 + y * 20)});
        }
    }
    const auto size = static_cast<uint16_t>(raw.size());
    std::vector<uint8_t> packed{0x78, 0x01, 1, static_cast<uint8_t>(size), static_cast<uint8_t>(size >> 8), static_cast<uint8_t>(~size), static_cast<uint8_t>(~size >> 8)};
    packed.insert(packed.end(), raw.begin(), raw.end());
    uint32_t a = 1;
    uint32_t b = 0;
    for (const uint8_t v : raw) {
        a = (a + v) % 65521;
        b = (b + a) % 65521;
    }
    big(packed, b << 16 | a);
    chunk("IDAT", packed);
    chunk("IEND", {});
    return png;
}

// An update as it lies on the phone, so the test needs no server.
void makeUpdate(const std::string& folder, int revision, const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files) {
    std::filesystem::create_directories(folder);
    std::string list = "totoyo-content=1\nrevision=" + std::to_string(revision) + "\ntitle=Test update\nnews=A new island\n";
    int number = revision * 100;
    for (const auto& [name, bytes] : files) {
        char sum[65];
        std::snprintf(sum, sizeof(sum), "%064x", ++number);  // the real sums are checked by the downloader
        std::ofstream(folder + "/" + sum + ".bin", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        list += "file=" + std::string(sum) + " " + std::to_string(bytes.size()) + " " + name + "\n";
    }
    std::ofstream(folder + "/available.txt", std::ios::binary) << list;
}

std::vector<uint8_t> bytesOf(const std::string& text) { return {text.begin(), text.end()}; }

class Tester {
public:
    // The pictures at the start would lie over the lobby. They have their own test.
    Tester(Game& game, std::string folder) : game_(game), folder_(std::move(folder)) { game.adsDone_ = true; }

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
        savePicture(name);
    }
    // What is on the screen now.
    void savePicture(const std::string& name) {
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

// The app is small: its first start gets the data of the game.
static void firstStart(const std::string& assets, const std::string& folder) {
    using State = DownloadStatus::State;
    using Screen = Game::Screen;
    std::filesystem::remove_all(folder + "/first");
    std::filesystem::create_directories(folder + "/first");
    TestHost host(assets, folder + "/first");
    host.bare = true;
    host.wifi = false;
    host.status = {State::kIdle, 0, 0, 0};
    Game game(host);
    CHECK(newContext() && game.createGpu());
    Tester player(game, folder);
    const float middle = player.middle();
    player.wait(3.0f);
    CHECK(game.screen() == Screen::kLoading && host.looks == 0);
    player.wait(8.0f);
    player.picture("70-first-offline");
    CHECK(game.screen() == Screen::kLoading && host.looks > 0);
    const int looks = host.looks;
    player.tap(middle, 654.0f);
    CHECK(host.looks == looks + 1);
    // Mobile data is asked about, Wi-Fi is not.
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    std::ifstream names(assets + "/needed.txt");
    int64_t total = 0;
    for (std::string name; names >> name;) {
        std::ifstream data(assets + "/../../../../content/" + name, std::ios::binary);
        files.push_back({name, {std::istreambuf_iterator<char>(data), {}}});
        CHECK(!files.back().second.empty());
        total += static_cast<int64_t>(files.back().second.size());
    }
    makeUpdate(host.contentFolder(), 100001, files);
    player.wait(0.1f);
    game.releaseGpu();
    Game mobile(host);
    CHECK(newContext() && mobile.createGpu());
    Tester second(mobile, folder);
    host.status = {State::kIdle, 0, total, 100001};
    second.wait(3.0f);
    CHECK(host.status.state == State::kIdle);
    second.picture("71-first-mobile");
    second.tap(middle, 654.0f);
    CHECK(host.status.state == State::kRunning);
    host.status.done = total * 2 / 5;
    second.wait(1.2f);
    second.picture("72-first-running");
    // Away for a moment: it goes on by itself.
    host.status.state = State::kPaused;
    second.wait(2.0f);
    CHECK(host.status.state == State::kRunning);
    host.finishDownload();
    for (float t = 0.0f; t < 40.0f && mobile.screen() == Screen::kLoading; t += 0.2f) {
        second.wait(0.2f);
    }
    second.wait(0.6f);
    CHECK(mobile.screen() == Screen::kTitle && mobile.popup() == Game::Popup::kNone);
    second.picture("73-first-ready");
    // The next start needs nothing any more.
    mobile.releaseGpu();
    Game again(host);
    CHECK(newContext() && again.createGpu());
    Tester third(again, folder);
    for (float t = 0.0f; t < 40.0f && again.screen() == Screen::kLoading; t += 0.2f) {
        third.wait(0.2f);
    }
    CHECK(again.screen() == Screen::kTitle);
}

// A new version of the app: offered, downloaded, paused for a match, installed, and one that is needed.
static void appUpdate(const std::string& assets, const std::string& folder) {
    using State = AppUpdate::State;
    using Screen = Game::Screen;
    using Popup = Game::Popup;
    TestHost host(assets, folder);
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    host.app = {State::kAvailable, 0, 100000000, "0.99.0", false, false, "", {"Download new versions inside the game", "New update screen with light and sparks", "Fixes and more speed"}};
    Game game(host);
    CHECK(newContext() && game.createGpu());
    Tester player(game, folder);
    const float middle = player.middle();
    for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.wait(1.0f);
    CHECK(game.screen() == Screen::kTitle && game.popup() == Popup::kAppUpdate);
    player.picture("80-app-found");
    // Later: not again by itself, but with the button.
    const float buttons = 809.0f;
    player.tap(middle - 206.0f, buttons);
    player.wait(0.5f);
    CHECK(game.popup() == Popup::kNone);
    player.picture("81-app-title");
    player.tap(2.0f * middle - 262.0f - 24.0f, 780.0f);
    CHECK(game.popup() == Popup::kAppUpdate);
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kRunning);
    for (int i = 0; i < 90; ++i) {
        host.app.done = std::min<int64_t>(host.app.total, host.app.done + 460000);
        player.frame();
    }
    player.picture("82-app-running");
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kPaused);
    player.wait(0.4f);
    player.picture("83-app-paused");
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kRunning);
    player.tap(middle - 206.0f, buttons);
    CHECK(game.popup() == Popup::kNone && host.app.state == State::kRunning);
    // A match has the connection for itself.
    player.tap(middle, 690.0f);
    player.wait(0.6f);
    CHECK(game.screen() == Screen::kLobby);
    player.tap(-220.0f, 775.0f);
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.1f) {
        player.wait(0.1f);
    }
    CHECK(game.screen() == Screen::kMatch && host.app.state == State::kPaused);
    player.wait(0.5f);
    CHECK(game.popup() == Popup::kNone);
    game.backPressed();
    player.wait(0.2f);
    player.tap(middle, 598.0f);
    player.wait(1.0f);
    CHECK(game.screen() == Screen::kLobby && host.app.state == State::kRunning && game.popup() == Popup::kNone);
    host.app.done = host.app.total;
    host.app.state = State::kChecking;
    player.wait(0.3f);
    host.app.state = State::kReady;
    player.wait(0.35f);
    CHECK(game.popup() == Popup::kAppUpdate);
    player.picture("84-app-ready");
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kAllow);
    player.wait(0.2f);
    player.picture("85-app-allow");
    host.allowed = true;
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kInstalling);
    player.wait(0.2f);
    player.picture("86-app-installing");
    host.app.state = State::kFailed;
    host.app.done = 38000000;
    host.app.problem = "net";
    player.wait(1.0f);
    player.picture("87-app-failed");
    player.tap(middle + 246.0f, buttons);
    CHECK(host.app.state == State::kRunning);
    // One that is needed cannot be closed, only the game can.
    host.app.must = true;
    player.wait(0.3f);
    player.picture("88-app-needed");
    player.tap(middle - 206.0f, buttons);
    CHECK(game.popup() == Popup::kQuit);
    player.tap(middle + 160.0f, 610.0f);
    player.wait(0.3f);
    CHECK(game.popup() == Popup::kAppUpdate && !host.hasQuit);
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kQuit);
    player.tap(middle + 160.0f, 610.0f);
    player.wait(0.3f);
    // From Google Play: no size at first, no pause.
    host.app = {State::kRunning, 0, 0, "", false, true, "", {}};
    player.wait(0.1f);
    player.tap(middle, buttons);
    CHECK(game.popup() == Popup::kNone);
    player.tap(-(70.0f + 2.0f * 74.0f - 31.0f), 49.0f);
    CHECK(game.popup() == Popup::kAppUpdate);
    player.picture("89-app-play");
    // Taken back on the server.
    host.app = {};
    player.wait(0.2f);
    CHECK(game.popup() == Popup::kNone);
}

// Effects that are code: skins, the wheel and the boxes. Also what happens with code that does not work.
static void codeEffects(const std::string& assets, const std::string& folder) {
    using Screen = Game::Screen;
    TestHost host(assets, folder);
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    const std::string content = assets + "/../../../../content/";
    const auto read = [](const std::string& path) {
        std::ifstream file(path, std::ios::binary);
        return std::vector<uint8_t>{std::istreambuf_iterator<char>(file), {}};
    };
    std::vector<std::string> names;
    for (const auto& file : std::filesystem::directory_iterator(content + "effects")) {
        names.push_back(file.path().stem().string());
        files.push_back({"effects/" + names.back() + ".txt", read(file.path().string())});
    }
    std::vector<uint8_t> catalog = read(content + "catalog.txt");
    const std::string more = "\n[finish]\nid=broken\nname=Broken\nquality=epic\npattern=code\neffect=broken\nmain=#30A050\n[finish]\nid=nofile\nname=No File\nquality=epic\npattern=code\neffect=nofile\n";
    catalog.insert(catalog.end(), more.begin(), more.end());
    files.push_back({"catalog.txt", catalog});
    files.push_back({"effects/broken.txt", bytesOf("size=128\n--- paint\nvec4 paint(vec2 p, float t, float k) { return nonsense; }\n")});
    makeUpdate(host.contentFolder(), 7, files);
    host.finishDownload();
    Game game(host);
    CHECK(newContext() && game.createGpu());
    Tester player(game, folder);
    for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.wait(0.6f);
    CHECK(kFinishes.find("phoenixfire") < kFinishes.size() && kFinishes.find("broken") < kFinishes.size() && kFinishes.find("nofile") == kFinishes.size());
    LiveEffects& live = game.gpu_->scene.live();
    CHECK(!names.empty());
    for (const std::string& name : names) {
        const bool paints = live.picture(name, &host, {}, 0.5f) != 0;
        if (!paints) {
            std::fprintf(stderr, "%s does not paint\n", name.c_str());
        }
        CHECK(paints);
    }
    CHECK(live.picture("broken", &host, {}, 0.0f) == 0 && live.picture("nofile", &host, {}, 0.0f) == 0);
    CHECK(glGetError() == GL_NO_ERROR);
    player.tap(player.middle(), 690.0f);
    player.wait(0.6f);
    CHECK(game.screen() == Screen::kLobby);
    for (const char* id : {"phoenixfire", "starriver", "thunderlord", "liquidgold", "sakurawind", "neonrain", "broken"}) {
        game.save_.bought.insert(std::string("finish/") + id);
        game.goTo(std::string("finish/") + id);
        player.wait(1.2f);
        player.picture((std::string("90-code-") + id).c_str());
        CHECK(glGetError() == GL_NO_ERROR);
    }
    // The same on the clothes, and with a shot.
    for (const char* id : {"starriver", "phoenixfire"}) {
        game.save_.bought.insert("finish/x");
        game.openWardrobe(Game::Wardrobe::kOutfits);
        game.save_.skins["outfit/" + std::string(kOutfits[game.save_.wornOn(Shelf::kOutfit)].id)] = kFinishes.find(id);
        player.wait(1.0f);
        player.picture((std::string("91-body-") + id).c_str());
    }
    // Every look of the wheel and the boxes.
    game.openWardrobe(Game::Wardrobe::kClosed);
    host.net = NetStatus::State::kOpen;
    player.wait(0.2f);
    const char* wheels[] = {R"({"shape":"pie","face":"mandala","back":"portal","win":"firework","rim":"#FFE08A","deep":"#7A2A9C","hub":"#E040A0","lamp":"#58D0FF","motion":"bounce","seconds":2})",
                            R"({"shape":"petals","back":"godrays","rim":"#FFD0E8","deep":"#8A2A5C","hub":"#FF6AA8","lamp":"#FF4A90","motion":"steps","seconds":2})",
                            R"({"shape":"round","back":"starriver","rim":"#A8ECFF","deep":"#123A7A","hub":"#3AA0FF","lamp":"#58D0FF","motion":"back","seconds":2})",
                            R"({"shape":"star","motion":"turbo","seconds":2})"};
    game.online_.in_ = true;
    game.online_.me_ = Json::parse(R"({"t":"me","id":7,"name":"Tester"})");
    game.accountId_ = 7;
    int n = 0;
    for (const char* style : wheels) {
        game.online_.cfg_ = Json::parse(std::string(R"({"t":"cfg","wheel":{"on":true,"money":"coins","one":200,"prizes":[{"k":"coins","n":50,"w":30},{"k":"diamonds","n":2,"w":16},{"k":"finish/phoenixfire","n":0,"w":2},{"k":"coins","n":150,"w":22},{"k":"finish/sakura","n":0,"w":6},{"k":"hair/flame","n":0,"w":8},{"k":"diamonds","n":20,"w":3},{"k":"finish/galaxy","n":0,"w":3}],"style":)") + style + "}}");
        game.goTo("wheel");
        player.wait(0.6f);
        game.showWins(Json::parse(R"({"slot":2,"list":[{"k":"finish/phoenixfire","c":0,"f":true}]})"));
        player.wait(0.5f);
        player.picture((std::string("92-wheel-") + std::to_string(n)).c_str());
        float turned = -10.0f;
        for (int i = 0; i < 120 && game.wheelTurn_ >= 0.0f && game.wheelTurn_ < 2.1f; ++i) {
            player.frame();
            turned = game.wheelAt_;
        }
        CHECK(std::fabs(turned - game.wheelTo_) < 0.001f);
        player.wait(1.4f);
        player.picture((std::string("93-win-") + std::to_string(n++)).c_str());
        game.wins_.clear();
    }
    n = 0;
    for (const char* style : {R"({"box":"lantern","open":"spin","back":"godrays","win":"firework"})", R"({"box":"lotus","open":"float","face":"portal"})", R"({"box":"egg","open":"burst","back":"portal"})", R"({"box":"crystal","open":"shake","back":"starriver"})"}) {
        game.online_.cfg_ = Json::parse(std::string(R"({"t":"cfg","boxes":[{"id":"1","name":"Secret Box","color":"#d04a78","one":300,"money":"coins","on":true,"prizes":[{"k":"coins","n":50,"w":30},{"k":"finish/thunderlord","n":0,"w":2}],"style":)") + style + "}]}");
        game.goTo("box");
        player.wait(0.5f);
        game.asked_ = 4.0f;
        player.wait(0.6f);
        player.picture((std::string("94-box-") + std::to_string(n++)).c_str());
    }
    CHECK(glGetError() == GL_NO_ERROR);
}

static void gunInMatch(Game& game, Tester& player, std::size_t finish, const std::string& name, Loot loot);

// What an update of the data alone can bring: a weapon with its own model and flames, a box with its own pictures and
// show, a slide with an effect. The files come from the admin page.
static void playData(const std::string& assets, const std::string& folder, const std::string& data) {
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    // data is the folder "published" of a server, as phones download it.
    std::filesystem::create_directories(host.contentFolder());
    for (const auto& file : std::filesystem::directory_iterator(data)) {
        std::filesystem::copy_file(file.path(), host.contentFolder() + "/" + (file.path().extension() == ".txt" ? "installed.txt" : file.path().filename().string()), std::filesystem::copy_options::overwrite_existing);
    }
    Game game(host);
    CHECK(newContext() && game.createGpu());
    CHECK(game.content().isOpen());
    std::string art[2];
    for (const Content::File& file : game.content().list().files) {
        if (file.name.rfind("pictures/box-", 0) == 0) {
            art[art[0].empty() ? 0 : 1] = file.name;
        }
    }
    CHECK(!art[0].empty() && !art[1].empty());
    Tester player(game, folder);
    for (float t = 0.0f; t < 40.0f && game.screen() == Game::Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    game.popup_ = Game::Popup::kNone;
    game.go(Game::Screen::kLobby);
    player.wait(1.0f);
    CHECK(game.screen() == Game::Screen::kLobby);
    game.popup_ = Game::Popup::kNone;
    std::size_t gun = 0;
    for (std::size_t i = 0; i < kFinishes.size(); ++i) {
        gun = kFinishes[i].body == kFileBody && std::string(kFinishes[i].model) != "khmerdragon" && kFinishes[i].fits == 1 ? i : gun;
    }
    CHECK(gun > 0);
    const Finish& finish = kFinishes[gun];
    std::printf("weapon %s: %s, flames %d, fits %x\n", finish.id, finish.model, finish.flames ? 1 : 0, finish.fits);
    for (const Finish& one : kFinishes) {
        if (one.body != kFileBody) {
            continue;
        }
        const int id = GearModels::shownOn(&one);
        for (int i = 0; i < 300 && !GearModels::fromFile(id, &one); ++i) {
            player.frame();
        }
        CHECK(GearModels::fromFile(id, &one));
        std::printf("%s is a %s\n", one.id, gunOf(id).name);
    }
    game.save_.bought.insert(std::string("finish/") + finish.id);
    game.goTo(std::string("finish/") + finish.id);
    player.wait(1.5f);
    player.picture("98-data-wardrobe");
    game.openWardrobe(Game::Wardrobe::kClosed);
    host.net = NetStatus::State::kOpen;
    player.wait(0.2f);
    game.online_.in_ = true;
    game.online_.me_ = Json::parse(R"({"t":"me","id":7,"name":"Tester"})");
    game.accountId_ = 7;
    game.online_.cfg_ = Json::parse(std::string(R"({"t":"cfg","appSlides":false,"slides":[{"title":"New gun","small":"ONLY DATA","button":"LOOK","go":"box/two","picture":"","item":"finish/)") + finish.id +
        R"(","color":"#ff7a1c","effect":"portal"}],"boxes":[{"id":"one","name":"One","color":"#22aa55","one":5,"money":"coins","on":true,"prizes":[{"k":"coins","n":1,"w":1}]},)" +
        R"({"id":"two","name":"Own Box","color":"#ff5a28","one":300,"money":"diamonds","on":true,"prizes":[{"k":"coins","n":50,"w":30},{"k":"finish/)" + finish.id +
        R"(","n":0,"w":2}],"style":{"box":"chest","open":"float","picture":")" + art[0] + R"(","opened":")" + art[1] + R"(","layers":["rings","dragons","petals","coins","fire"],"show":"portal","time":4}}]})");
    player.wait(1.0f);
    player.picture("98-data-slide");
    game.goTo("box/two");
    CHECK(game.box_ == 1);
    player.wait(0.6f);
    player.picture("98-data-box");
    game.showWins(Json::parse(std::string(R"({"list":[{"k":"finish/)") + finish.id + R"(","c":0,"f":true}]})"));
    int shot = 0;
    for (const float at : {1.6f, 3.4f, 6.2f}) {
        while (game.luckyTime_ < at) {
            player.frame();
        }
        CHECK(game.luckyFlash_ == (at > 4.0f));
        player.picture(("98-data-open" + std::to_string(shot++)).c_str());
    }
    CHECK(game.pictureNamed(art[0]) != 0);
    game.wins_.clear();
    // A name of something that is not there does no harm.
    game.goTo("box/nothing");
    CHECK(game.pictureNamed("pictures/none.png") == 0);
    game.popup_ = Game::Popup::kNone;
    game.goTo("lucky");
    game.popup_ = Game::Popup::kNone;
    host.net = NetStatus::State::kNone;
    game.accountId_ = 0;
    game.online_.in_ = false;
    gunInMatch(game, player, gun, "99-data", Loot::kMainGun);
    CHECK(glGetError() == GL_NO_ERROR);
}

// The weapon in the hands on the home screen, and the first one after the jump from the ship.
// The pictures that open when the game starts: those of the app, and those of a server.
static void playAds(const std::string& assets, const std::string& folder) {
    using Screen = Game::Screen;
    using Popup = Game::Popup;
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    makeUpdate(host.contentFolder(), 3, {{"pictures/ad-back.png", tinyPicture(64, 32, 90)}, {"pictures/ad-figure.png", tinyPicture(24, 40, 200)}});
    std::filesystem::copy_file(host.contentFolder() + "/available.txt", host.contentFolder() + "/installed.txt", std::filesystem::copy_options::overwrite_existing);
    const auto toLobby = [&](Game& game, Tester& player) {
        for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
            player.wait(0.2f);
        }
        game.popup_ = Popup::kNone;
        game.adsDone_ = false;
        game.go(Screen::kLobby);
    };
    const auto untilOpen = [&](Game& game, Tester& player) {
        for (float t = 0.0f; t < 14.0f && (game.popup() != Popup::kAd || game.adTime_ < 0.0f); t += 0.1f) {
            player.frame({}, false, 0.1f);
        }
        return game.popup() == Popup::kAd;
    };
    // The card: its cross and its button.
    const auto cross = [](Tester& player) { return player.middle() + std::min(1220.0f, player.width() - 90.0f) * 0.5f; };
    {
        Game game(host);
        CHECK(newContext() && game.createGpu());
        Tester player(game, folder);
        toLobby(game, player);
        CHECK(untilOpen(game, player));
        CHECK(game.ads_.size() == 2 && game.poster_.picture != 0);
        int shot = 0;
        for (const float at : {0.25f, 0.55f, 0.8f, 1.9f, 3.2f}) {
            while (game.adTime_ < at) {
                player.frame();
            }
            player.picture(("96-ad-gun" + std::to_string(shot++)).c_str());
        }
        // The next one after the cross.
        player.tap(cross(player), 134.0f);
        CHECK(untilOpen(game, player) && game.ad_ == 1);
        shot = 0;
        for (const float at : {0.3f, 0.8f, 1.7f, 2.6f, 3.9f}) {
            while (game.adTime_ < at) {
                player.frame();
            }
            player.picture(("96-ad-skin" + std::to_string(shot++)).c_str());
        }
        // The screen goes away and comes back: the picture is made again.
        game.releaseGpu();
        CHECK(newContext() && game.createGpu());
        player.wait(4.0f);
        CHECK(untilOpen(game, player) && game.poster_.picture != 0);
        player.tap(cross(player) - 200.0f, 575.0f);
        CHECK(game.popup() == Popup::kNone && game.adsDone_ && game.wardrobe_ != Game::Wardrobe::kClosed);
        player.wait(1.0f);
        player.picture("96-ad-look");
        CHECK(game.adsNow().empty());  // the ones of the app come once a day
        const SaveData read = SaveData::fromText(game.save_.toText());
        CHECK(read.adsUntil == game.save_.adsUntil && read.adsUntil.size() == 2);
        game.openWardrobe(Game::Wardrobe::kClosed);
        game.releaseGpu();
    }
    {
        Game game(host);
        CHECK(newContext() && game.createGpu());
        CHECK(game.content().isOpen());
        Tester player(game, folder);
        const auto server = [&](const char* text) {
            game.online_.cfg_ = Json::parse(text);
            game.ads_.clear();
            game.ad_ = 0;
        };
        server(R"({"t":"cfg","appAds":true,"ads":[
            {"id":"a1","title":"Sakura Night With A Very Long Name","small":"ONLY TODAY","text":"All of it in the wheel","button":"SPIN","go":"wheel","picture":"pictures/ad-back.png","figure":"pictures/ad-figure.png","motion":"flip","color":"#ff5a90","layers":["petals","bolts","coins","fire","snow","stars"],"wind":1,"every":"start","effect":"none"},
            {"id":"a2","title":"","small":"","text":"","button":"","go":"box/none","picture":"pictures/ad-back.png","figure":"","motion":"zoom","color":"#22aaff","every":"once"},
            {"id":"a3","title":"Not here yet","picture":"pictures/none.png","figure":"","item":"","every":"start"},
            {"id":"a4","title":"Dragon Wings","small":"NEW","button":"GO","go":"finish/khmerdragon","item":"pack/dragon","motion":"drop","every":"day","color":"bad"}]})");
        CHECK(game.adsNow().size() == 3);  // the third is not on this phone, and both of the app were seen today
        toLobby(game, player);
        for (int i = 0; i < 3; ++i) {
            CHECK(untilOpen(game, player) && game.ad_ == static_cast<std::size_t>(i));
            for (const float at : {0.35f, 1.6f}) {
                while (game.adTime_ < at) {
                    player.frame();
                }
                player.picture(("96-ad-own" + std::to_string(i) + (at > 1.0f ? "b" : "a")).c_str());
            }
            if (i == 1) {
                game.backPressed();  // the back key is the cross
                player.wait(0.1f);
            } else if (i == 2) {
                player.tap(player.middle() - 100.0f, 824.0f);
                CHECK(game.save_.adsUntil.count("") == 1);
                player.picture("96-ad-rest");
                player.tap(cross(player), 134.0f);
            } else {
                player.tap(cross(player), 134.0f);
            }
        }
        player.wait(1.0f);
        CHECK(game.popup() == Popup::kNone && game.adsDone_);
        CHECK(game.adsNow().empty());
        game.save_.adsUntil.erase("");
        CHECK(game.adsNow().size() == 1);  // only the one of every start
        // Nothing opens in a match or after it.
        game.adsDone_ = false;
        game.go(Screen::kMatchLoading);
        player.wait(1.0f);
        CHECK(game.adsDone_ && game.popup() != Popup::kAd);
    }
    CHECK(glGetError() == GL_NO_ERROR);
}

static void playHold(const std::string& assets, const std::string& folder) {
    using Screen = Game::Screen;
    using Popup = Game::Popup;
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, folder);
    for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    game.go(Screen::kLobby);
    player.wait(1.6f);
    game.popup_ = Popup::kNone;
    CHECK(game.save_.hold == 0);
    const std::size_t royal = kFinishes.find("khmerdragon");
    game.save_.bought.insert("finish/khmerdragon");
    game.save_.setFinish(SkinKind::kGun, kDragonId, royal);
    game.refreshPictures();
    player.tap(player.middle() + 230.0f, 765.0f);
    CHECK(game.popup() == Popup::kHold);
    player.wait(1.0f);
    player.picture("97-hold-choose");
    // The second place is the Dragon AR.
    const float width = std::min(1560.0f, player.width() - 60.0f);
    const float cell = (width - 36.0f - 48.0f) / 7.0f + 8.0f;
    const float left = (player.width() - width) * 0.5f + 18.0f + cell * 0.5f;
    player.tap(left + cell, 160.0f);
    CHECK(game.popup() == Popup::kNone && game.save_.hold == kDragonId);
    player.wait(2.6f);
    player.picture("97-hold-rifle");
    CHECK(SaveData::fromText(game.save_.toText()).hold == kDragonId && SaveData::fromText("hold=999\n").hold == static_cast<int>(kGunCount) - 1);
    for (const int id : {kViperId, 3, 21, 24, kDualId}) {
        game.holdAtHome(id);
        player.wait(1.6f);
        player.picture(("97-hold-" + std::to_string(id)).c_str());
    }
    // From the page of the weapons.
    game.openWardrobe(Game::Wardrobe::kGuns);
    game.chooseItem(13);
    player.wait(1.2f);
    player.picture("97-hold-wardrobe");
    game.openWardrobe(Game::Wardrobe::kClosed);
    game.holdAtHome(kDragonId);
    game.save_.teamSize = 1;
    game.go(Screen::kMatchLoading);
    player.wait(1.0f);
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }
    Match& match = game.match();
    match.holdWaiting(0.0f);
    for (int i = 0; i < 60 && match.phase_ != Match::Phase::kPlaying; ++i) {
        player.wait(0.1f);
    }
    game.popup_ = Popup::kNone;
    CHECK(match.player().travel() == Travel::kPlane && match.battle().bag().count(Loot::kMainGun) == 0);
    for (int i = 0; i < 200 && !match.canJumpOut(); ++i) {
        player.wait(0.2f);
    }
    player.tap(-140.0f, 560.0f);
    for (int i = 0; i < 40 && match.player().travel() == Travel::kPlane; ++i) {
        player.wait(0.5f);
    }
    player.wait(0.5f);
    const Inventory& bag = match.battle().bag();
    CHECK(bag.gun() == kDragonId && bag.current() == Slot::kMain && bag.loaded(Slot::kMain) == 30 && bag.spare(Slot::kMain) == 120);
    player.picture("97-start-air");
    for (int i = 0; i < 400 && match.player().travel() != Travel::kGround && match.player().travel() != Travel::kSwimming; ++i) {
        player.wait(0.2f);
    }
    match.player().placeOnGround(game.world(), 60.0f, 60.0f);
    player.wait(1.2f);
    player.picture("97-start-ground");
    CHECK(bag.gun() == kDragonId);
    int armed = 0, jumped = 0;
    for (const Bot& bot : match.bots().list()) {
        const bool out = bot.body.travel() != Travel::kPlane;
        jumped += out ? 1 : 0;
        armed += out && bot.armed() ? 1 : 0;
    }
    std::printf("%d of 31 have jumped, %d have a weapon\n", jumped, armed);
    CHECK(jumped > 5 && armed == jumped);
    CHECK(glGetError() == GL_NO_ERROR);
}

// Every way to open a lucky box, step by step.
static void playBoxes(const std::string& assets, const std::string& folder) {
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, folder);
    for (float t = 0.0f; t < 40.0f && game.screen() == Game::Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.tap(player.middle(), 690.0f);
    player.wait(0.6f);
    host.net = NetStatus::State::kOpen;
    player.wait(0.2f);
    game.online_.in_ = true;
    game.online_.me_ = Json::parse(R"({"t":"me","id":7,"name":"Tester"})");
    game.accountId_ = 7;
    const char* const looks[][6] = {{"naga", "dragon", "#1e50e0", "finish/khmerdragon", "thunder", "firework"}, {"temple", "unlock", "#d08a2c", "finish/nagaak", "", "mandala"},
                                    {"lotus", "float", "#ff7ab8", "outfit/sakura", "sakurawind", ""}, {"crystal", "unlock", "#3ac0ff", "finish/galaxy", "starriver", ""},
                                    {"egg", "burst", "#ff5a28", "hair/rose", "", "firework"}, {"lantern", "spin", "#8a5aff", "coins", "", ""}, {"chest", "shake", "#a24ae0", "coins", "", ""}};
    std::string list;
    for (const auto& look : looks) {
        list += std::string(list.empty() ? "" : ",") + R"({"id":")" + look[0] + R"(","name":"Box )" + look[0] + R"(","color":")" + look[2] + R"(","one":300,"money":"diamonds","on":true,"prizes":[{"k":"coins","n":50,"w":30},{"k":")" + look[3] + R"(","n":90,"w":2}],"style":{"box":")" + look[0] + R"(","open":")" + look[1] + R"(","back":")" + look[4] + R"(","win":")" + look[5] + R"("}})";
    }
    game.online_.cfg_ = Json::parse(R"({"t":"cfg","boxes":[)" + list + "]}");
    CHECK(game.online_.cfg()["boxes"].list().size() == std::size(looks));
    for (std::size_t i = 0; i < std::size(looks); ++i) {
        game.goTo("box");
        game.box_ = static_cast<int>(i);
        player.wait(0.5f);
        const std::string name = "97-" + std::string(looks[i][0]) + "-";
        player.picture((name + "0").c_str());
        game.showWins(Json::parse(std::string(R"({"list":[{"k":")") + looks[i][3] + R"(","c":90,"f":true}]})"));
        int shot = 1;
        for (const float at : {0.7f, 1.35f, 1.95f, 2.4f, 3.6f, 4.6f}) {
            while (game.luckyTime_ < at && !game.wins_.empty()) {
                player.frame();
            }
            player.picture((name + std::to_string(shot++)).c_str());
        }
        CHECK(game.wins_.size() == 1);
        // A tap jumps over the show.
        game.showWins(Json::parse(R"({"list":[{"k":"coins","c":90,"f":true}]})"));
        player.wait(0.3f);
        player.tap(player.middle(), 300.0f);
        CHECK(game.luckyTime_ >= 2.9f);
        game.wins_.clear();
    }
    CHECK(glGetError() == GL_NO_ERROR);
}

// A finish on every weapon in a match: in the hands, on the back, while it is loaded and through the sight.
static void gunInMatch(Game& game, Tester& player, std::size_t finish, const std::string& name, Loot loot) {
    using Popup = Game::Popup;
    using Screen = Game::Screen;
    for (int id = 1; id < static_cast<int>(kGunCount); ++id) {
        game.save_.setFinish(SkinKind::kGun, static_cast<std::size_t>(id), finish);
    }
    game.save_.teamSize = 1;
    game.go(Screen::kMatchLoading);
    player.wait(1.0f);
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }
    Match& match = game.match();
    match.holdWaiting(0.0f);
    for (int i = 0; i < 60 && match.phase_ != Match::Phase::kPlaying; ++i) {
        player.wait(0.1f);
    }
    game.popup_ = Popup::kNone;
    for (Bot& bot : match.bots().list()) {
        bot.alive = &bot == &match.bots().list()[0];
        bot.body.placeOnGround(game.world(), 300.0f, 300.0f);
    }
    match.player().placeOnGround(game.world(), 60.0f, 60.0f);
    Battle& battle = match.battle();
    battle.bag().take(Loot::kBackpack, 3);
    battle.bag().take(loot, 30);
    battle.bag().take(Loot::kRifleAmmo, 90);
    player.wait(0.8f);
    player.picture((name + "-hands").c_str());
    player.tap(-104.0f, 470.0f);
    player.wait(0.8f);
    player.picture((name + "-aim").c_str());
    const Point2 fire{(player.width() - 286.0f) / 900.0f * kHeight, 606.0f / 900.0f * kHeight};
    player.frame({{PointerEvent::Type::kDown, 4, fire}});
    player.wait(0.45f);
    player.picture((name + "-shot").c_str());
    player.frame({{PointerEvent::Type::kUp, 4, fire}});
    CHECK(battle.bag().loaded(Slot::kMain) < 30);
    player.tap(-104.0f, 470.0f);
    player.tap(-460.0f, 560.0f);
    CHECK(battle.bag().reloading());
    player.wait(0.7f);
    player.picture((name + "-reload").c_str());
    CHECK(glGetError() == GL_NO_ERROR);
}

// The painted rifle: large from all sides, in the wardrobe, in the hands and in a match.
static void playRoyal(const std::string& assets, const std::string& folder) {
    using Popup = Game::Popup;
    using Screen = Game::Screen;
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    host.status = {DownloadStatus::State::kIdle, 0, 0, 0};
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, folder);
    for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    const std::size_t royal = kFinishes.find("khmerdragon");
    CHECK(royal < kFinishes.size() && kFinishes[royal].onlyDrawn());
    const Finish* finish = &kFinishes[royal];
    for (int i = 0; i < 200 && !GearModels::fromFile(kDragonId, finish); ++i) {
        player.frame();
    }
    CHECK(GearModels::fromFile(kDragonId, finish) && !GearModels::fromFile(kViperId, finish) && GearModels::paintOf(kDragonId, finish) == nullptr);
    SceneRenderer& renderer = game.gpu_->scene;
    const GearModels& gear = game.gpu_->match.battle.gear;
    // turn, nod, lod, with the magazine
    const float views[][4] = {{1.5707963f, 0.0f, 0.0f, 1.0f}, {-1.5707963f, 0.0f, 0.0f, 1.0f}, {0.8f, 0.25f, 0.0f, 1.0f}, {2.5f, 0.35f, 0.0f, 0.0f}, {0.9f, 0.2f, 1.0f, 1.0f}, {0.9f, 0.2f, 2.0f, 1.0f}};
    for (std::size_t i = 0; i < std::size(views); ++i) {
        const auto& v = views[i];
        Environment light = props::environmentFor(0);
        light.skyLow = {0.10f, 0.08f, 0.20f};
        light.fogStart = 500.0f;
        light.fogEnd = 900.0f;
        Camera camera;
        camera.verticalDegrees = 20.0f;
        camera.eye = {0.0f, std::sin(v[1]) * 2.0f, std::cos(v[1]) * 2.0f};
        renderer.begin(camera, light, player.width() / 900.0f, 2.0f + static_cast<float>(i));
        glViewport(0, 0, kWidth, kHeight);
        renderer.startPicture();
        const Mat4 at = Mat4::scaling({1.45f, 1.45f, 1.45f}) * Mat4::rotationY(v[0]) * Mat4::translation({0.0f, 0.02f, -0.147f});
        gear.drawFile(renderer, finish, at, v[3] > 0.0f ? &at : nullptr, nullptr, true, static_cast<int>(v[2]), 1.0f, 0.0f);
        renderer.drawSparks();
        player.savePicture("95-royal-" + std::to_string(i));
    }
    CHECK(glGetError() == GL_NO_ERROR);
    player.tap(player.middle(), 690.0f);
    player.wait(0.6f);
    CHECK(game.screen() == Screen::kLobby);
    game.save_.bought.insert("finish/khmerdragon");
    game.goTo("finish/khmerdragon");
    player.wait(0.4f);
    game.popup_ = Popup::kNone;
    player.wait(1.6f);
    player.picture("95-royal-wardrobe");
    game.openWardrobe(Game::Wardrobe::kClosed);
    gunInMatch(game, player, royal, "96-royal", Loot::kMainGun);
}

// Knocked down, helped up, out, watching friends, and winning with them. With friends lists at the end.
static void playTeam(const std::string& assets, const std::string& folder) {
    using Popup = Game::Popup;
    using Screen = Game::Screen;
    TestHost host(assets, folder);
    host.net = NetStatus::State::kNone;
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, folder);
    const float middle = player.middle();
    for (float t = 0.0f; t < 40.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    Match& match = game.match();
    Vec3 open;  // a place under the sky, with free ground around
    const auto begin = [&](int size) {
        game.popup_ = Popup::kNone;
        game.save_.teamSize = size;
        game.net_.end();
        game.go(Screen::kMatchLoading);
        player.wait(1.0f);
        for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.2f) {
            player.wait(0.2f);
        }
        player.wait(0.4f);
        match.holdWaiting(0.0f);
        player.wait(0.1f);
        CHECK(match.phase() == Match::Phase::kPlaying);
        for (float x = 60.0f; x < 400.0f; x += 7.0f) {
            const WorldMap& world = game.world();
            bool good = true;
            for (float dx = -4.0f; dx <= 14.0f && good; dx += 1.0f) {
                for (float dz = -3.0f; dz <= 3.0f && good; dz += 1.0f) {
                    const float ground = world.groundAt(x + dx, 60.0f + dz);
                    good = ground > 0.5f && std::fabs(world.floorAt(x + dx, 60.0f + dz, 0.4f, ground + 8.0f) - ground) < 0.1f && std::fabs(ground - world.groundAt(x, 60.0f)) < 1.5f;
                }
            }
            if (good) {
                open = {x, 0.0f, 60.0f};
                break;
            }
        }
        CHECK(open.x > 0.0f);
        match.player().placeOnGround(game.world(), open.x, open.z);
        // Everybody down on the ground, enemies far away and few.
        int n = 0;
        for (Bot& bot : match.bots().list()) {
            const float a = static_cast<float>(n++) * 0.7f;
            if (bot.team == 0) {
                bot.body.placeOnGround(game.world(), open.x + 4.0f + 2.0f * static_cast<float>(n), open.z);
            } else {
                bot.body.placeOnGround(game.world(), 30.0f + std::cos(a) * 260.0f, 60.0f + std::sin(a) * 260.0f);
                bot.alive = n % 7 == 0;
            }
            bot.there = true;
        }
        player.wait(0.3f);
    };
    // Dropping together with a friend: jumps when he does and lands beside him.
    begin(4);
    match.start(77u, 4, match.level_);
    game.popup_ = Popup::kNone;
    match.beginFlight();
    player.wait(0.2f);
    const Bot& guide = match.bots().list()[1];
    CHECK(guide.team == 0 && match.follows() < 0);
    player.picture("78-follow-choice");
    player.tap(game.ui_->left() + 160.0f, 412.0f);
    CHECK(match.follows() == 2);
    player.wait(0.2f);
    player.picture("78-follow-on-ship");
    bool pictured = false;
    float apart = 0.0f;
    float jumped = -1.0f;
    float guideJumped = -1.0f;
    for (float t = 0.0f; t < 150.0f && match.player().travel() != Travel::kGround && match.player().travel() != Travel::kSwimming; t += 0.1f) {
        player.wait(0.1f);
        const bool air = match.player().travel() == Travel::kFalling || match.player().travel() == Travel::kGliding;
        guideJumped = guideJumped < 0.0f && guide.body.travel() != Travel::kPlane ? t : guideJumped;
        jumped = jumped < 0.0f && air ? t : jumped;
        apart = air && t > jumped + 2.0f ? std::max(apart, length(match.player().position() - guide.body.position())) : apart;
        if (air && !pictured && t > jumped + 2.5f) {
            pictured = true;
            player.picture("78-follow-in-air");
        }
    }
    std::printf("follow: he jumped at %.1f, the player at %.1f, at most %.1f m apart, %.1f m after the landing\n", static_cast<double>(guideJumped), static_cast<double>(jumped), static_cast<double>(apart), static_cast<double>(length(match.player().position() - guide.body.position())));
    CHECK(jumped > 0.0f && jumped - guideJumped >= 0.0f && jumped - guideJumped < 0.6f && apart < 45.0f && pictured);
    CHECK(length(match.player().position() - guide.body.position()) < 25.0f);
    player.wait(0.2f);
    CHECK(match.follows() < 0);
    // The stick ends it at once.
    match.start(78u, 4, match.level_);
    match.beginFlight();
    player.wait(0.2f);
    match.follow(1);
    CHECK(match.follows() == 1);
    match.flyAlone(true);
    CHECK(match.follows() < 0);
    match.flyAlone(false);
    begin(2);
    Bot& mate = match.bots().list()[0];
    CHECK(mate.team == 0 && match.teamSize() == 2);
    // No health left: down, not out. The friend comes and helps.
    match.battle().bag().hurt(500.0f);
    player.frame();
    player.frame();
    CHECK(match.knocked() && !match.finished() && match.battle().bag().health() > 95.0f);
    const Vec3 at = match.player().position();
    const float yaw = match.yaw();
    player.wait(0.4f);
    // The stick does nothing, a finger looks around.
    const float scale = static_cast<float>(kHeight) / 900.0f;
    player.frame({{PointerEvent::Type::kDown, 0, {260.0f * scale, 640.0f * scale}}});
    for (int i = 1; i < 8; ++i) {
        player.frame({{PointerEvent::Type::kMove, 0, {(260.0f + 30.0f * static_cast<float>(i)) * scale, 560.0f * scale}}});
    }
    player.frame({{PointerEvent::Type::kUp, 0, {470.0f * scale, 560.0f * scale}}});
    CHECK(length(match.player().position() - at) < 0.3f && std::fabs(match.yaw() - yaw) > 0.2f);
    player.picture("80-knocked");
    float helped = 0.0f;
    bool seen = false;
    for (float t = 0.0f; t < 30.0f && match.knocked(); t += 0.1f) {
        player.wait(0.1f);
        helped = std::max(helped, match.knock(0).helped);
        if (match.knock(0).helped > 2.0f && !seen) {
            seen = true;
            player.picture("81-helped");
        }
    }
    CHECK(!match.knocked() && !match.finished() && helped > 4.5f && seen);
    CHECK_NEAR(match.battle().bag().health(), Inventory::kHelpedHealth);
    player.wait(0.4f);
    player.picture("82-up-again");
    // Now the friend lies there and the player helps.
    match.player().placeOnGround(game.world(), open.x, open.z);
    mate.body.placeOnGround(game.world(), open.x + 1.4f, open.z);
    match.harm(1, 500.0f, -2, 0, 0);
    CHECK(mate.alive && mate.knock.on);
    player.wait(0.3f);
    player.tap(middle, 700.0f);
    CHECK(match.helps() == 1);
    player.wait(1.6f);
    player.picture("83-helping");
    // Walking away ends it, and it begins from the start.
    match.player().placeOnGround(game.world(), open.x + 13.0f, open.z);
    player.wait(0.2f);
    CHECK(match.helps() < 0 && mate.knock.on);
    player.picture("84-friend-down");
    match.player().placeOnGround(game.world(), mate.body.position().x - 1.2f, mate.body.position().z);
    player.wait(0.2f);
    player.tap(middle, 700.0f);
    player.wait(5.0f);
    CHECK(!mate.knock.on && mate.alive && match.helps() < 0);
    // An enemy goes down first as well, and is out with the last one of its team.
    int enemy = 0;
    for (int i = 2; i < 32 && enemy == 0; ++i) {
        const int team = match.teamOf(i);
        for (int j = 1; j < 32; ++j) {
            match.bots().list()[static_cast<std::size_t>(j - 1)].alive |= match.teamOf(j) == team;
        }
        enemy = i;
    }
    const int other = enemy % 2 == 0 ? enemy + 1 : enemy - 1;
    CHECK(match.teamOf(other) == match.teamOf(enemy));
    const int kills = match.kills();
    match.harm(enemy, 500.0f, 0, 5, 0);
    CHECK(match.knock(enemy).on && match.kills() == kills);
    match.bots().list()[static_cast<std::size_t>(enemy - 1)].body.placeOnGround(game.world(), match.player().position().x + 3.0f, open.z + 1.0f);
    match.lookTo(1.4f, -0.1f);
    player.wait(0.3f);
    player.picture("85-knocked-enemy");
    match.harm(other, 500.0f, 0, 5, 0);
    CHECK(!match.stands(enemy) && !match.lies(enemy) && !match.lies(other) && match.kills() == kills + 2);
    // Out for good: first the friend is watched, and when the friend wins the player wins too.
    mate.body.placeOnGround(game.world(), 200.0f, -60.0f);
    match.battle().bag().hurt(500.0f);
    player.wait(0.2f);
    CHECK(match.knocked());
    match.battle().bag().hurt(500.0f);
    player.wait(0.2f);
    CHECK(match.eliminated() && match.teamFights() && !match.settled());
    player.wait(2.4f);
    CHECK(match.watching() && match.watched() == &mate && game.reward_ < 0);
    player.picture("86-watching-friend");
    game.backPressed();
    player.wait(0.4f);
    CHECK(game.popup() == Popup::kOut && game.reward_ < 0);
    player.picture("87-still-fights");
    const int wins = game.save().wins;
    player.tap(middle, 754.0f);
    CHECK(match.watching() && match.watched() == &mate);
    for (Bot& bot : match.bots().list()) {
        bot.alive = bot.alive && bot.team == 0;
    }
    player.wait(1.0f);
    CHECK(match.won() && match.rank() == 1 && match.settled() && match.watching());
    player.picture("88-friend-wins");
    player.wait(4.5f);
    CHECK(game.popup() == Popup::kOut && game.reward_ > 0 && game.save().wins == wins + 1);
    player.picture("88-team-won");

    // A squad where all fall: the last one takes the others along.
    begin(4);
    for (int i = 1; i <= 3; ++i) {
        match.harm(i, 500.0f, 10, 5, 0);
        CHECK(match.lies(i));
    }
    match.battle().bag().hurt(500.0f);
    player.wait(0.2f);
    CHECK(match.eliminated() && match.settled() && !match.won() && match.rank() > 1);
    CHECK(!match.lies(1) && !match.bots().list()[0].alive);
    player.wait(2.4f);
    CHECK(game.popup() == Popup::kOut && game.reward_ >= 0);
    player.picture("89-team-out");

    // The lists of friends, as the server sends them.
    game.go(Screen::kLobby);
    player.wait(1.5f);
    host.net = NetStatus::State::kOpen;
    host.answers = {R"({"t":"hi","nonce":"n"})", R"({"t":"cfg","tz":420,"today":20820,"season":{"number":1,"name":"Sun","first":20800,"last":20874}})", R"({"t":"in","token":"k"})",
                    R"({"t":"me","id":7,"name":"Tester","coins":100,"diamonds":5,"owned":[],"season":1,"points":400,"best":3,"matches":3})",
                    R"({"t":"friends","max":300,"list":[{"id":11,"name":"Dara","on":1,"points":900,"seen":1},{"id":12,"name":"Bopha","on":2,"points":300,"seen":1},{"id":13,"name":"Vanna","on":0,"points":120,"seen":1}],"asks":[],"asked":[],"blocked":[{"id":19,"name":"Rude_One","on":0,"points":20,"seen":1}]})",
                    R"({"t":"last","at":1798000000000,"map":"forest","rank":2,"teams":16,"kills":5,"list":[{"id":11,"name":"Dara","on":1,"points":900,"kills":4,"mate":true},{"id":31,"name":"Sokha","on":1,"points":700,"kills":6},{"id":19,"name":"Rude_One","on":0,"points":20,"kills":1}]})"};
    player.wait(0.6f);
    CHECK(game.online_.friends().size() == 3 && game.online_.blocked().size() == 1 && game.online_.lastMatch().people.size() == 3 && game.online_.lastMatch().people[0].mate);
    game.popup_ = Popup::kNone;
    game.openPopup(Popup::kFriends);
    player.wait(0.4f);
    player.picture("95-friends");
    game.friendPage_ = 1;
    player.wait(0.3f);
    player.picture("96-last-match");
    game.friendPage_ = 2;
    player.wait(0.3f);
    player.picture("97-blocked");
    CHECK(glGetError() == GL_NO_ERROR);
}

// The lucky wheel, the boxes and the slides that the admin made.
template <typename Answer>
static void playLuck(Game& game, TestHost& host, Tester& player, const Answer& answer) {
    using Popup = Game::Popup;
    const float middle = player.middle();
    answer({R"({"t":"cfg","tz":420,"today":20820,"register":true,"shopOn":true,"revision":100001,"season":{"number":1,"name":"Sun","first":20800,"last":20874},"lucky0":{"on":true,"one":80,"ten":700,"sure":50,"chances":[62,28,8,2],"until":0},"lucky1":{"on":true,"one":40,"ten":360,"sure":10,"chances":[0,60,30,10],"until":0},"events":[],"packs":[],"shop":[],"wheel":{"on":true,"money":"coins","one":200,"free":true,"until":0,"prizes":[{"k":"coins","n":50,"w":30},{"k":"diamonds","n":2,"w":16},{"k":"coins","n":150,"w":22},{"k":"finish/sakura","n":0,"w":6},{"k":"coins","n":100,"w":12},{"k":"diamonds","n":20,"w":3},{"k":"hair/flame","n":0,"w":8},{"k":"finish/galaxy","n":0,"w":3}]},"boxes":[{"id":"sakura","name":"Sakura Box","color":"#ff7ab8","one":400,"money":"coins","until":0,"prizes":[{"k":"coins","n":150,"w":40},{"k":"hair/rose","n":0,"w":16},{"k":"drop/sakura","n":0,"w":16},{"k":"finish/sakura","n":0,"w":12},{"k":"outfit/sakura","n":0,"w":10},{"k":"charm/lotus","n":0,"w":6}]},{"id":"dragon","name":"Dragon Box","color":"#ff5a28","one":60,"money":"diamonds","until":0,"prizes":[{"k":"diamonds","n":20,"w":40},{"k":"finish/dragon","n":0,"w":24},{"k":"finish/lava","n":0,"w":16},{"k":"pack/royal","n":0,"w":10},{"k":"finish/redlight","n":0,"w":6},{"k":"finish/nagaak","n":0,"w":4}]}],"slides":[{"title":"Spin and win","small":"LUCKY WHEEL","button":"SPIN","go":"wheel","picture":"","item":"finish/galaxy","color":"#8a5aff"}],"appSlides":false})"});
    player.wait(1.2f);
    player.picture("69-slide");
    player.tap(-200.0f, 250.0f);
    CHECK(game.popup() == Popup::kLucky);
    player.wait(0.5f);
    player.picture("69-wheel");
    host.sent.clear();
    const float x = middle - 60.0f;
    player.tap(x, 492.0f);
    CHECK(host.sent.size() == 1 && host.hasSent(R"("free":true,"price":0,"t":"spin")"));
    player.tap(x, 492.0f);
    CHECK(host.sent.empty());  // it waits for the answer
    answer({R"({"t":"wins","slot":6,"list":[{"k":"hair/flame","c":0,"f":true}]})"});
    player.wait(4.9f);
    CHECK(game.popup() == Popup::kLucky);
    player.picture("69-wheel-stops");
    player.wait(2.2f);
    player.picture("69-wheel-won");
    player.tap(middle + 175.0f, 815.0f);
    answer({R"({"t":"me","id":20024792,"name":"dara7","coins":5000,"diamonds":500,"owned":[],"season":1,"points":0,"best":0,"matches":0,"wins":0,"kills":0,"allWins":0,"past":{},"giftDay":0,"freeDay":0,"spinDay":20820,"since0":0,"since1":0,"claimed":[]})"});
    host.sent.clear();
    player.tap(x, 492.0f);
    CHECK(host.hasSent(R"("free":false,"price":200,"t":"spin")"));
    answer({R"({"t":"no","why":"This is closed right now."})"});
    player.wait(4.2f);
    player.tap(middle + 130.0f, 58.0f);  // BOXES
    player.wait(0.4f);
    player.tap(200.0f, 330.0f);
    player.picture("69-boxes");
    host.sent.clear();
    player.tap(middle - 30.0f, 760.0f);
    CHECK(host.hasSent(R"("id":"dragon","price":60,"t":"box")"));
    answer({R"({"t":"wins","list":[{"k":"finish/redlight","c":0,"f":true}]})"});
    player.wait(4.4f);
    player.picture("69-box-won");
    player.tap(middle + 175.0f, 815.0f);
    game.backPressed();
    player.wait(0.3f);
    CHECK(game.popup() == Popup::kNone);
}

// The same game with a server: account, friends, shop, top-up and events.
static void playOnline(const std::string& assets, const std::string& folder) {
    std::filesystem::remove_all(folder + "/online");
    std::filesystem::create_directories(folder + "/online");
    TestHost host(assets, folder + "/online");
    host.net = NetStatus::State::kOpen;
    host.status = {DownloadStatus::State::kReady, 1, 1, 3};
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, folder);
    const float middle = player.middle();
    const float left = 64.0f;
    using Popup = Game::Popup;
    using Screen = Game::Screen;
    const auto answer = [&](std::initializer_list<std::string> all) {
        host.answers.insert(host.answers.end(), all.begin(), all.end());
        player.wait(0.2f);
    };
    const auto write = [&](std::string_view text) {
        constexpr std::string_view kRows[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
        const float wide = std::min(1500.0f, player.width() - 120.0f);
        for (const char c : text) {
            for (std::size_t row = 0; row < 4; ++row) {
                const std::size_t at = kRows[row].find(c);
                if (at != std::string_view::npos) {
                    const float key = wide / 10.0f;
                    player.tap(middle - key * static_cast<float>(kRows[row].size()) * 0.5f + key * (static_cast<float>(at) + 0.5f), 522.0f + 80.0f * static_cast<float>(row));
                }
            }
        }
    };
    const auto close = [&] {
        player.tap(left + 6.0f, 58.0f);
        CHECK(game.popup() == Popup::kNone);
    };
    for (float t = 0.0f; t < 30.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    answer({R"({"t":"cfg","tz":420,"today":20820,"maintenance":false,"motd":"Hello","min":"0.16.0","register":true,"giftCoins":300,"giftDiamonds":9,"shopOn":true,"pay":"Send the money and write your code.","revision":100001,"season":{"number":1,"name":"Sun","first":20800,"last":20874},"lucky0":{"on":true,"one":80,"ten":700,"sure":50,"chances":[62,28,8,2],"until":0},"lucky1":{"on":false,"one":40,"ten":360,"sure":10,"chances":[0,60,30,10],"until":0},"events":[{"id":"e1","title":"New year","text":"A gift","kind":"gift","coins":50,"diamonds":7,"value":0,"until":0,"color":"#ff7ab0"}],"packs":[{"id":"1","name":"100","price":0.99,"currency":"USD","diamonds":100,"bonus":0,"tag":"","until":0},{"id":"2","name":"320","price":2.99,"currency":"USD","diamonds":320,"bonus":20,"tag":"HOT","until":0}],"shop":[{"k":"outfit/sunking","p":0,"d":300,"on":true,"until":0,"was":600},{"k":"outfit/voidmage","p":0,"d":600,"on":false,"until":0,"was":0}]})"});
    game.backPressed();
    player.wait(0.3f);
    while (game.popup() != Popup::kNone) {
        game.backPressed();
        player.wait(0.2f);
    }
    // PLAY asks who plays. The server is asked about the name while it is written.
    player.tap(middle, 690.0f);
    CHECK(game.popup() == Popup::kAccount);
    player.tap(middle, 228.0f);
    write("dara");
    player.wait(0.5f);
    CHECK(host.hasSent(R"("dara")"));
    answer({R"({"t":"check","name":"dara","ok":false,"why":"This name is already used"})"});
    CHECK(!game.online().nameIsFree());
    player.picture("60-name-used");
    write("7");
    player.wait(0.5f);
    answer({R"({"t":"check","name":"dara7","ok":true,"why":"This name is free"})"});
    CHECK(game.online().nameIsFree());
    host.sent.clear();
    player.tap(middle - 300.0f, 310.0f);
    write("longpass9");
    player.tap(middle + 170.0f, 310.0f);
    write("longpass8");
    player.tap(middle - 200.0f, 427.0f);
    CHECK(!host.hasSent("register"));  // the passwords are not the same
    player.tap(middle + std::min(1500.0f, player.width() - 120.0f) * 0.425f, 762.0f);
    write("9");
    player.picture("61-create-account");
    player.tap(middle - 200.0f, 427.0f);
    CHECK(host.hasSent("register"));
    answer({R"({"t":"in","token":"0123456789012345678901234567890123456789012345678901234567890123","look":""})",
            R"({"t":"me","id":20024792,"name":"dara7","coins":1000,"diamonds":500,"owned":[],"season":1,"points":0,"best":0,"matches":0,"wins":0,"kills":0,"allWins":0,"past":{},"giftDay":0,"freeDay":0,"since0":0,"since1":0,"claimed":[]})",
            R"({"t":"friends","max":300,"list":[{"id":11112222,"name":"Boran","on":1,"seen":0,"points":900}],"asks":[{"id":33334444,"name":"Lina","on":1,"seen":0,"points":0}],"asked":[]})",
            R"({"t":"orders","list":[]})", R"({"t":"n","n":1234})"});
    player.wait(1.0f);
    CHECK(game.screen() == Screen::kLobby && game.popup() == Popup::kNone);
    CHECK(game.online().name() == "dara7" && game.online().id() == 20024792 && game.online().people() == 1234);
    CHECK(game.save().coins == 1000 && game.save().diamonds == 500);
    player.wait(2.5f);
    player.picture("62-online-lobby");

    // Friends: say yes, invite.
    player.tap(left + 205.0f, 486.0f);
    CHECK(game.popup() == Popup::kFriends);
    CHECK(host.hasSent("suggest"));
    answer({R"({"t":"suggest","list":[{"id":55556666,"name":"Sokha","on":1,"seen":0,"points":1500,"common":3},{"id":77778888,"name":"Vanna","on":0,"seen":0,"points":90,"common":0}]})"});
    CHECK(game.online().suggested().size() == 2);
    player.picture("63-friends");
    host.sent.clear();
    player.tap(-216.0f, 386.0f);
    CHECK(host.hasSent("accept"));
    player.tap(-949.0f, 221.0f);
    CHECK(host.hasSent("invite"));
    // Delete and block want a second touch.
    player.tap(-660.0f, 221.0f);
    CHECK(!host.hasSent("block"));
    player.tap(-660.0f, 221.0f);
    CHECK(host.hasSent(R"("id":11112222,"t":"block")"));
    player.tap(-804.0f, 221.0f);
    player.tap(-804.0f, 221.0f);
    CHECK(host.hasSent("remove"));
    close();
    // Somebody else invites.
    answer({R"({"t":"invited","id":11112222,"name":"Boran"})"});
    player.picture("64-invited");
    player.tap(middle + 114.0f, 176.0f);
    CHECK(host.hasSent("join"));
    answer({R"({"t":"party","leader":11112222,"list":[{"id":11112222,"name":"Boran","on":1,"points":900,"look":"body=1\nwarrior=1\nwear=outfit/firemage\n"},{"id":20024792,"name":"dara7","on":1,"points":0}]})"});
    player.wait(1.6f);
    // Friends are seen, not only their names.
    CHECK(!game.gpu_->friends[0].key.empty() && game.gpu_->friends[0].look.woman && std::string(kOutfits[game.gpu_->friends[0].look.wornOn(Shelf::kOutfit)].id) == "firemage" && game.gpu_->friends[1].key.empty());
    player.picture("65-party");
    answer({R"({"t":"party","leader":11112222,"list":[{"id":11112222,"name":"Boran","on":1,"points":900,"look":"body=1\nwear=outfit/firemage\n"},{"id":20024792,"name":"dara7","on":1,"points":0},{"id":3,"name":"SreyNeang","on":1,"points":2900,"look":"body=0\nwarrior=1\nwear=outfit/angkor\n"},{"id":4,"name":"Old_App_Friend","on":2,"points":40}]})"});
    player.wait(1.6f);
    CHECK(!game.gpu_->friends[2].key.empty());
    player.picture("65-party-of-4");
    answer({R"({"t":"party","leader":11112222,"list":[{"id":11112222,"name":"Boran","on":1,"points":900,"look":"body=1\nwear=outfit/firemage\n"},{"id":20024792,"name":"dara7","on":1,"points":0}]})"});
    player.wait(0.3f);
    CHECK(game.gpu_->friends[1].key.empty() && game.gpu_->friends[2].key.empty());

    // The gift of the server, not the one of the app.
    player.tap(left + 205.0f, 352.0f);
    CHECK(game.popup() == Popup::kGift);
    player.tap(middle, 610.0f);
    CHECK(host.hasSent("gift") && game.save().coins == 1000);  // only the server gives
    CHECK(game.popup() == Popup::kNone);
    // Events.
    player.tap(left + 65.0f, 352.0f);
    CHECK(game.popup() == Popup::kEvents);
    player.picture("66-events");
    player.tap(-200.0f, 212.0f);
    CHECK(host.hasSent("claim"));
    close();
    // A touch on the diamonds: packs from cheap to large, then the order.
    player.tap(left + 780.0f, 45.0f);
    CHECK(game.popup() == Popup::kShop);
    player.picture("67-top-up");
    player.tap(left + 200.0f, 250.0f);
    CHECK(host.hasSent(R"("order")"));
    answer({R"({"t":"orders","list":[{"code":"ABCD2345","diamonds":100,"price":0.99,"currency":"USD","state":"waiting","time":0}]})", R"({"t":"order","code":"ABCD2345"})"});
    player.picture("68-order");
    close();
    // Numbers of any size have room.
    answer({R"({"t":"me","id":20024792,"name":"dara7","coins":987654321,"diamonds":12345678,"owned":[],"season":1,"points":0,"best":0,"matches":0,"wins":0,"kills":0,"allWins":0,"past":{},"giftDay":0,"freeDay":0,"since0":0,"since1":0,"claimed":[]})"});
    CHECK(game.save().coins == 987654321);
    player.wait(0.4f);
    player.picture("69-rich");
    playLuck(game, host, player, answer);
    // START looks for other players on the server. It answers with a room.
    answer({R"({"t":"party","leader":0,"list":[]})"});
    host.sent.clear();
    player.tap(-220.0f, 775.0f);
    CHECK(host.hasSent("lighthouse"));
    answer({R"({"t":"room","id":7,"seed":4242,"team":4,"map":"lighthouse","slot":3,"host":0,"level":1,"time":-20000,"begun":false,"again":false,"who":[{"s":0,"n":"Boran","l":"angkor","p":900,"id":11112222},{"s":3,"n":"dara7","l":"gold","p":0,"id":20024792}],"dead":[]})"});
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.1f) {
        player.wait(0.1f);
    }
    CHECK(game.screen() == Screen::kMatch);
    player.wait(0.5f);
    player.picture("70-real-players");
    CHECK(std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return !m.empty() && m[0] == 1; }));
    // Messages, voices and dances of the others.
    Match& match = game.match();
    answer({std::string("\x02\x0C\x01\x00", 4) + "Hello! Who dances with me?", std::string("\x02\x0B\x00\x01", 4)});
    CHECK(match.bots().list()[0].dance == 0 && game.talk().lines().size() == 1 && game.talk().lines()[0].name == "Boran");
    std::string piece;
    std::array<int16_t, kVoicePiece> tone;
    for (std::size_t i = 0; i < tone.size(); ++i) {
        tone[i] = static_cast<int16_t>(9000.0 * std::sin(static_cast<double>(i) * 0.12));
    }
    encodeVoice(tone.data(), &piece);
    const auto voice = [&](int count) { return std::string("\x03\x01\x00", 3) + static_cast<char>(count) + piece; };
    answer({voice(0), voice(1), voice(2)});
    CHECK(game.talk().speaks(0));
    player.picture("70-talking");
    // The own dance, with the picker.
    player.tap(left + 486.0f, 768.0f);
    player.picture("70-dances");
    host.sent.clear();
    player.tap(middle + 94.0f, 350.0f);  // the third one
    CHECK(match.dancing() == 2);
    CHECK(std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m == std::string("\x02\x0B\x03\x03", 4); }));
    player.wait(1.0f);
    player.picture("70-dancing");
    // The microphone asks first, then it sends.
    player.tap(left + 412.0f, 846.0f);
    player.tap(left + 500.0f, 540.0f);  // all
    CHECK(host.mic == MicState::kAsking && game.talk().mic() == Talk::Range::kAll);
    host.sent.clear();
    host.mic = MicState::kOn;
    player.wait(1.5f);
    CHECK(std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.size() == 3 + kVoiceBytes && m[0] == 3 && m[1] == 1; }));
    player.picture("70-microphone");
    // A message with the keyboard: h, i, space, q, SEND.
    player.tap(left + 412.0f, 768.0f);
    CHECK(game.popup() == Popup::kChat);
    const float key = std::min(1500.0f, middle * 2.0f - 2.0f * left) / 10.0f;
    const float edge = middle - key * 5.0f;
    player.tap(edge + key * 6.0f, 682.0f);
    player.tap(edge + key * 7.5f, 602.0f);
    player.tap(edge + key * 3.0f, 842.0f);
    player.tap(edge + key * 0.5f, 602.0f);
    player.picture("70-chat");
    host.sent.clear();
    player.tap(edge + key * 8.6f, 842.0f);
    CHECK(game.popup() == Popup::kNone && std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.size() == 7 && m.substr(0, 2) == "\x02\x0C" && m.substr(3) == "hi q"; }));
    CHECK(match.dancing() == 2);
    // Moving ends the dance, and the others hear of it.
    host.sent.clear();
    match.stopDance();
    player.wait(0.2f);
    CHECK(match.dancing() < 0 && std::find(host.sent.begin(), host.sent.end(), std::string("\x02\x0B\x03\x00", 4)) != host.sent.end());
    // Targets on the map go to the team, and theirs come here.
    if (match.phase() == Match::Phase::kWaiting) {
        match.beginFlight();
    }
    host.sent.clear();
    match.setTarget(64.0f, -32.0f);
    player.wait(0.2f);
    CHECK(std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.size() == 10 && m.substr(0, 4) == std::string("\x02\x0D\x03\x01", 4) && m.substr(4, 2) == std::string("\x00\x08", 2); }));
    host.answers.push_back(std::string("\x02\x0D\x02\x01\x00\x08\x00\x00\x00\x08", 10));
    host.answers.push_back(std::string("\x02\x0D\x09\x01\x00\x08\x00\x00\x00\x08", 10));  // another team
    player.wait(0.2f);
    CHECK(std::count_if(match.marks().begin(), match.marks().end(), [](const Match::Mark& m) { return m.on; }) == (match.teamSize() > 1 ? 2 : 1));
    // Friends say whom they follow on the way down. In a circle the one with the lowest seat leads.
    host.sent.clear();
    match.bots().list()[0].there = true;
    match.follow(1);
    CHECK(match.follows() == 1);
    player.frame();
    player.frame();
    CHECK(std::find(host.sent.begin(), host.sent.end(), std::string("\x02\x12\x03\x00", 4)) != host.sent.end());
    answer({std::string("\x02\x12\x00\x03", 4)});
    CHECK(match.follows() == 1 && match.followsMe(1));  // seat 0 is lower and gives up on his phone
    answer({std::string("\x02\x12\x00\x00", 4), std::string("\x02\x12\x01\x03", 4)});
    CHECK(!match.followsMe(1) && match.followsMe(2));
    match.follow(2);
    CHECK(match.follows() == 1);  // he follows the player already
    match.follow(-1);
    // Knocked down among real players: the server says who helps, and when somebody stands again.
    const auto told = [&](const std::string& start) { return std::any_of(host.sent.begin(), host.sent.end(), [&](const std::string& m) { return m.compare(0, start.size(), start) == 0; }); };
    match.player().placeOnGround(game.world(), 20.0f, 40.0f);
    host.sent.clear();
    match.battle().bag().hurt(500.0f);
    player.wait(0.2f);
    CHECK(match.knocked() && told(std::string("\x02\x0E\x03", 3)) && !told(std::string("\x02\x04\x03", 3)));
    answer({std::string("\x02\x0F\x03\x00\x01", 5)});
    CHECK(match.knock(0).helper == 1);
    const float rest = match.battle().bag().health();
    player.wait(0.5f);
    CHECK_NEAR(match.battle().bag().health(), rest);  // it stands still while somebody helps
    answer({std::string("\x02\x10\x03\x00", 4)});
    CHECK(!match.knocked() && match.battle().bag().health() > 50.0f);
    // Boran lies there. His place comes from his phone, so the test puts him beside the player.
    answer({std::string("\x02\x0E\x00\x09\x05\x00", 6)});
    CHECK(match.lies(1));
    match.bots().list()[0].body.placeOnGround(game.world(), match.player().position().x + 1.0f, match.player().position().z);
    match.bots().list()[0].there = true;
    player.frame();
    host.sent.clear();
    player.tap(player.middle(), 700.0f);
    CHECK(told(std::string("\x02\x0F\x00\x03\x01", 5)) && match.helps() < 0);  // the server decides
    // The line breaks and comes back.
    host.net = NetStatus::State::kConnecting;
    player.wait(0.5f);
    CHECK(!game.online().connected() && game.screen() == Screen::kMatch);
    player.picture("71-no-connection");
    host.net = NetStatus::State::kOpen;
    host.sent.clear();
    player.wait(0.5f);
    CHECK(!host.hasSent("resume"));  // first the app says who it is
    answer({R"({"t":"hi","nonce":"n2"})"});
    player.wait(1.6f);
    CHECK(std::any_of(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.find(R"("t":"app")") != std::string::npos; }));
    CHECK(host.hasSent("resume"));
    // The app was away: the line closed and opened again, and the game never saw it. It has to log in on the new line.
    answer({R"({"t":"in"})"});
    CHECK(game.online().loggedIn());
    host.sent.clear();
    answer({R"({"t":"hi","nonce":"old"})", R"({"t":"cfg"})", R"({"t":"in"})", R"({"t":"hi","nonce":"new"})", R"({"t":"cfg"})"});
    CHECK(!game.online().loggedIn());
    CHECK(std::count_if(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.find(R"("t":"app")") != std::string::npos; }) == 1);
    CHECK(std::count_if(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.find("resume") != std::string::npos; }) == 1);
    answer({R"({"t":"in"})"});
    CHECK(game.online().loggedIn());
    // The server forgot the phone: it logs in again by itself, without a word to the player.
    player.wait(3.2f);
    host.sent.clear();
    game.toastLeft_ = 0.0f;
    answer({R"({"t":"no","why":"Please log in first."})", R"({"t":"no","why":"Please log in first.","for":"session"})"});
    CHECK(!game.online().loggedIn() && game.toastLeft_ <= 0.0f);
    CHECK(std::count_if(host.sent.begin(), host.sent.end(), [](const std::string& m) { return m.find("resume") != std::string::npos; }) == 1);
    answer({R"({"t":"in"})"});
    CHECK(game.online().loggedIn());
    // Out, while friends still fight. They win, and everybody sees the points of all.
    answer({std::string("\x02\x04\x03\x09\x05\x00", 6)});
    CHECK(match.eliminated() && match.teamFights() && !match.settled() && match.kills() == 0);
    answer({std::string("\x02\x13\x00", 3), R"({"t":"result","room":7,"slot":3,"rank":1,"teams":8,"before":0,"after":66,"coins":300,"diamonds":5,"titles":[],"place":40,"kills":0,"win":20,"bots":0,"entry":0,"event":6,"team":[{"s":0,"k":4,"id":11112222,"n":"Boran","b":900,"a":986},{"s":1,"k":1},{"s":2,"k":0},{"s":3,"k":0,"id":20024792,"n":"dara7","b":0,"a":66}]})"});
    CHECK(match.settled() && match.won() && match.rank() == 1);
    game.popup_ = Popup::kNone;
    player.wait(5.5f);
    CHECK(game.popup() == Popup::kOut && game.teamPoints_.size() == 4 && game.rankResult_.pointsAfter == 66 && game.reward_ == 300);
    player.wait(1.6f);
    player.picture("72-team-points");
    // Broken messages do no harm.
    answer({"", "{", R"({"t":)", R"({"t":"me"})", R"({"t":"friends","list":7})", R"([1,2,3])", R"({"t":"nothing"})"});
    game.releaseGpu();
}

int main(int argc, char** argv) {
    if (argc < 3 || !newContext()) {
        std::fprintf(stderr, "Could not open an OpenGL ES 3.0 context: 0x%x\n", eglGetError());
        return 1;
    }
    const std::string pictures = argv[2];
    using Screen = Game::Screen;
    using Popup = Game::Popup;
    using State = DownloadStatus::State;

    if (argc > 3 && std::strcmp(argv[3], "online") == 0) {
        playOnline(argv[1], pictures);
        return finishTests("play_tests online");
    }

    if (argc > 3 && std::strcmp(argv[3], "team") == 0) {
        playTeam(argv[1], pictures);
        return finishTests("play_tests team");
    }

    if (argc > 3 && std::strcmp(argv[3], "royal") == 0) {
        playRoyal(argv[1], pictures);
        return finishTests("play_tests royal");
    }
    if (argc > 3 && std::strcmp(argv[3], "boxes") == 0) {
        playBoxes(argv[1], pictures);
        return finishTests("play_tests boxes");
    }
    if (argc > 3 && std::strcmp(argv[3], "hold") == 0) {
        playHold(argv[1], pictures);
        return finishTests("play_tests hold");
    }
    if (argc > 3 && std::strcmp(argv[3], "ads") == 0) {
        playAds(argv[1], pictures);
        return finishTests("play_tests ads");
    }
    if (argc > 4 && std::strcmp(argv[3], "data") == 0) {
        playData(argv[1], pictures, argv[4]);
        return finishTests("play_tests data");
    }
    if (argc > 3 && std::strcmp(argv[3], "effects") == 0) {
        codeEffects(argv[1], pictures);
        return finishTests("play_tests effects");
    }

    if (argc > 3 && std::strcmp(argv[3], "update") == 0) {
        appUpdate(argv[1], pictures);
        return finishTests("play_tests update");
    }

    if (argc > 3 && std::strcmp(argv[3], "first") == 0) {
        firstStart(argv[1], pictures);
        return finishTests("play_tests first");
    }

    TestHost host(argv[1], pictures);
    makeUpdate(host.contentFolder(), 3,
               {{"catalog.txt", bytesOf("[finish]\nid=test\nname=Test Finish\npattern=camo\nquality=epic\nprice=10\n"
                                        "[clothes]\nid=testman\nname=Test Man\nlike=angkor\ndress=test\nmain=#112233\nprice=5000\n"
                                        "[clothes]\nid=broken\nname=No Model\nlike=gold\nmodel=nothing\n")},
                {"maps/small.txt", bytesOf("id=small\nname=Small Island\nseed=5\ncoast=200 8 5 2\nplace=camp 0 0 28 6 Test Camp\nplace=phum 0 100 46 5 Test Phum\nroad=0 20 0 60\ntrees=120\nhouses=3\n")},
                {"maps/small.png", tinyPicture(8, 4, 200)},
                {"sky/day.png", tinyPicture(8, 4, 40)},
                {"sky/sunset.png", tinyPicture(8, 4, 230)},
                {"sky/night.png", tinyPicture(8, 4, 10)}});
    Game game(host);
    CHECK(game.createGpu());
    Tester player(game, pictures);
    const float middle = player.middle();

    // The picture is there in the very first frame.
    player.picture("01-loading");
    CHECK(game.screen() == Screen::kLoading);
    CHECK(game.fpsLimit() == 144);  // without any choice: what the screen can do
    for (float t = 0.0f; t < 30.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.wait(0.5f);

    // The first start offers the update. Download, pause, continue, finish.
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
    // The rest comes while the player is in the lobby. The game loads once more and has the new things.
    CHECK(game.content().maps().size() == 2 && kOutfits.size() == kFirstOutfits.size());
    host.finishDownload();
    player.wait(0.2f);
    CHECK(game.screen() == Screen::kLoading);
    for (float t = 0.0f; t < 30.0f && game.screen() == Screen::kLoading; t += 0.2f) {
        player.wait(0.2f);
    }
    player.wait(0.5f);
    CHECK(game.screen() == Screen::kTitle && game.popup() == Popup::kNone);
    CHECK(game.content().revision() == 3 && game.content().maps().size() == 3);
    // Clothes without their model are left out, everything else is used.
    CHECK(kOutfits.size() == kFirstOutfits.size() + 1 && kFinishes.size() == kFirstFinishes.size() + 1);
    CHECK(kOutfits.find("broken") == kOutfits.size());
    player.tap(middle, 690.0f);
    CHECK(game.screen() == Screen::kLobby);
    player.picture("04-lobby-updated");
    // The next island and back.
    for (const char* next : {"forest", "small", "random", "lighthouse", "forest", "small"}) {
        player.tap(-200.0f, 480.0f);
        CHECK(game.save().map == next);
        if (std::string_view(next) == "random") {
            player.picture("04-lobby-random");
        }
    }
    // A match on the new island.
    player.tap(-220.0f, 775.0f);
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.1f) {
        player.wait(0.1f);
    }
    CHECK(game.screen() == Screen::kMatch && game.match().phase() == Match::Phase::kWaiting);
    CHECK(game.world().plan().id == "small" && game.world().places().size() == 2);
    player.wait(0.5f);
    game.backPressed();
    player.wait(0.2f);
    CHECK(game.popup() == Popup::kPause);
    player.tap(middle, 598.0f);
    player.wait(0.6f);
    CHECK(game.screen() == Screen::kLobby);
    player.tap(-200.0f, 480.0f);
    player.tap(-200.0f, 480.0f);
    CHECK(game.save().map == "lighthouse");

    // Daily gift, once.
    const float left = 64.0f;
    // The squares on the left, two in a row, and the one button for everything to wear.
    const auto square = [&](int place) { player.tap(left + 65.0f + 140.0f * static_cast<float>(place % 2), 218.0f + 134.0f * static_cast<float>(place / 2)); };
    const auto wardrobe = [&] { player.tap(left + 235.0f, 820.0f); };
    square(3);
    CHECK(game.popup() == Popup::kGift);
    player.picture("05-gift");
    player.tap(middle, 610.0f);
    CHECK(game.save().coins == 1000 + kDailyGift);

    // Buy and wear an outfit. The pages are on the right, then the things, then their finishes.
    const auto item = [&](int place) { player.tap(-253.0f, 253.0f + 134.0f * static_cast<float>(place)); };
    const auto finish = [&](int place) { player.tap(-599.0f, 349.0f + 208.0f * static_cast<float>(place)); };
    const auto page = [&](int place) { player.tap(-83.0f, 118.0f + 94.75f * (static_cast<float>(place) + 0.5f)); };
    const auto back = [&] {
        game.backPressed();
        player.wait(0.8f);
    };
    wardrobe();
    player.wait(1.0f);
    // The clothes of the update come first, then the warrior.
    item(4);
    player.picture("06-character");
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().wornOn(Shelf::kOutfit) == 1);
    CHECK(game.save().coins == 1200 - kOutfits[1].price);
    // Too expensive: nothing changes.
    item(0);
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
    item(4);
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
    square(1);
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

    // The rank: every badge can be looked at.
    CHECK(game.save().season == 1 && game.save().points == 0);
    player.tap(left + 374.0f, 74.0f);
    CHECK(game.popup() == Popup::kRank);
    player.picture("50-rank");
    player.tap(-300.0f, 420.0f);
    player.tap(-480.0f, 420.0f);
    player.picture("51-rank-top");
    back();
    CHECK(game.popup() == Popup::kNone);
    // The shop shows a thing on the hero, and diamonds pay for it.
    square(0);
    CHECK(game.popup() == Popup::kShop);
    player.picture("52-shop");
    player.tap(left + 120.0f, 250.0f);
    CHECK(game.popup() == Popup::kNone);
    player.wait(0.8f);
    player.picture("53-diamond-clothes");
    const int gems = game.save().diamonds;
    CHECK(gems == 100 + kDailyDiamonds);
    player.tap(-706.0f, 825.0f);
    CHECK(game.save().diamonds == gems);  // too expensive
    back();
    // One draw with diamonds.
    square(0);
    player.tap(-150.0f, 676.0f);
    CHECK(game.popup() == Popup::kLucky);
    player.picture("54-diamond-draw");
    player.tap(middle - 245.0f, 790.0f);
    CHECK(game.save().diamonds == gems - LuckyDraw::kGemOne);
    player.wait(5.0f);
    player.tap(middle - 175.0f, 817.0f);
    back();
    CHECK(game.popup() == Popup::kNone && game.screen() == Screen::kLobby);

    // Drop styles. Skies are free once the data is there.
    wardrobe();
    page(6);
    player.wait(0.8f);
    player.picture("31-drop-style");
    back();
    wardrobe();
    page(7);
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
    square(4);
    CHECK(game.popup() == Popup::kArmory);
    for (int section = 0; section < 10; ++section) {
        player.tap(middle - std::min(1500.0f, player.width() - 60.0f) * 0.5f + 100.0f, 161.0f + 73.6f * static_cast<float>(section));
        player.picture(("33-armory-" + std::to_string(section)).c_str());
    }
    game.backPressed();
    player.wait(0.1f);
    CHECK(game.popup() == Popup::kNone && game.screen() == Screen::kLobby);

    // Settings.
    // Friends need a server, and there is none here.
    square(5);
    CHECK(game.popup() == Popup::kNone);
    player.tap(-139.0f, 49.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.picture("09-settings");
    player.tap(middle - 83.0f, 217.0f);
    CHECK(game.fpsLimit() == 30);
    player.tap(middle + 260.0f, 217.0f);
    CHECK(game.fpsLimit() == 120);
    host.screenRate = 90;  // for example on another screen
    CHECK(game.fpsLimit() == 90);
    host.screenRate = 144;
    player.tap(middle + 375.0f, 217.0f);
    CHECK(game.fpsLimit() == 144 && game.save().fps == 0);
    player.tap(middle + 337.0f, 167.0f);
    CHECK(game.save().quality == 2);
    player.tap(middle - 45.0f, 167.0f);
    CHECK(game.save().quality == 3);  // finds the best by itself
    player.tap(middle + 337.0f, 167.0f);
    player.tap(middle - 45.0f, 267.0f);
    CHECK(game.save().sound == 0);
    player.tap(middle + 337.0f, 267.0f);
    CHECK(game.save().sound == 2);
    player.tap(middle + 337.0f, 367.0f);
    CHECK(game.popup() == Popup::kSense);
    player.tap(middle - 61.0f, 223.0f);
    CHECK(game.save().sense[0] == 105);
    CHECK(SaveData::fromText(game.save().toText()).sense[0] == 105);
    player.picture("09-sensitivity");
    player.tap(middle - 175.0f, 815.0f);
    CHECK(game.save().sense[0] == 100);  // back to normal
    player.tap(middle + 175.0f, 815.0f);
    CHECK(game.popup() == Popup::kSettings);
    player.tap(middle + 3.0f, 317.0f);
    CHECK(!game.save().music);
    player.tap(middle + 280.0f, 317.0f);
    CHECK(game.save().music);
    player.tap(middle + 146.0f, 517.0f);
    CHECK(game.save().reloadStyle == 1);
    CHECK(game.save().aimHelp == 0 && !game.save().smartPick);
    player.tap(middle + 337.0f, 417.0f);
    player.tap(middle + 280.0f, 467.0f);
    CHECK(game.save().aimHelp == 2 && game.save().smartPick);
    CHECK(SaveData::fromText(game.save().toText()).aimHelp == 2 && SaveData::fromText(game.save().toText()).smartPick);
    player.picture("09-settings-more");
    player.tap(middle - 45.0f, 417.0f);
    player.tap(middle + 3.0f, 467.0f);
    CHECK(game.save().aimHelp == 0 && !game.save().smartPick);

    // Move the fire button, make it larger and more see-through.
    player.tap(middle + 146.0f, 667.0f);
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
    player.tap(middle, 781.0f);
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
    for (float t = 0.0f; t < 60.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }

    // The waiting island: other players come, targets are there to practice.
    CHECK(game.screen() == Screen::kMatch);
    CHECK(game.match().phase() == Match::Phase::kWaiting);
    CHECK(game.world().plan().id == "lighthouse" && game.world().places().size() == 9);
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
    // The grenade button only takes it into the hand, fire throws it.
    player.tap(-444.0f, 742.0f);
    CHECK(game.match().bombInHand() && battle.bag().grenades() == 2);
    player.tap(-262.0f, 606.0f);
    CHECK(battle.bag().grenades() == 1);
    player.tap(-444.0f, 742.0f);
    CHECK(!game.match().bombInHand());
    player.wait(3.0f);
    // A scope: looking through it, changing how much it enlarges.
    {
        Inventory& bag = game.match().battle().bag();
        bag.take(Loot::kMainGun, 30);
        bag.select(Slot::kMain);
        // Without a scope: aiming over the shoulder.
        CHECK(bag.sight() == Inventory::kNoSight);
        player.tap(-80.0f, 470.0f);
        player.wait(0.4f);
        CHECK(!game.match().scoped());
        player.tap(-80.0f, 470.0f);
        bag.take(Loot::kScope, 2);
        bag.take(Loot::kScope, Inventory::kOpenScope);
        player.wait(0.4f);
        player.tap(-80.0f, 470.0f);
        player.wait(0.4f);
        CHECK(game.match().scoped() && bag.sight() == 2);
        player.picture("37-scope");
        player.tap(-190.0f, 440.0f);
        CHECK(bag.sight() == 0 && game.match().scoped());  // x1 is an open sight
        // One touch below the lens.
        const Rect three = {player.middle() + 33.0f, 795.0f, 1.0f, 1.0f};
        player.tap(three.x, three.y);
        CHECK(bag.sight() == 2);
        player.tap(-190.0f, 440.0f);
        player.tap(-190.0f, 440.0f);
        CHECK(bag.sight() == 2);
        player.tap(-80.0f, 470.0f);
        player.wait(0.3f);
        CHECK(!game.match().scoped());
    }
    // Turtles: climb on, ride, honk, get down.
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
        CHECK(length(match.player().position() - vehicle.position()) < 1.4f);
        CHECK(match.vehicles()[number].kind() == Vehicle::Kind::kTurtle && vehicle.gait() != 0.0f);
        player.picture(number == 0 ? "38-turtle" : "39-turtle");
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
    player.tap(-444.0f, 742.0f);
    player.frame({{PointerEvent::Type::kDown, 4, at(player.width() - 262.0f, 606.0f)}});
    player.wait(0.2f);
    const float early = game.match().bombPower();
    player.wait(0.6f);
    CHECK(early > 0.1f && game.match().bombPower() > early + 0.3f);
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
    // The waiting ends by itself, a touch does not end it. Nothing from the practice is kept.
    player.tap(middle, 196.0f);
    CHECK(game.match().phase() == Match::Phase::kWaiting);
    game.match().holdWaiting(3.4f);
    player.wait(0.6f);
    player.picture("11-countdown");
    for (float t = 0.0f; t < 5.0f && game.match().phase() == Match::Phase::kWaiting; t += 0.1f) {
        player.wait(0.1f);
    }
    CHECK(game.match().phase() == Match::Phase::kPlaying);
    CHECK(!battle.bag().owns(Slot::kMain) && battle.bag().health() == Inventory::kFullHealth);
    CHECK(game.match().fightersAlive() == 32);
    player.keepAlive = true;  // bots may shoot during the next steps
    const Player& hero = game.match().player();
    CHECK(hero.travel() == Travel::kPlane);
    player.wait(8.0f);
    player.picture("12-plane");
    // A random place on the map: the hero jumps and flies there by itself.
    player.tap(188.0f, 138.0f);
    CHECK(game.popup() == Popup::kMap);
    player.tap(middle + 420.0f + 150.0f, 163.0f);
    CHECK(game.match().target().on && game.match().fliesAlone());
    player.picture("12-map");
    player.tap(middle + 420.0f + 150.0f, 69.0f);
    CHECK(game.popup() == Popup::kNone);
    const Vec3 goal = game.match().target().place;
    for (float t = 0.0f; t < 80.0f && hero.travel() != Travel::kGround && hero.travel() != Travel::kSwimming; t += 0.2f) {
        player.wait(0.2f);
    }
    CHECK(std::hypot(hero.position().x - goal.x, hero.position().z - goal.z) < 12.0f);
    player.wait(0.3f);
    CHECK(!game.match().target().on);  // reached
    // And once more by hand.
    game.match().player().board(Flight::across(0.2f, game.world().scale()));
    player.wait(9.0f);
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
    // A dance ends with the first step, and the view is back. A shot would end it too, so no enemy is near.
    for (Bot& bot : game.match().bots().list()) {
        if (length(bot.body.position() - hero.position()) < 260.0f) {
            bot.body.placeOnGround(game.world(), -300.0f, 300.0f);
        }
    }
    game.match().battle().bag().heal(Inventory::kFullHealth);
    const float looked = game.match().yaw();
    game.match().dance(5);
    player.wait(1.5f);
    CHECK(game.match().dancing() == 5 && std::fabs(std::remainder(game.match().yaw() - looked, 6.2831853f)) > 1.5f && game.match().danceMusic(Sound::kDanceBright) > 0.5f);
    player.frame({{PointerEvent::Type::kDown, 1, at(stick, 690.0f)}});
    player.frame({{PointerEvent::Type::kMove, 1, at(stick, 640.0f)}});
    CHECK(game.match().dancing() < 0 && std::fabs(std::remainder(game.match().yaw() - looked, 6.2831853f)) < 0.05f);
    player.frame({{PointerEvent::Type::kUp, 1, {}}});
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
    player.tap(middle + 105.0f, 345.0f);
    CHECK(game.popup() == Popup::kMap && game.match().target().on);
    CHECK_NEAR(game.match().target().place.x, 95.0f * game.world().scale());
    CHECK_NEAR(game.match().target().place.z, -95.0f * game.world().scale());
    player.picture("21-map");
    // The same place again takes it away. Beside the map closes it.
    player.tap(middle + 105.0f, 345.0f);
    CHECK(!game.match().target().on);
    player.tap(middle - 480.0f, 700.0f);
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
    for (Bot& bot : game.match().bots().list()) {
        bot.alive = bot.alive && bot.team != 0;  // no friends any more
    }
    battle.bag().hurt(500.0f);
    player.wait(2.4f);
    CHECK(game.popup() == Popup::kOut);
    CHECK(!game.match().won() && game.match().rank() > 1);
    CHECK(game.save().coins > coins);
    player.picture("24-eliminated");
    // Watching the others: the arrows change the player, Back ends it, and the result is still there.
    CHECK(game.match().canWatch());
    player.tap(middle, 754.0f);
    CHECK(game.popup() == Popup::kNone && game.match().watching());
    const Bot* first = game.match().watched();
    player.wait(1.0f);
    player.picture("56-watching");
    player.tap(middle + 330.0f, 826.0f);
    CHECK(game.match().watching() && game.match().watched() != first);
    player.tap(middle - 330.0f, 826.0f);
    CHECK(game.match().watched() == first);
    // Who is knocked out is left after a moment.
    for (Bot& bot : game.match().bots().list()) {
        if (&bot == first) {
            bot.alive = false;
            bot.sinceDown = 0.0f;
        }
    }
    player.wait(2.4f);
    CHECK(game.match().watching() && game.match().watched() != first);
    const int paid = game.save().coins;
    game.backPressed();
    player.wait(0.3f);
    CHECK(game.popup() == Popup::kOut && !game.match().watching() && game.save().coins == paid);
    player.tap(middle + 431.0f, 754.0f);
    // The first match gives a title.
    CHECK(game.popup() == Popup::kRankUp && game.save().hasTitle(0) && game.save().seasonMatches == 1);
    player.wait(2.0f);
    player.picture("55-title");
    player.tap(middle, 812.0f);
    CHECK(game.popup() == Popup::kNone);
    for (float t = 0.0f; t < 10.0f && game.screen() != Screen::kMatch; t += 0.2f) {
        player.wait(0.2f);
    }
    CHECK(game.screen() == Screen::kMatch);
    CHECK(!game.match().eliminated() && battle.bag().health() == Inventory::kFullHealth);
    // The last one on the island wins.
    game.match().holdWaiting(0.0f);
    player.wait(0.1f);
    game.match().player().placeOnGround(game.world(), 20.0f, 40.0f);
    player.keepAlive = true;
    player.wait(0.6f);
    CHECK(!game.match().won());
    for (Bot& bot : game.match().bots().list()) {
        bot.alive = bot.alive && bot.team == 0;
    }
    player.wait(1.0f);
    CHECK(game.match().won() && game.match().rank() == 1);
    player.picture("35-won");
    player.wait(3.0f);
    CHECK(game.popup() == Popup::kOut && game.save().wins == 1);
    player.picture("36-winner");
    CHECK(game.save().points >= 40 && game.save().seasonBest >= 1);
    player.tap(middle - 168.0f, 754.0f);
    CHECK(game.popup() == Popup::kRankUp);
    player.wait(0.3f);
    player.picture("56-rank-up");
    player.tap(middle, 400.0f);
    player.wait(2.0f);
    player.picture("57-rank-up");
    player.tap(middle, 812.0f);
    CHECK(game.screen() == Screen::kLobby);
    CHECK(game.popup() == Popup::kNone);
    // Leaving in the middle counts as well.
    const int played = game.save().seasonMatches;
    player.tap(-220.0f, 775.0f);
    for (float t = 0.0f; t < 90.0f && game.screen() != Screen::kMatch; t += 0.1f) {
        player.wait(0.1f);
    }
    player.wait(0.5f);
    game.match().holdWaiting(0.0f);
    player.wait(0.1f);
    CHECK(game.match().phase() == Match::Phase::kPlaying);
    game.backPressed();
    player.wait(0.2f);
    player.tap(middle, 598.0f);
    player.wait(0.6f);
    CHECK(game.screen() == Screen::kLobby && game.save().seasonMatches == played + 1);
    // Two months later a new season begins.
    host.day += 60;
    player.wait(0.5f);
    CHECK(game.popup() == Popup::kSeasonEnd && game.save().season == 2 && game.save().points == 0 && game.save().past.size() == 1);
    player.picture("58-season");
    player.tap(middle, 719.0f);
    CHECK(game.popup() == Popup::kNone);

    game.paused();
    // A new start finds the saved choices.
    Game again(host);
    CHECK(again.save().toText() == game.save().toText());

    game.releaseGpu();
    playOnline(argv[1], pictures);
    CHECK(glGetError() == GL_NO_ERROR);
    return finishTests("play_tests");
}
