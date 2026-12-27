#pragma once

#include <GLES3/gl3.h>

namespace totoyo {

// Owns one linked OpenGL program. create(), destroy() and use() need a current context.
class ShaderProgram {
public:
    // Returns false and logs the driver's message if compiling or linking fails.
    bool create(const char* vertexSource, const char* fragmentSource);
    void destroy();

    void use() const { glUseProgram(id_); }
    GLint uniform(const char* name) const { return glGetUniformLocation(id_, name); }

private:
    GLuint id_ = 0;
};

}  // namespace totoyo
