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
    // Adds glow around bright things, finishes the colors and copies the picture to the screen.
    // soft: a blurred picture, like everything that is near the eye but not in a scope.
    void end(GLuint screen, bool glow, bool soft = false);
    // The same, but the result stays here as a picture. No glow.
    GLuint endAsPicture();

private:
    struct Layer {
        GLuint buffer = 0;
        GLuint picture = 0;
        int width = 0;
        int height = 0;
    };

    bool resize(int width, int height, int samples);
    void freeBuffers();
    static Layer makeLayer(int width, int height, bool* complete);
    void drawGlow();
    void fill() const;

    ShaderProgram copyProgram_;
    ShaderProgram brightProgram_;
    ShaderProgram blurProgram_;
    GLuint emptyArray_ = 0;
    GLuint drawBuffer_ = 0;
    GLuint colorStore_ = 0;
    GLuint depthStore_ = 0;
    Layer full_;
    Layer kept_;
    Layer glow_[4];  // quarter size twice, then an eighth twice
    int samples_ = -1;
    int screenWidth_ = 0;
    int screenHeight_ = 0;
};

}  // namespace totoyo
