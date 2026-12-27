#include <android/input.h>
#include <android/looper.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <time.h>

#include <cstdint>

#include "platform/egl_window.h"
#include "core/frame_clock.h"
#include "core/log.h"
#include "render/triangle_renderer.h"

namespace totoyo {
namespace {

int64_t nowNanos() {
    timespec time{};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<int64_t>(time.tv_sec) * 1000000000LL + time.tv_nsec;
}

class App {
public:
    explicit App(android_app* app) : app_(app) {
        app_->userData = this;
        app_->onAppCmd = [](android_app* source, int32_t command) {
            static_cast<App*>(source->userData)->onCommand(command);
        };
        // The game has no key controls yet, so Back and volume go to Android as normal.
        android_app_set_key_event_filter(app_, [](const GameActivityKeyEvent*) { return false; });
    }

    void run() {
        while (true) {
            pollSystem();
            if (app_->destroyRequested != 0) {
                return;
            }
            readTouches();
            if (canDraw()) {
                frame();
            }
        }
    }

private:
    bool canDraw() const { return resumed_ && window_.attached() && sceneReady_; }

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
                clock_.reset();
                break;
            case APP_CMD_PAUSE:
                resumed_ = false;
                touched_ = false;
                break;
            default:
                break;
        }
    }

    void attachWindow() {
        switch (window_.attach(app_->window)) {
            case EglWindow::AttachResult::kContextCreated:
                // Old GPU handles died with the old context, so start from a clean object.
                scene_ = TriangleRenderer();
                sceneReady_ = scene_.create();
                break;
            case EglWindow::AttachResult::kContextKept:
                break;
            case EglWindow::AttachResult::kFailed:
                LOG_ERROR("Could not connect OpenGL to the window");
                break;
        }
        clock_.reset();
    }

    void readTouches() {
        android_input_buffer* input = android_app_swap_input_buffers(app_);
        if (input == nullptr) {
            return;
        }
        for (uint64_t i = 0; i < input->motionEventsCount; ++i) {
            switch (input->motionEvents[i].action & AMOTION_EVENT_ACTION_MASK) {
                case AMOTION_EVENT_ACTION_DOWN:
                    touched_ = true;
                    break;
                case AMOTION_EVENT_ACTION_UP:
                case AMOTION_EVENT_ACTION_CANCEL:
                    touched_ = false;
                    break;
                default:
                    break;
            }
        }
        android_app_clear_motion_events(input);
    }

    void frame() {
        scene_.update(clock_.tick(nowNanos()), touched_);

        int width = 0;
        int height = 0;
        window_.size(&width, &height);
        scene_.draw(width, height);

        if (window_.swap() != EglWindow::SwapResult::kOk) {
            attachWindow();
        }
    }

    android_app* app_;
    EglWindow window_;
    TriangleRenderer scene_;
    FrameClock clock_;
    bool sceneReady_ = false;
    bool resumed_ = false;
    bool touched_ = false;
};

}  // namespace
}  // namespace totoyo

extern "C" void android_main(android_app* app) {
    totoyo::App(app).run();
}
