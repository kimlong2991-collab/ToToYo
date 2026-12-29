// The game in a window on a Linux PC, with X11 and EGL only. For testing without a phone.
//
// Mouse = finger. In a match: WASD move, right mouse button looks around, left mouse button taps,
// F fire, E aim, Space jump, C crouch, Z lie down, R reload, G grenade, Shift sprint, Tab backpack,
// V drive, Esc back.
#include <EGL/egl.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <signal.h>
#include <time.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <utility>

#include "core/frame_clock.h"
#include "core/log.h"
#include "game/game.h"

namespace totoyo {
namespace {

int64_t nowNanos() {
    timespec time{};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<int64_t>(time.tv_sec) * 1000000000LL + time.tv_nsec;
}

class PcHost : public Host {
public:
    PcHost(std::string assets, std::string folder) : assets_(std::move(assets)), folder_(std::move(folder)) {}

    std::vector<uint8_t> loadAsset(const char* name) override {
        // The game data lies in the folder "content" beside "app" (from ToToYo-server.zip).
        for (const std::string& folder : {assets_ + "/", assets_ + "/../../../../content/"}) {
            std::ifstream file(folder + name, std::ios::binary);
            if (file) {
                return {std::istreambuf_iterator<char>(file), {}};
            }
        }
        return {};
    }
    std::string saveFile() const override { return folder_ + "/totoyo.save"; }
    // A download may lie beside the save file: scripts/make_content.sh writes it.
    std::string contentFolder() const override { return folder_ + "/content"; }
    DownloadStatus downloadStatus() const override {
        DownloadStatus status;
        Content content;
        if (content.open(contentFolder())) {
            status = {DownloadStatus::State::kReady, 1, 1, content.revision()};
        }
        return status;
    }
    void startDownload() override {}
    void pauseDownload() override {}
    bool connectionCostsMoney() const override { return false; }
    int fastestScreen() const override { return 60; }
    int64_t today() const override { return time(nullptr) / 86400; }
    uint32_t randomSeed() const override { return static_cast<uint32_t>(nowNanos()); }
    void quit() override { closed = true; }

