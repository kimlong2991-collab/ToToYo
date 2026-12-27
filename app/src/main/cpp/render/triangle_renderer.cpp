#include "render/triangle_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/mat4.h"

namespace totoyo {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kTurnRadiansPerSecond = 0.8f;
constexpr float kGlowPerSecond = 6.0f;

struct Vertex {
    float x, y;
    float r, g, b;
};

// Equilateral, centered on the origin, in ToToYo red, gold and sky blue.
constexpr Vertex kTriangle[] = {
    {0.0f, 0.70f, 0.95f, 0.13f, 0.17f},
    {-0.606f, -0.35f, 1.00f, 0.78f, 0.10f},
    {0.606f, -0.35f, 0.15f, 0.60f, 1.00f},
};

constexpr char kVertexShader[] = R"(#version 300 es
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec3 aColor;
uniform mat4 uTransform;
out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uTransform * vec4(aPosition, 0.0, 1.0);
}
)";

constexpr char kFragmentShader[] = R"(#version 300 es
precision mediump float;
in vec3 vColor;
uniform float uGlow;
out vec4 fragColor;
void main() {
    fragColor = vec4(mix(vColor, vec3(1.0), uGlow * 0.6), 1.0);
}
)";

}  // namespace

bool TriangleRenderer::create() {
    if (!program_.create(kVertexShader, kFragmentShader)) {
        return false;
    }
    transformUniform_ = program_.uniform("uTransform");
    glowUniform_ = program_.uniform("uGlow");

    glGenVertexArrays(1, &vertexArray_);
    glGenBuffers(1, &vertexBuffer_);
    glBindVertexArray(vertexArray_);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kTriangle), kTriangle, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, r)));
    glBindVertexArray(0);
    return true;
}

void TriangleRenderer::destroy() {
    glDeleteBuffers(1, &vertexBuffer_);
    glDeleteVertexArrays(1, &vertexArray_);
    vertexBuffer_ = 0;
    vertexArray_ = 0;
    program_.destroy();
}

void TriangleRenderer::update(float stepSeconds, bool touched) {
    angleRadians_ = std::fmod(angleRadians_ + kTurnRadiansPerSecond * stepSeconds, 2.0f * kPi);
    const float change = kGlowPerSecond * stepSeconds;
    glow_ = std::clamp(glow_ + (touched ? change : -change), 0.0f, 1.0f);
}

void TriangleRenderer::draw(int widthPixels, int heightPixels) const {
    if (widthPixels <= 0 || heightPixels <= 0) {
        return;
    }
    glViewport(0, 0, widthPixels, heightPixels);
    glClearColor(0.04f, 0.07f, 0.19f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Widen the view with the screen so the triangle is never stretched.
    const float aspect = static_cast<float>(widthPixels) / static_cast<float>(heightPixels);
    const Mat4 transform = Mat4::orthographic(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f) *
                           Mat4::rotationZ(angleRadians_);

    program_.use();
    glUniformMatrix4fv(transformUniform_, 1, GL_FALSE, transform.data());
    glUniform1f(glowUniform_, glow_);
    glBindVertexArray(vertexArray_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

}  // namespace totoyo
