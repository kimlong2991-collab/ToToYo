#pragma once

#include <GLES3/gl3.h>

#include <utility>
#include <vector>

#include "core/mat4.h"

namespace totoyo {

// Owns one linked OpenGL program. create(), destroy() and use() need a current context.
class ShaderProgram {
public:
    // Returns false and logs the driver's message if compiling or linking fails.
    bool create(const char* vertexSource, const char* fragmentSource);
    void destroy();

    void use() const {
        if (current_ != id_) {
            current_ = id_;
            glUseProgram(id_);
        }
    }
    // For a new context, where nothing is in use.
    static void forgetCurrent() { current_ = 0; }
    // The program must be in use.
    void set(const char* name, float value) const { glUniform1f(uniform(name), value); }
    void set(const char* name, int value) const { glUniform1i(uniform(name), value); }
    void set(const char* name, float x, float y) const { glUniform2f(uniform(name), x, y); }
    void set(const char* name, float x, float y, float z, float w) const {
        glUniform4f(uniform(name), x, y, z, w);
    }
    void set(const char* name, Vec3 value) const {
        glUniform3f(uniform(name), value.x, value.y, value.z);
    }
    // count times four numbers.
    void setVectors(const char* name, const float* values, int count) const {
        glUniform4fv(uniform(name), count, values);
    }
    void set(const char* name, const Mat4& value) const {
        glUniformMatrix4fv(uniform(name), 1, GL_FALSE, value.data());
    }

private:
    GLint uniform(const char* name) const;

    static inline GLuint current_ = 0;
    GLuint id_ = 0;
    // Asking the driver for a place is slow on some phones, so answers are kept.
    mutable std::vector<std::pair<const char*, GLint>> places_;
};

}  // namespace totoyo
