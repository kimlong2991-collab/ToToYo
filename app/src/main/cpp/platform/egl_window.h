#pragma once

#include <EGL/egl.h>

struct ANativeWindow;

namespace totoyo {

// Connects OpenGL ES 3.0 to the phone's window.
//
// Android takes the window away whenever the app goes to the background. The context is kept
// through that, so GPU resources stay loaded. If Android drops the context too, attach()
// makes a new one and reports it.
class EglWindow {
public:
    enum class AttachResult { kFailed, kContextKept, kContextCreated };
    enum class SwapResult { kOk, kSurfaceLost, kContextLost };

    ~EglWindow();

    AttachResult attach(ANativeWindow* window);
    void detach();
    void destroy();

    SwapResult swap();
    bool attached() const { return surface_ != EGL_NO_SURFACE; }
    // Reads the current size from the surface, so rotation and resizing are always followed.
    void size(int* width, int* height) const;

private:
    bool openDisplay();

    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = nullptr;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
};

}  // namespace totoyo
