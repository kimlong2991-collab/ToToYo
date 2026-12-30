#include "render/scene_target.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"

namespace totoyo {
namespace {

constexpr char kFullVertex[] = R"(#version 300 es
out vec2 vPlace;
void main() {
    vPlace = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(vPlace * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr char kBrightFragment[] = R"(#version 300 es
precision mediump float;
in vec2 vPlace;
uniform sampler2D uPicture;
uniform vec2 uStep;
out vec4 fragColor;
void main() {
    vec3 c = texture(uPicture, vPlace + uStep * vec2(-1.0, -1.0)).rgb +
             texture(uPicture, vPlace + uStep * vec2(1.0, -1.0)).rgb +
             texture(uPicture, vPlace + uStep * vec2(-1.0, 1.0)).rgb +
             texture(uPicture, vPlace + uStep * vec2(1.0, 1.0)).rgb;
    c *= 0.25;
    float peak = max(c.r, max(c.g, c.b));
    float low = min(c.r, min(c.g, c.b));
    // Very bright light glows, and so do strong pure colors such as the sword. A blue sky does not.
    float amount = smoothstep(0.86, 1.0, peak) * (0.04 + 0.90 * smoothstep(0.34, 0.80, peak - low));
    fragColor = vec4(c * amount, 1.0);
}
)";

constexpr char kBlurFragment[] = R"(#version 300 es
precision mediump float;
in vec2 vPlace;
uniform sampler2D uPicture;
uniform vec2 uStep;
out vec4 fragColor;
void main() {
    vec3 c = texture(uPicture, vPlace).rgb * 0.227;
    c += (texture(uPicture, vPlace + uStep * 1.385).rgb + texture(uPicture, vPlace - uStep * 1.385).rgb) * 0.316;
    c += (texture(uPicture, vPlace + uStep * 3.231).rgb + texture(uPicture, vPlace - uStep * 3.231).rgb) * 0.070;
    fragColor = vec4(c, 1.0);
}
)";

constexpr char kCopyFragment[] = R"(#version 300 es
precision mediump float;
in vec2 vPlace;
uniform sampler2D uPicture;
uniform sampler2D uGlowNear;
uniform sampler2D uGlowWide;
uniform float uGlow;
out vec4 fragColor;
void main() {
    vec3 c = texture(uPicture, vPlace).rgb;
    if (uGlow > 0.0) {
        c += (texture(uGlowNear, vPlace).rgb * 0.55 + texture(uGlowWide, vPlace).rgb * 0.75) * uGlow;
    }
    // A little more contrast and slightly warm lights, like a camera.
    c = clamp(c, 0.0, 1.0);
    c = mix(c, c * c * (3.0 - 2.0 * c), 0.20);
    c *= mix(vec3(0.985, 1.0, 1.02), vec3(1.015, 1.0, 0.975), dot(c, vec3(0.33)));
    vec2 q = vPlace - 0.5;
    c *= 1.0 - dot(q, q) * 0.26;
    fragColor = vec4(c, 1.0);
}
)";

}  // namespace

bool SceneTarget::create() {
    glGenVertexArrays(1, &emptyArray_);
    return copyProgram_.create(kFullVertex, kCopyFragment) &&
           brightProgram_.create(kFullVertex, kBrightFragment) &&
           blurProgram_.create(kFullVertex, kBlurFragment);
}

void SceneTarget::destroy() {
    freeBuffers();
    glDeleteVertexArrays(1, &emptyArray_);
    emptyArray_ = 0;
    copyProgram_.destroy();
    brightProgram_.destroy();
    blurProgram_.destroy();
}

void SceneTarget::freeBuffers() {
    glDeleteFramebuffers(1, &drawBuffer_);
    glDeleteRenderbuffers(1, &colorStore_);
    glDeleteRenderbuffers(1, &depthStore_);
    drawBuffer_ = colorStore_ = depthStore_ = 0;
    for (Layer* layer : {&full_, &kept_, &glow_[0], &glow_[1], &glow_[2], &glow_[3]}) {
        glDeleteFramebuffers(1, &layer->buffer);
        glDeleteTextures(1, &layer->picture);
        *layer = {};
    }
    samples_ = -1;
}

SceneTarget::Layer SceneTarget::makeLayer(int width, int height, bool* complete) {
    Layer layer;
    layer.width = std::max(1, width);
    layer.height = std::max(1, height);
    glGenTextures(1, &layer.picture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, layer.picture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, layer.width, layer.height);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &layer.buffer);
    glBindFramebuffer(GL_FRAMEBUFFER, layer.buffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, layer.picture, 0);
    *complete = *complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    return layer;
}

