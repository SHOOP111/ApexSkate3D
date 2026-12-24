#include "render/GLApi.hpp"
#include <GLFW/glfw3.h>
#include <iostream>

namespace apex::gl {

PFN_glGenVertexArrays GenVertexArrays = nullptr;
PFN_glDeleteVertexArrays DeleteVertexArrays = nullptr;
PFN_glBindVertexArray BindVertexArray = nullptr;
PFN_glGenBuffers GenBuffers = nullptr;
PFN_glDeleteBuffers DeleteBuffers = nullptr;
PFN_glBindBuffer BindBuffer = nullptr;
PFN_glBufferData BufferData = nullptr;
PFN_glBufferSubData BufferSubData = nullptr;
PFN_glEnableVertexAttribArray EnableVertexAttribArray = nullptr;
PFN_glVertexAttribPointer VertexAttribPointer = nullptr;
PFN_glVertexAttribDivisor VertexAttribDivisor = nullptr;
PFN_glDrawElementsInstanced DrawElementsInstanced = nullptr;
PFN_glDrawArraysInstanced DrawArraysInstanced = nullptr;

PFN_glCreateShader CreateShader = nullptr;
PFN_glDeleteShader DeleteShader = nullptr;
PFN_glShaderSource ShaderSource = nullptr;
PFN_glCompileShader CompileShader = nullptr;
PFN_glGetShaderiv GetShaderiv = nullptr;
PFN_glGetShaderInfoLog GetShaderInfoLog = nullptr;
PFN_glCreateProgram CreateProgram = nullptr;
PFN_glDeleteProgram DeleteProgram = nullptr;
PFN_glAttachShader AttachShader = nullptr;
PFN_glLinkProgram LinkProgram = nullptr;
PFN_glGetProgramiv GetProgramiv = nullptr;
PFN_glGetProgramInfoLog GetProgramInfoLog = nullptr;
PFN_glUseProgram UseProgram = nullptr;
PFN_glGetUniformLocation GetUniformLocation = nullptr;
PFN_glUniform1i Uniform1i = nullptr;
PFN_glUniform1f Uniform1f = nullptr;
PFN_glUniform2f Uniform2f = nullptr;
PFN_glUniform3f Uniform3f = nullptr;
PFN_glUniform4f Uniform4f = nullptr;
PFN_glUniform3fv Uniform3fv = nullptr;
PFN_glUniform4fv Uniform4fv = nullptr;
PFN_glUniformMatrix3fv UniformMatrix3fv = nullptr;
PFN_glUniformMatrix4fv UniformMatrix4fv = nullptr;

PFN_glActiveTexture ActiveTexture = nullptr;
PFN_glGenerateMipmap GenerateMipmap = nullptr;
PFN_glTexImage3D TexImage3D = nullptr;

PFN_glGenFramebuffers GenFramebuffers = nullptr;
PFN_glDeleteFramebuffers DeleteFramebuffers = nullptr;
PFN_glBindFramebuffer BindFramebuffer = nullptr;
PFN_glFramebufferTexture2D FramebufferTexture2D = nullptr;
PFN_glFramebufferTextureLayer FramebufferTextureLayer = nullptr;
PFN_glCheckFramebufferStatus CheckFramebufferStatus = nullptr;
PFN_glDrawBuffers DrawBuffers = nullptr;
PFN_glGenRenderbuffers GenRenderbuffers = nullptr;
PFN_glDeleteRenderbuffers DeleteRenderbuffers = nullptr;
PFN_glBindRenderbuffer BindRenderbuffer = nullptr;
PFN_glRenderbufferStorage RenderbufferStorage = nullptr;
PFN_glFramebufferRenderbuffer FramebufferRenderbuffer = nullptr;
PFN_glBlitFramebuffer BlitFramebuffer = nullptr;

template <typename T>
static bool loadProc(T& fn, const char* name) {
    fn = reinterpret_cast<T>(glfwGetProcAddress(name));
    if (!fn) {
        std::cerr << "[GLApi] Failed to load OpenGL function: " << name << "\n";
        return false;
    }
    return true;
}

bool loadFunctions() {
    bool ok = true;
    ok &= loadProc(GenVertexArrays, "glGenVertexArrays");
    ok &= loadProc(DeleteVertexArrays, "glDeleteVertexArrays");
    ok &= loadProc(BindVertexArray, "glBindVertexArray");
    ok &= loadProc(GenBuffers, "glGenBuffers");
    ok &= loadProc(DeleteBuffers, "glDeleteBuffers");
    ok &= loadProc(BindBuffer, "glBindBuffer");
    ok &= loadProc(BufferData, "glBufferData");
    ok &= loadProc(BufferSubData, "glBufferSubData");
    ok &= loadProc(EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= loadProc(VertexAttribPointer, "glVertexAttribPointer");
    ok &= loadProc(VertexAttribDivisor, "glVertexAttribDivisor");
    ok &= loadProc(DrawElementsInstanced, "glDrawElementsInstanced");
    ok &= loadProc(DrawArraysInstanced, "glDrawArraysInstanced");

    ok &= loadProc(CreateShader, "glCreateShader");
    ok &= loadProc(DeleteShader, "glDeleteShader");
    ok &= loadProc(ShaderSource, "glShaderSource");
    ok &= loadProc(CompileShader, "glCompileShader");
    ok &= loadProc(GetShaderiv, "glGetShaderiv");
    ok &= loadProc(GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= loadProc(CreateProgram, "glCreateProgram");
    ok &= loadProc(DeleteProgram, "glDeleteProgram");
    ok &= loadProc(AttachShader, "glAttachShader");
    ok &= loadProc(LinkProgram, "glLinkProgram");
    ok &= loadProc(GetProgramiv, "glGetProgramiv");
    ok &= loadProc(GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= loadProc(UseProgram, "glUseProgram");
    ok &= loadProc(GetUniformLocation, "glGetUniformLocation");
    ok &= loadProc(Uniform1i, "glUniform1i");
    ok &= loadProc(Uniform1f, "glUniform1f");
    ok &= loadProc(Uniform2f, "glUniform2f");
    ok &= loadProc(Uniform3f, "glUniform3f");
    ok &= loadProc(Uniform4f, "glUniform4f");
    ok &= loadProc(Uniform3fv, "glUniform3fv");
    ok &= loadProc(Uniform4fv, "glUniform4fv");
    ok &= loadProc(UniformMatrix3fv, "glUniformMatrix3fv");
    ok &= loadProc(UniformMatrix4fv, "glUniformMatrix4fv");

    ok &= loadProc(ActiveTexture, "glActiveTexture");
    ok &= loadProc(GenerateMipmap, "glGenerateMipmap");
    ok &= loadProc(TexImage3D, "glTexImage3D");

    ok &= loadProc(GenFramebuffers, "glGenFramebuffers");
    ok &= loadProc(DeleteFramebuffers, "glDeleteFramebuffers");
    ok &= loadProc(BindFramebuffer, "glBindFramebuffer");
    ok &= loadProc(FramebufferTexture2D, "glFramebufferTexture2D");
    ok &= loadProc(FramebufferTextureLayer, "glFramebufferTextureLayer");
    ok &= loadProc(CheckFramebufferStatus, "glCheckFramebufferStatus");
    ok &= loadProc(DrawBuffers, "glDrawBuffers");
    ok &= loadProc(GenRenderbuffers, "glGenRenderbuffers");
    ok &= loadProc(DeleteRenderbuffers, "glDeleteRenderbuffers");
    ok &= loadProc(BindRenderbuffer, "glBindRenderbuffer");
    ok &= loadProc(RenderbufferStorage, "glRenderbufferStorage");
    ok &= loadProc(FramebufferRenderbuffer, "glFramebufferRenderbuffer");
    ok &= loadProc(BlitFramebuffer, "glBlitFramebuffer");
    return ok;
}

} // namespace apex::gl
