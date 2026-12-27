#pragma once

#include "render/shader_program.h"

namespace totoyo {

// Phase 1 scene: one slowly turning triangle. It glows while the screen is touched.
class TriangleRenderer {
public:
    bool create();
    void destroy();

    void update(float stepSeconds, bool touched);
    void draw(int widthPixels, int heightPixels) const;

private:
    ShaderProgram program_;
    GLuint vertexArray_ = 0;
    GLuint vertexBuffer_ = 0;
    GLint transformUniform_ = -1;
    GLint glowUniform_ = -1;
    float angleRadians_ = 0.0f;
    float glow_ = 0.0f;
};

}  // namespace totoyo
