#pragma once
// TERRA Engine - GLSL kompilyatsiya va GL yordamchilari
#include <GLES3/gl32.h>
#include <cstring>
#include "core/Logger.h"

namespace terra { namespace gl {
inline GLuint shader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOGE("Shader kompilyatsiya xatosi: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

inline GLuint program(const char* vsSrc, const char* fsSrc) {
    GLuint vs = shader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = shader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOGE("Program link xatosi: %s", log);
        glDeleteProgram(p);
        p = 0;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

inline bool fboComplete(const char* name) {
    GLenum s = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (s != GL_FRAMEBUFFER_COMPLETE) { LOGE("%s FBO to'liq emas: 0x%X", name, s); return false; }
    return true;
}

inline bool hasExtension(const char* name) {
    const char* ext = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    return ext && std::strstr(ext, name) != nullptr;
}

inline void check(const char* where) {
    GLenum e = glGetError();
    if (e != GL_NO_ERROR) LOGE("GL xato (%s): 0x%X", where, e);
}
} }
