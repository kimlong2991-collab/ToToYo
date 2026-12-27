#include "render/scene_target.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"

namespace totoyo {
namespace {

constexpr char kCopyVertex[] = R"(#version 300 es
out vec2 vPlace;
void main() {
    vPlace = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(vPlace * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr char kCopyFragment[] = R"(#version 300 es
precision mediump float;
in vec2 vPlace;
uniform sampler2D uPicture;
out vec4 fragColor;
void main() {
    fragColor = vec4(texture(uPicture, vPlace).rgb, 1.0);
}
)";

}  // namespace

bool SceneTarget::create() {
    glGenVertexArrays(1, &emptyArray_);
    return copyProgram_.create(kCopyVertex, kCopyFragment);
}

void SceneTarget::destroy() {
    freeBuffers();
    glDeleteVertexArrays(1, &emptyArray_);
    emptyArray_ = 0;
    copyProgram_.destroy();
}

void SceneTarget::freeBuffers() {
    glDeleteFramebuffers(1, &drawBuffer_);
    glDeleteFramebuffers(1, &resolveBuffer_);
    glDeleteRenderbuffers(1, &colorStore_);
    glDeleteRenderbuffers(1, &depthStore_);
    glDeleteTextures(1, &picture_);
    drawBuffer_ = resolveBuffer_ = colorStore_ = depthStore_ = picture_ = 0;
    width_ = height_ = 0;
    samples_ = -1;
}

bool SceneTarget::resize(int width, int height, int samples) {
    GLint most = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &most);
    samples = std::min(samples, static_cast<int>(most));
    if (width == width_ && height == height_ && samples == samples_) {
        return true;
    }
    freeBuffers();

    glGenTextures(1, &picture_);
    glBindTexture(GL_TEXTURE_2D, picture_);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenRenderbuffers(1, &depthStore_);
    glBindRenderbuffer(GL_RENDERBUFFER, depthStore_);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);

    glGenFramebuffers(1, &drawBuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, drawBuffer_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthStore_);
    if (samples > 0) {
        glGenRenderbuffers(1, &colorStore_);
        glBindRenderbuffer(GL_RENDERBUFFER, colorStore_);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                  colorStore_);
    } else {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture_, 0);
    }
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (samples > 0) {
        glGenFramebuffers(1, &resolveBuffer_);
        glBindFramebuffer(GL_FRAMEBUFFER, resolveBuffer_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture_, 0);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    width_ = width;
    height_ = height;
    samples_ = samples;
    return complete;
}

void SceneTarget::begin(int screenWidth, int screenHeight, float scale, int samples) {
    screenWidth_ = screenWidth;
    screenHeight_ = screenHeight;
    const auto scaled = [scale](int size) {
        return std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * scale)));
    };
    if (!resize(scaled(screenWidth), scaled(screenHeight), samples)) {
        LOG_ERROR("Off-screen picture failed at %d samples", samples);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, drawBuffer_);
    glViewport(0, 0, width_, height_);
}

void SceneTarget::end(GLuint screen) {
    const GLenum depth = GL_DEPTH_ATTACHMENT;
    if (samples_ > 0) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, drawBuffer_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolveBuffer_);
        glBlitFramebuffer(0, 0, width_, height_, 0, 0, width_, height_, GL_COLOR_BUFFER_BIT,
                          GL_NEAREST);
        const GLenum done[] = {GL_COLOR_ATTACHMENT0, depth};
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, done);
    } else {
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, screen);
    glViewport(0, 0, screenWidth_, screenHeight_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    copyProgram_.use();
    copyProgram_.set("uPicture", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, picture_);
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace totoyo
