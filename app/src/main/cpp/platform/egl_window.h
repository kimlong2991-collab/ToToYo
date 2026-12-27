#pragma once

#include <EGL/egl.h>

struct ANativeWindow;

namespace totoyo {

// Connects OpenGL ES 3.0 to the phone's window.
//
// Android takes the window away whenever the app goes to the background. The context is kept
// through that, so GPU resources stay loaded.
class EglWindow {
public:
    enum class AttachResult {
        kFailed,
        kContextKept,
        kContextCreated,
        // Android dropped the old context, and no context is current now. Free the GPU
        // objects, then call attach() again.
        kContextLost,
    };

    ~EglWindow();

    AttachResult attach(ANativeWindow* window);
    void detach();

    // Shows the finished frame. Returns false if the window must be attached again.
    bool swap();
    // Tells Android how fast the game draws. Without this some phones stay at 60.
    void setFrameRate(ANativeWindow* window, int framesPerSecond) const;
    bool attached() const { return surface_ != EGL_NO_SURFACE; }
    // Reads the current size from the surface, so rotation and resizing are always followed.
    void size(int* width, int* height) const;

private:
    bool openDisplay();
    void destroyContext();

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = nullptr;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
    bool contextLost_ = false;
};

}  // namespace totoyo