    bool closed = false;

private:
    std::string assets_;
    std::string folder_;
};

// Sound goes to the program aplay, which nearly every Linux has. Without it the game is silent.
class PcSound {
public:
    explicit PcSound(Mixer& mixer) : mixer_(mixer) {
        signal(SIGPIPE, SIG_IGN);
        pipe_ = popen("aplay -q -t raw -f FLOAT_LE -r 48000 -c 2 --buffer-time=60000 - 2>/dev/null", "w");
        if (pipe_ != nullptr) {
            thread_ = std::thread([this] {
                std::array<float, 960> samples{};
                while (running_) {
                    mixer_.render(samples.data(), 480, 48000);
                    if (fwrite(samples.data(), sizeof(float), samples.size(), pipe_) != samples.size()) {
                        return;
                    }
                    fflush(pipe_);
                }
            });
        }
    }
    ~PcSound() {
        running_ = false;
        if (thread_.joinable()) {
            thread_.join();
        }
        if (pipe_ != nullptr) {
            pclose(pipe_);
        }
    }

private:
    Mixer& mixer_;
    FILE* pipe_ = nullptr;
    std::atomic<bool> running_{true};
    std::thread thread_;
};

class Keyboard {
public:
    // Every key is a finger on the control that it stands for.
    void key(KeySym key, bool down, const ScreenSize& screen, std::vector<PointerEvent>* events) {
        switch (key) {
            case XK_w: up_ = down; stick(screen, events); return;
            case XK_s: down_ = down; stick(screen, events); return;
            case XK_a: left_ = down; stick(screen, events); return;
            case XK_d: right_ = down; stick(screen, events); return;
            case XK_f: press(MatchButton::kFire, down, screen, events); return;
            case XK_e: press(MatchButton::kAim, down, screen, events); return;
            case XK_space: press(MatchButton::kJump, down, screen, events); return;
            case XK_c: press(MatchButton::kCrouch, down, screen, events); return;
            case XK_z: press(MatchButton::kProne, down, screen, events); return;
            case XK_r: press(MatchButton::kReload, down, screen, events); return;
            case XK_g: press(MatchButton::kGrenade, down, screen, events); return;
            case XK_Shift_L: press(MatchButton::kSprint, down, screen, events); return;
            case XK_Tab: press(MatchButton::kBag, down, screen, events); return;
            case XK_v: press(MatchButton::kDrive, down, screen, events); return;
            default: return;
        }
    }

private:
    static Point2 placeOf(MatchButton id, const ScreenSize& screen) {
        // As in ControlLayout::place, without what the player changed.
        const ControlLayout::Control& c = ControlLayout::kControls[ControlLayout::indexOf(id)];
        const float unit = static_cast<float>(screen.height) / 900.0f;
        const float width = static_cast<float>(screen.width) / unit;
        return {(c.fromRight ? width - 24.0f - c.x : 24.0f + c.x) * unit, (c.fromBottom ? 900.0f - c.y : c.y) * unit};
    }
    static void press(MatchButton id, bool down, const ScreenSize& screen, std::vector<PointerEvent>* events) {
        events->push_back({down ? PointerEvent::Type::kDown : PointerEvent::Type::kUp, 20 + static_cast<int>(id), placeOf(id, screen)});
    }
    void stick(const ScreenSize& screen, std::vector<PointerEvent>* events) {
        const Point2 middle = placeOf(MatchButton::kStick, screen);
        const float x = static_cast<float>(right_) - static_cast<float>(left_);
        const float y = static_cast<float>(down_) - static_cast<float>(up_);
        const bool wanted = x != 0.0f || y != 0.0f;
        if (wanted && !held_) {
            events->push_back({PointerEvent::Type::kDown, 10, middle});
        }
        const float far = static_cast<float>(screen.height) * 0.12f;
        events->push_back({wanted ? PointerEvent::Type::kMove : PointerEvent::Type::kUp, 10, {middle.x + x * far, middle.y + y * far}});
        held_ = wanted;
    }

