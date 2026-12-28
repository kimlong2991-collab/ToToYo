#include "render/shader_program.h"

#include <cstring>

#include "core/log.h"

namespace totoyo {
namespace {

constexpr GLsizei kLogSize = 1024;

GLuint compile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        char message[kLogSize] = "";
        glGetShaderInfoLog(shader, kLogSize, nullptr, message);
        LOG_ERROR("Shader compile failed: %s", message);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

}  // namespace

bool ShaderProgram::create(const char* vertexSource, const char* fragmentSource) {
    destroy();

    // glDeleteShader and glDeleteProgram ignore 0, so failed parts need no special case.
    const GLuint vertex = compile(GL_VERTEX_SHADER, vertexSource);
    const GLuint fragment = compile(GL_FRAGMENT_SHADER, fragmentSource);
    if (vertex == 0 || fragment == 0) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return false;
    }

    id_ = glCreateProgram();
    glAttachShader(id_, vertex);
    glAttachShader(id_, fragment);
    glLinkProgram(id_);
    // The program keeps what it needs, so the separate shaders can go.
    glDetachShader(id_, vertex);
    glDetachShader(id_, fragment);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint ok = GL_FALSE;
    glGetProgramiv(id_, GL_LINK_STATUS, &ok);
    if (ok != GL_TRUE) {
        char message[kLogSize] = "";
        glGetProgramInfoLog(id_, kLogSize, nullptr, message);
        LOG_ERROR("Program link failed: %s", message);
        destroy();
        return false;
    }
    return true;
}

GLint ShaderProgram::uniform(const char* name) const {
    for (const auto& [known, place] : places_) {
        if (std::strcmp(known, name) == 0) {
            return place;
        }
    }
    const GLint place = glGetUniformLocation(id_, name);
    places_.emplace_back(name, place);  // names are always texts in the code, so they stay valid
    return place;
}

void ShaderProgram::destroy() {
    if (id_ != 0 && current_ == id_) {
        current_ = 0;
        glUseProgram(0);
    }
    glDeleteProgram(id_);
    id_ = 0;
    places_.clear();
}

}  // namespace totoyo
