#include "platform/egl_window.h"

#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <initializer_list>

#include "core/log.h"

namespace totoyo {

EglWindow::~EglWindow() {
    destroy();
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

    // Prefer a 24-bit depth buffer and accept 16-bit on older GPUs.
    for (const EGLint depthBits : {24, 16}) {
        const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
                                     EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
                                     EGL_RED_SIZE,        8,
                                     EGL_GREEN_SIZE,      8,
                                     EGL_BLUE_SIZE,       8,
                                     EGL_DEPTH_SIZE,      depthBits,
                                     EGL_NONE};
        EGLint count = 0;
        if (eglChooseConfig(display_, attributes, &config_, 1, &count) == EGL_TRUE && count > 0) {
            return true;
        }
    }
    LOG_ERROR("No OpenGL ES 3.0 screen format found");
    eglTerminate(display_);
    display_ = EGL_NO_DISPLAY;
    return false;
}

EglWindow::AttachResult EglWindow::attach(ANativeWindow* window) {
    detach();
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
        LOG_INFO("OpenGL context was lost, making a new one");
        eglDestroyContext(display_, context_);
        context_ = EGL_NO_CONTEXT;
    }

    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, contextAttributes);
    if (context_ == EGL_NO_CONTEXT ||
        eglMakeCurrent(display_, surface_, surface_, context_) != EGL_TRUE) {
        LOG_ERROR("OpenGL ES 3.0 context failed: 0x%x", eglGetError());
        destroy();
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

void EglWindow::destroy() {
    detach();
    if (display_ == EGL_NO_DISPLAY) {
        return;
    }
    if (context_ != EGL_NO_CONTEXT) {
        eglDestroyContext(display_, context_);
        context_ = EGL_NO_CONTEXT;
    }
    eglTerminate(display_);
    display_ = EGL_NO_DISPLAY;
}

EglWindow::SwapResult EglWindow::swap() {
    if (eglSwapBuffers(display_, surface_) == EGL_TRUE) {
        return SwapResult::kOk;
    }
    const EGLint error = eglGetError();
    LOG_ERROR("eglSwapBuffers failed: 0x%x", error);
    if (error == EGL_CONTEXT_LOST) {
        detach();
        eglDestroyContext(display_, context_);
        context_ = EGL_NO_CONTEXT;
        return SwapResult::kContextLost;
    }
    return SwapResult::kSurfaceLost;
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