bool SceneTarget::resize(int width, int height, int samples) {
    GLint most = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &most);
    samples = std::min(samples, static_cast<int>(most));
    if (width == full_.width && height == full_.height && samples == samples_) {
        return true;
    }
    freeBuffers();
    bool complete = true;
    full_ = makeLayer(width, height, &complete);
    glow_[0] = makeLayer(width / 4, height / 4, &complete);
    glow_[1] = makeLayer(width / 4, height / 4, &complete);
    glow_[2] = makeLayer(width / 10, height / 10, &complete);
    glow_[3] = makeLayer(width / 10, height / 10, &complete);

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
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, full_.picture, 0);
    }
    complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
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
    glViewport(0, 0, full_.width, full_.height);
}

void SceneTarget::fill() const {
    glBindVertexArray(emptyArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void SceneTarget::drawGlow() {
    const auto into = [](const Layer& layer) {
        glBindFramebuffer(GL_FRAMEBUFFER, layer.buffer);
        glViewport(0, 0, layer.width, layer.height);
        const GLenum color = GL_COLOR_ATTACHMENT0;
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &color);
    };
    glActiveTexture(GL_TEXTURE0);
    brightProgram_.use();
    brightProgram_.set("uPicture", 0);
    brightProgram_.set("uStep", 1.0f / static_cast<float>(full_.width),
                       1.0f / static_cast<float>(full_.height));
    into(glow_[0]);
    glBindTexture(GL_TEXTURE_2D, full_.picture);
    fill();
    blurProgram_.use();
    blurProgram_.set("uPicture", 0);
    const auto blur = [&](const Layer& from, const Layer& to, float x, float y) {
        blurProgram_.set("uStep", x / static_cast<float>(from.width), y / static_cast<float>(from.height));
        into(to);
        glBindTexture(GL_TEXTURE_2D, from.picture);
        fill();
    };
    blur(glow_[0], glow_[1], 1.0f, 0.0f);
    blur(glow_[1], glow_[0], 0.0f, 1.0f);
    blur(glow_[0], glow_[2], 1.0f, 0.0f);
    blur(glow_[2], glow_[3], 1.0f, 0.0f);
    blur(glow_[3], glow_[2], 0.0f, 1.0f);
    blur(glow_[2], glow_[3], 1.6f, 0.0f);
    blur(glow_[3], glow_[2], 0.0f, 1.6f);
}

GLuint SceneTarget::endAsPicture() {
    if (kept_.picture == 0) {
        bool complete = true;
        kept_ = makeLayer(full_.width, full_.height, &complete);
    }
    end(kept_.buffer, false);
    return kept_.picture;
}

void SceneTarget::end(GLuint screen, bool glow, bool soft) {
    const GLenum depth = GL_DEPTH_ATTACHMENT;
    if (samples_ > 0) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, drawBuffer_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, full_.buffer);
        glBlitFramebuffer(0, 0, full_.width, full_.height, 0, 0, full_.width, full_.height,
                          GL_COLOR_BUFFER_BIT, GL_NEAREST);
        const GLenum done[] = {GL_COLOR_ATTACHMENT0, depth};
        glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, done);
    } else {
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    if (soft) {
        if (kept_.picture == 0) {
            bool complete = true;
            kept_ = makeLayer(full_.width, full_.height, &complete);
        }
        blurProgram_.use();
        blurProgram_.set("uPicture", 0);
        glActiveTexture(GL_TEXTURE0);
        const Layer* ways[] = {&full_, &kept_};
        for (int i = 0; i < 2; ++i) {
            glBindFramebuffer(GL_FRAMEBUFFER, ways[1 - i]->buffer);
            glViewport(0, 0, full_.width, full_.height);
            blurProgram_.set("uStep", i == 0 ? 0.9f / static_cast<float>(full_.width) : 0.0f, i == 1 ? 0.9f / static_cast<float>(full_.height) : 0.0f);
            glBindTexture(GL_TEXTURE_2D, ways[i]->picture);
            fill();
        }
    }
    if (glow) {
        drawGlow();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, screen);
    glViewport(0, 0, screenWidth_, screenHeight_);
    copyProgram_.use();
    copyProgram_.set("uPicture", 0);
    copyProgram_.set("uGlowNear", 1);
    copyProgram_.set("uGlowWide", 2);
    copyProgram_.set("uGlow", glow ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, glow_[2].picture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, glow_[0].picture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, full_.picture);
    fill();
}

}  // namespace totoyo