    bool up_ = false;
    bool down_ = false;
    bool left_ = false;
    bool right_ = false;
    bool held_ = false;
};

int run(const std::string& assets, const std::string& folder, int frames) {
    Display* display = XOpenDisplay(nullptr);
    if (display == nullptr) {
        std::fprintf(stderr, "There is no X11 screen\n");
        return 1;
    }
    const EGLDisplay egl = eglGetDisplay(reinterpret_cast<EGLNativeDisplayType>(display));
    constexpr EGLint kConfig[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    constexpr EGLint kContext[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (eglInitialize(egl, nullptr, nullptr) != EGL_TRUE || eglChooseConfig(egl, kConfig, &config, 1, &count) != EGL_TRUE || count < 1) {
        std::fprintf(stderr, "OpenGL ES 3 is missing\n");
        return 1;
    }
    EGLint visual = 0;
    eglGetConfigAttrib(egl, config, EGL_NATIVE_VISUAL_ID, &visual);
    XVisualInfo wanted{};
    wanted.visualid = static_cast<VisualID>(visual);
    XVisualInfo* info = XGetVisualInfo(display, VisualIDMask, &wanted, &count);
    if (info == nullptr) {
        return 1;
    }
    XSetWindowAttributes attributes{};
    attributes.colormap = XCreateColormap(display, DefaultRootWindow(display), info->visual, AllocNone);
    attributes.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask;
    ScreenSize screen{1600, 720, 0, 0};
    const Window window = XCreateWindow(display, DefaultRootWindow(display), 0, 0, static_cast<unsigned>(screen.width), static_cast<unsigned>(screen.height), 0, info->depth,
                                        InputOutput, info->visual, CWColormap | CWEventMask, &attributes);
    XFree(info);
    XStoreName(display, window, "ToToYo - Anime Battle Royale");
    Atom close = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &close, 1);
    XMapWindow(display, window);
    const EGLSurface surface = eglCreateWindowSurface(egl, config, static_cast<EGLNativeWindowType>(window), nullptr);
    const EGLContext context = eglCreateContext(egl, config, EGL_NO_CONTEXT, kContext);
    if (eglMakeCurrent(egl, surface, surface, context) != EGL_TRUE) {
        std::fprintf(stderr, "OpenGL ES 3 does not work in this window\n");
        return 1;
    }
    eglSwapInterval(egl, 1);

    PcHost host(assets, folder);
    bool fine = false;
    {
        Game game(host);
        PcSound sound(game.mixer());
        fine = game.createGpu();
        FrameClock clock;
        Keyboard keyboard;
        std::vector<PointerEvent> events;
        for (int frame = 0; fine && !host.closed && (frames == 0 || frame < frames); ++frame) {
            events.clear();
            while (XPending(display) > 0) {
                XEvent event;
                XNextEvent(display, &event);
                if (event.type == ConfigureNotify) {
                    screen.width = event.xconfigure.width;
                    screen.height = event.xconfigure.height;
                } else if (event.type == ClientMessage && static_cast<Atom>(event.xclient.data.l[0]) == close) {
                    game.paused();
                    host.closed = true;
                } else if (event.type == KeyRelease && XPending(display) > 0) {
                    // A held key sends pairs of up and down. They are not real.
                    XEvent next;
                    XPeekEvent(display, &next);
                    if (next.type == KeyPress && next.xkey.time == event.xkey.time && next.xkey.keycode == event.xkey.keycode) {
                        XNextEvent(display, &next);
                    } else {
                        keyboard.key(XLookupKeysym(&event.xkey, 0), false, screen, &events);
                    }
                } else if (event.type == KeyPress || event.type == KeyRelease) {
                    const KeySym key = XLookupKeysym(&event.xkey, 0);
                    if (key == XK_Escape && event.type == KeyPress) {
                        game.backPressed();
                    } else {
                        keyboard.key(key, event.type == KeyPress, screen, &events);
                    }
                } else if ((event.type == ButtonPress || event.type == ButtonRelease) && (event.xbutton.button == 1 || event.xbutton.button == 3)) {
                    const Point2 at{static_cast<float>(event.xbutton.x), static_cast<float>(event.xbutton.y)};
                    events.push_back({event.type == ButtonPress ? PointerEvent::Type::kDown : PointerEvent::Type::kUp, event.xbutton.button == 1 ? 0 : 1, at});
                } else if (event.type == MotionNotify) {
                    const Point2 at{static_cast<float>(event.xmotion.x), static_cast<float>(event.xmotion.y)};
                    if ((event.xmotion.state & Button1Mask) != 0) {
                        events.push_back({PointerEvent::Type::kMove, 0, at});
                    }
                    if ((event.xmotion.state & Button3Mask) != 0) {
                        events.push_back({PointerEvent::Type::kMove, 1, at});
                    }
                }
            }
            game.frame(clock.tick(nowNanos()), screen, events, 0);
            eglSwapBuffers(egl, surface);
        }
        game.releaseGpu();
    }
    eglMakeCurrent(egl, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglTerminate(egl);
    XDestroyWindow(display, window);
    XCloseDisplay(display);
    return fine ? 0 : 1;
}

}  // namespace
}  // namespace totoyo

// totoyo_pc <assets folder> [folder for the save file] [number of frames, for tests]
int main(int count, char** arguments) {
    if (count < 2) {
        std::fprintf(stderr, "Usage: totoyo_pc <path to app/src/main/assets> [save folder]\n");
        return 1;
    }
    return totoyo::run(arguments[1], count > 2 ? arguments[2] : ".", count > 3 ? std::atoi(arguments[3]) : 0);
}
