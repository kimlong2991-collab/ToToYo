#pragma once

#include <GLES3/gl3.h>

#include "render/shader_program.h"

namespace totoyo {

// Off-screen picture for the 3D world. It can be smaller than the screen to save GPU time,
// while text and buttons are still drawn at full sharpness on top.
class SceneTarget {
public:
    bool create();
    void destroy();

    // Points drawing at the off-screen picture.
    void begin(int screenWidth, int screenHeight, float scale, int samples);
    // Copies the finished picture to the screen.
    void end(GLuint screen);

private:
    bool resize(int width, int height, int samples);
    void freeBuffers();

    ShaderProgram copyProgram_;
    GLuint emptyArray_ = 0;
    GLuint drawBuffer_ = 0;
    GLuint resolveBuffer_ = 0;
    GLuint colorStore_ = 0;
    GLuint depthStore_ = 0;
    GLuint picture_ = 0;
    int width_ = 0;
    int height_ = 0;
    int samples_ = -1;
    int screenWidth_ = 0;
    int screenHeight_ = 0;
};

}  // namespace totoyo
