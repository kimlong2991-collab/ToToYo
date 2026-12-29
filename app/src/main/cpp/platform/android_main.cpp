#include <android/input.h>
#include <android/looper.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <time.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/frame_clock.h"
#include "core/log.h"
#include "game/game.h"
#include "platform/android_host.h"
#include "platform/audio_output.h"
#include "platform/egl_window.h"

namespace totoyo {
namespace {

int64_t nowNanos() {
    timespec time{};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<int64_t>(time.tv_sec) * 1000000000LL + time.tv_nsec;
}

class App {
public:
    explicit App(android_app* app) : app_(app), host_(app->activity), game_(host_) {
        app_->userData = this;
        app_->onAppCmd = [](android_app* source, int32_t command) {
            static_cast<App*>(source->userData)->onCommand(command);
        };
        // Volume goes to Android as normal. Back comes through MainActivity.
        android_app_set_key_event_filter(app_, [](const GameActivityKeyEvent*) { return false; });
    }

    ~App() { game_.releaseGpu(); }

    void run() {
        while (true) {
            pollSystem();
            if (app_->destroyRequested != 0) {
                return;
            }
            readTouches();
            while (AndroidHost::takeBackPress()) {
                game_.backPressed();
            }
            if (canDraw()) {
                frame();
            }
            events_.clear();
        }
    }

private:
    bool canDraw() const { return resumed_ && window_.attached() && gameReady_; }

    // Handles everything Android has queued. Sleeps, using no battery, while there is
    // nothing to draw.
    void pollSystem() {
        while (app_->destroyRequested == 0) {
            android_poll_source* source = nullptr;
            const int timeoutMillis = canDraw() ? 0 : -1;
            const int result = ALooper_pollOnce(timeoutMillis, nullptr, nullptr,
                                                reinterpret_cast<void**>(&source));
            if (source != nullptr) {
                source->process(app_, source);
            }
            if (result == ALOOPER_POLL_TIMEOUT || result == ALOOPER_POLL_ERROR) {
                return;
            }
        }
    }

    void onCommand(int32_t command) {
        switch (command) {
            case APP_CMD_INIT_WINDOW:
                attachWindow();
                break;
            case APP_CMD_TERM_WINDOW:
                window_.detach();
                break;
            case APP_CMD_RESUME:
                resumed_ = true;
                sound_.start();
                host_.resumeMic();
                askedRate_ = 0;  // Android may have changed the screen mode
                clock_.reset();
                break;
            case APP_CMD_PAUSE:
                resumed_ = false;
                sound_.stop();
                host_.pauseMic();
                // Fingers may be lifted while the app is away.
                events_.push_back({PointerEvent::Type::kCancel, 0, {}});
                game_.paused();
                break;
            default:
                break;
        }
    }

    void attachWindow() {
        EglWindow::AttachResult result = window_.attach(app_->window);
        if (result == EglWindow::AttachResult::kContextLost) {
            game_.releaseGpu();
            gameReady_ = false;
            result = window_.attach(app_->window);
        }
        if (result == EglWindow::AttachResult::kContextCreated) {
            gameReady_ = game_.createGpu();
        } else if (result != EglWindow::AttachResult::kContextKept) {
            LOG_ERROR("Could not connect OpenGL to the window");
        }
        clock_.reset();
        askedRate_ = 0;
    }

    void addEvent(PointerEvent::Type type, const GameActivityPointerAxes& pointer) {
        events_.push_back({type, pointer.id,
                           {GameActivityPointerAxes_getX(&pointer),
                            GameActivityPointerAxes_getY(&pointer)}});
    }

    void readTouches() {
        android_input_buffer* input = android_app_swap_input_buffers(app_);
        if (input == nullptr) {
            return;
        }
        for (uint64_t i = 0; i < input->motionEventsCount; ++i) {
            const GameActivityMotionEvent& event = input->motionEvents[i];
            const auto changed = static_cast<uint32_t>(
                (event.action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
            const uint32_t count = std::min<uint32_t>(
                event.pointerCount, GAMEACTIVITY_MAX_NUM_POINTERS_IN_MOTION_EVENT);
            switch (event.action & AMOTION_EVENT_ACTION_MASK) {
                case AMOTION_EVENT_ACTION_DOWN:
                case AMOTION_EVENT_ACTION_POINTER_DOWN:
                    if (changed < count) {
                        addEvent(PointerEvent::Type::kDown, event.pointers[changed]);
                    }
                    break;
                case AMOTION_EVENT_ACTION_UP:
                case AMOTION_EVENT_ACTION_POINTER_UP:
                    if (changed < count) {
                        addEvent(PointerEvent::Type::kUp, event.pointers[changed]);
                    }
                    break;
                case AMOTION_EVENT_ACTION_MOVE:
                    for (uint32_t p = 0; p < count; ++p) {
                        addEvent(PointerEvent::Type::kMove, event.pointers[p]);
                    }
                    break;
                case AMOTION_EVENT_ACTION_CANCEL:
                    events_.push_back({PointerEvent::Type::kCancel, 0, {}});
                    break;
                default:
                    break;
            }
        }
        android_app_clear_motion_events(input);
    }

    void frame() {
        if (askedRate_ != game_.fpsLimit()) {
            askedRate_ = game_.fpsLimit();
            host_.useFrameRate(askedRate_);
            window_.setFrameRate(app_->window, askedRate_);
        }
        sound_.keepAlive();
        waitForNextFrame();
        ScreenSize screen;
        window_.size(&screen.width, &screen.height);
        ARect cutout{};
        GameActivity_getWindowInsets(app_->activity, GAMECOMMON_INSETS_TYPE_DISPLAY_CUTOUT, &cutout);
        screen.cutLeft = cutout.left;
        screen.cutRight = cutout.right;

        game_.frame(clock_.tick(nowNanos()), screen, events_, 0);
        if (!window_.swap()) {
            attachWindow();
        }
    }

    // Keeps to the frame rate from the settings on fast screens, which saves battery.
    void waitForNextFrame() {
        // At full speed the screen itself sets the pace.
        if (game_.fpsLimit() >= host_.fastestScreen()) {
            return;
        }
        const int64_t frameNanos = 1000000000LL / game_.fpsLimit();
        const int64_t now = nowNanos();
        // Waking up a little early leaves the exact moment to the screen itself.
        const int64_t wait = nextFrame_ - now - 1500000;
        if (wait > 0 && wait <= frameNanos) {
            const timespec sleep{0, static_cast<long>(wait)};
            nanosleep(&sleep, nullptr);
        }
        nextFrame_ = std::max(nextFrame_ + frameNanos, nowNanos());
    }

    android_app* app_;
    AndroidHost host_;
    EglWindow window_;  // before game_, so the context outlives the game's GPU objects
    Game game_;
    AudioOutput sound_{game_.mixer()};  // after game_, so it stops first
    FrameClock clock_;
    std::vector<PointerEvent> events_;
    int64_t nextFrame_ = 0;
    int askedRate_ = 0;
    bool gameReady_ = false;
    bool resumed_ = false;
};

}  // namespace
}  // namespace totoyo

extern "C" void android_main(android_app* app) {
    totoyo::App(app).run();
}
