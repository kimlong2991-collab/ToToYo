#include "platform/egl_window.h"

#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include <dlfcn.h>

#include "core/log.h"

namespace totoyo {

EglWindow::~EglWindow() {
    detach();
    destroyContext();
    if (display_ != EGL_NO_DISPLAY) {
        eglTerminate(display_);
    }
}

bool EglWindow::openDisplay() {
    if (display_ != EGL_NO_DISPLAY) {
        return true;
    }
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY || eglInitialize(display_, nullptr, nullptr) != EGL_TRUE) {
        LOG_ERROR("eglInitialize failed: 0x%x", eglGetError());
        display_ = EGL_NO_DISPLAY;
        return false;
    }
    // The 3D world has its own depth buffer, so the window needs none.
    const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
                                 EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
                                 EGL_RED_SIZE,        8,
                                 EGL_GREEN_SIZE,      8,
                                 EGL_BLUE_SIZE,       8,
                                 EGL_NONE};
    EGLint count = 0;
    if (eglChooseConfig(display_, attributes, &config_, 1, &count) != EGL_TRUE || count < 1) {
        LOG_ERROR("No OpenGL ES 3.0 screen format found");
        eglTerminate(display_);
        display_ = EGL_NO_DISPLAY;
        return false;
    }
    return true;
}

EglWindow::AttachResult EglWindow::attach(ANativeWindow* window) {
    detach();
    if (contextLost_) {
        contextLost_ = false;
        destroyContext();
        return AttachResult::kContextLost;
    }
    if (window == nullptr || !openDisplay()) {
        return AttachResult::kFailed;
    }

    surface_ = eglCreateWindowSurface(display_, config_, window, nullptr);
    if (surface_ == EGL_NO_SURFACE) {
        LOG_ERROR("eglCreateWindowSurface failed: 0x%x", eglGetError());
        return AttachResult::kFailed;
    }

    if (context_ != EGL_NO_CONTEXT) {
        if (eglMakeCurrent(display_, surface_, surface_, context_) == EGL_TRUE) {
            return AttachResult::kContextKept;
        }
        LOG_INFO("OpenGL context was lost: 0x%x", eglGetError());
        detach();
        destroyContext();
        return AttachResult::kContextLost;
    }

    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, contextAttributes);
    if (context_ == EGL_NO_CONTEXT ||
        eglMakeCurrent(display_, surface_, surface_, context_) != EGL_TRUE) {
        LOG_ERROR("OpenGL ES 3.0 context failed: 0x%x", eglGetError());
        detach();
        destroyContext();
        return AttachResult::kFailed;
    }
    eglSwapInterval(display_, 1);
    LOG_INFO("OpenGL ready: %s, %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
             reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    return AttachResult::kContextCreated;
}

void EglWindow::detach() {
    if (surface_ == EGL_NO_SURFACE) {
        return;
    }
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display_, surface_);
    surface_ = EGL_NO_SURFACE;
}

void EglWindow::destroyContext() {
    if (context_ != EGL_NO_CONTEXT) {
        eglDestroyContext(display_, context_);
        context_ = EGL_NO_CONTEXT;
    }
}

bool EglWindow::swap() {
    if (eglSwapBuffers(display_, surface_) == EGL_TRUE) {
        return true;
    }
    const EGLint error = eglGetError();
    LOG_ERROR("eglSwapBuffers failed: 0x%x", error);
    contextLost_ = error == EGL_CONTEXT_LOST;
    return false;
}

void EglWindow::setFrameRate(ANativeWindow* window, int framesPerSecond) const {
    // Exists since Android 11, so it is looked up instead of linked.
    using SetFrameRate = int32_t (*)(ANativeWindow*, float, int8_t);
    static const auto set = reinterpret_cast<SetFrameRate>(
        dlsym(dlopen("libandroid.so", RTLD_NOW), "ANativeWindow_setFrameRate"));
    if (set != nullptr && window != nullptr) {
        constexpr int8_t kDefaultCompatibility = 0;
        set(window, static_cast<float>(framesPerSecond), kDefaultCompatibility);
    }
}

void EglWindow::size(int* width, int* height) const {
    EGLint w = 0;
    EGLint h = 0;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &w);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &h);
    *width = w;
    *height = h;
}

}  // namespace totoyo
