#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <vector>

namespace totoyo {

// The painted pictures from assets/textures.bin, made by tools/build_textures.py.
class Textures {
public:
    // Texture places. The user interface uses 0 and 1, the scene renderer 2 to 6.
    static constexpr int kFace1Unit = 7;
    static constexpr int kFace2Unit = 8;
    static constexpr int kIrisUnit = 9;
    static constexpr int kHairUnit = 10;
    static constexpr int kClothUnit = 11;
    static constexpr int kGroundUnit = 12;

    // Without a usable file everything gets plain pictures, so the game still runs.
    // small leaves out the largest size of every picture, for phones with little memory.
    bool create(const std::vector<uint8_t>& file, bool small);
    void destroy();
    // Binds what characters need.
    void bindCharacters() const;
    void bindGround() const;
    GLuint leaves() const { return leaves_; }

private:
    GLuint face1_ = 0;
    GLuint face2_ = 0;
    GLuint iris_ = 0;
    GLuint hair_ = 0;
    GLuint cloth_ = 0;
    GLuint ground_ = 0;
    GLuint leaves_ = 0;
};

}  // namespace totoyo
