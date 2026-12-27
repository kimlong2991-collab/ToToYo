// Draws the triangle into an off-screen buffer, checks pixels and saves a picture.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <vector>

#include "render/triangle_renderer.h"
#include "tests/check.h"

namespace {

constexpr int kWidth = 800;
constexpr int kHeight = 360;

using Pixel = std::array<int, 3>;

class Picture {
public:
    Picture() : bytes_(static_cast<size_t>(kWidth * kHeight * 4)) {
        glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, bytes_.data());
    }

    // y is counted from the bottom, as in OpenGL.
    Pixel at(int x, int y) const {
        const uint8_t* p = &bytes_[static_cast<size_t>((y * kWidth + x) * 4)];
        return {p[0], p[1], p[2]};
    }

    void save(const char* path) const {
        std::ofstream file(path, std::ios::binary);
        file << "P6\n" << kWidth << ' ' << kHeight << "\n255\n";
        for (int y = kHeight - 1; y >= 0; --y) {
            for (int x = 0; x < kWidth; ++x) {
                for (const int channel : at(x, y)) {
                    file.put(static_cast<char>(channel));
                }
            }
        }
    }

private:
    std::vector<uint8_t> bytes_;
};

bool isBackground(const Pixel& p) {
    return std::abs(p[0] - 10) <= 2 && std::abs(p[1] - 18) <= 2 && std::abs(p[2] - 48) <= 2;
}

bool openContext() {
    const EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (eglInitialize(display, nullptr, nullptr) != EGL_TRUE) {
        return false;
    }
    const EGLint configAttributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
                                       EGL_SURFACE_TYPE,    EGL_PBUFFER_BIT,
                                       EGL_RED_SIZE,        8,
                                       EGL_GREEN_SIZE,      8,
                                       EGL_BLUE_SIZE,       8,
                                       EGL_ALPHA_SIZE,      8,
                                       EGL_DEPTH_SIZE,      24,
                                       EGL_NONE};
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (eglChooseConfig(display, configAttributes, &config, 1, &count) != EGL_TRUE || count < 1) {
        return false;
    }
    const EGLint surfaceAttributes[] = {EGL_WIDTH, kWidth, EGL_HEIGHT, kHeight, EGL_NONE};
    const EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    const EGLSurface surface = eglCreatePbufferSurface(display, config, surfaceAttributes);
    const EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttributes);
    return eglMakeCurrent(display, surface, surface, context) == EGL_TRUE;
}

}  // namespace

int main(int argc, char** argv) {
    if (!openContext()) {
        std::fprintf(stderr, "Could not open an OpenGL ES 3.0 context: 0x%x\n", eglGetError());
        return 1;
    }

    totoyo::TriangleRenderer triangle;
    CHECK(triangle.create());

    triangle.draw(kWidth, kHeight);
    const Picture still;
    CHECK(isBackground(still.at(5, 5)));
    CHECK(isBackground(still.at(kWidth - 5, kHeight - 5)));
    CHECK(!isBackground(still.at(kWidth / 2, kHeight / 2)));
    // Near the top corner: mostly red.
    const Pixel top = still.at(kWidth / 2, kHeight / 2 + 115);
    CHECK(top[0] > 180 && top[1] < 90 && top[2] < 90);
    // Not stretched: at 0.606 units from the center the base ends 109 pixels away.
    CHECK(!isBackground(still.at(kWidth / 2 - 100, kHeight / 2 - 61)));
    CHECK(isBackground(still.at(kWidth / 2 - 116, kHeight / 2 - 61)));
    if (argc > 1) {
        still.save(argv[1]);
    }

    // Touching makes it brighter, letting go fades it back.
    const Pixel before = still.at(kWidth / 2, kHeight / 2);
    for (int i = 0; i < 30; ++i) {
        triangle.update(1.0f / 60.0f, true);
    }
    triangle.draw(kWidth, kHeight);
    const Pixel touched = Picture().at(kWidth / 2, kHeight / 2);
    CHECK(touched[2] > before[2] + 40);
    for (int i = 0; i < 30; ++i) {
        triangle.update(1.0f / 60.0f, false);
    }
    triangle.draw(kWidth, kHeight);
    const Pixel released = Picture().at(kWidth / 2, kHeight / 2);
    CHECK(std::abs(released[2] - before[2]) <= 3);

    CHECK(glGetError() == GL_NO_ERROR);
    triangle.destroy();
    CHECK(glGetError() == GL_NO_ERROR);
    return finishTests("render_tests");
}
