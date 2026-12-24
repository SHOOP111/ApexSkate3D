#pragma once

// Minimal, complete, cross-platform OpenGL 4.1 Core function loader
// Uses GLFW's glfwGetProcAddress so it requires no external code generator.

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif
#elif defined(__APPLE__)
#include <OpenGL/gl3.h>
#ifndef APIENTRY
#define APIENTRY
#endif
#else
#define GL_GLEXT_PROTOTYPES 0
#include <GL/gl.h>
#ifndef APIENTRY
#define APIENTRY
#endif
#endif

#include <cstddef>
#include <cstdint>

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

// Constants needed for OpenGL 3.3 / 4.1 Core PBR, HDR, Shadows, MRT, Instancing
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                   0x8892
#define GL_ELEMENT_ARRAY_BUFFER           0x8893
#define GL_STATIC_DRAW                    0x88E4
#define GL_DYNAMIC_DRAW                   0x88E8
#define GL_STREAM_DRAW                    0x88E0
#endif
#ifndef GL_VERTEX_SHADER
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_INFO_LOG_LENGTH                0x8B84
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0                       0x84C0
#define GL_TEXTURE1                       0x84C1
#define GL_TEXTURE2                       0x84C2
#define GL_TEXTURE3                       0x84C3
#define GL_TEXTURE4                       0x84C4
#define GL_TEXTURE5                       0x84C5
#define GL_TEXTURE6                       0x84C6
#define GL_TEXTURE7                       0x84C7
#define GL_TEXTURE8                       0x84C8
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE                  0x812F
#endif
#ifndef GL_CLAMP_TO_BORDER
#define GL_CLAMP_TO_BORDER                0x812D
#endif
#ifndef GL_TEXTURE_BORDER_COLOR
#define GL_TEXTURE_BORDER_COLOR           0x1004
#endif
#ifndef GL_RGBA16F
#define GL_RGBA16F                        0x881A
#define GL_RGB16F                         0x881B
#define GL_RGBA32F                        0x8814
#define GL_RG16F                          0x822F
#define GL_R16F                           0x822D
#define GL_R8                             0x8229
#define GL_RED                            0x1903
#define GL_RG                             0x8227
#define GL_SRGB8_ALPHA8                   0x8C43
#define GL_SRGB8                          0x8C41
#endif
#ifndef GL_DEPTH_COMPONENT24
#define GL_DEPTH_COMPONENT24              0x81A6
#define GL_DEPTH_COMPONENT32F             0x8CAC
#define GL_DEPTH_ATTACHMENT               0x8D00
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER                    0x8D40
#define GL_READ_FRAMEBUFFER               0x8CA8
#define GL_DRAW_FRAMEBUFFER               0x8CA9
#define GL_RENDERBUFFER                   0x8D41
#define GL_COLOR_ATTACHMENT0              0x8CE0
#define GL_COLOR_ATTACHMENT1              0x8CE1
#define GL_COLOR_ATTACHMENT2              0x8CE2
#define GL_FRAMEBUFFER_COMPLETE           0x8CD5
#define GL_FRAMEBUFFER_SRGB               0x8DB9
#endif
#ifndef GL_TEXTURE_2D_ARRAY
#define GL_TEXTURE_2D_ARRAY               0x8C1A
#endif
#ifndef GL_TEXTURE_COMPARE_MODE
#define GL_TEXTURE_COMPARE_MODE           0x884C
#define GL_COMPARE_REF_TO_TEXTURE         0x884E
#define GL_TEXTURE_COMPARE_FUNC           0x884D
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT     0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE                    0x809D
#endif
#ifndef GL_TEXTURE_CUBE_MAP_SEAMLESS
#define GL_TEXTURE_CUBE_MAP_SEAMLESS      0x884F
#endif
#ifndef GL_PROGRAM_POINT_SIZE
#define GL_PROGRAM_POINT_SIZE             0x8642
#endif

// Function pointer typedefs
typedef void (APIENTRY *PFN_glGenVertexArrays)(GLsizei, GLuint*);
typedef void (APIENTRY *PFN_glDeleteVertexArrays)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFN_glBindVertexArray)(GLuint);
typedef void (APIENTRY *PFN_glGenBuffers)(GLsizei, GLuint*);
typedef void (APIENTRY *PFN_glDeleteBuffers)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFN_glBindBuffer)(GLenum, GLuint);
typedef void (APIENTRY *PFN_glBufferData)(GLenum, GLsizeiptr, const void*, GLenum);
typedef void (APIENTRY *PFN_glBufferSubData)(GLenum, GLintptr, GLsizeiptr, const void*);
typedef void (APIENTRY *PFN_glEnableVertexAttribArray)(GLuint);
typedef void (APIENTRY *PFN_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
typedef void (APIENTRY *PFN_glVertexAttribDivisor)(GLuint, GLuint);
typedef void (APIENTRY *PFN_glDrawElementsInstanced)(GLenum, GLsizei, GLenum, const void*, GLsizei);
typedef void (APIENTRY *PFN_glDrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei);

typedef GLuint (APIENTRY *PFN_glCreateShader)(GLenum);
typedef void (APIENTRY *PFN_glDeleteShader)(GLuint);
typedef void (APIENTRY *PFN_glShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
typedef void (APIENTRY *PFN_glCompileShader)(GLuint);
typedef void (APIENTRY *PFN_glGetShaderiv)(GLuint, GLenum, GLint*);
typedef void (APIENTRY *PFN_glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
typedef GLuint (APIENTRY *PFN_glCreateProgram)(void);
typedef void (APIENTRY *PFN_glDeleteProgram)(GLuint);
typedef void (APIENTRY *PFN_glAttachShader)(GLuint, GLuint);
typedef void (APIENTRY *PFN_glLinkProgram)(GLuint);
typedef void (APIENTRY *PFN_glGetProgramiv)(GLuint, GLenum, GLint*);
typedef void (APIENTRY *PFN_glGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
typedef void (APIENTRY *PFN_glUseProgram)(GLuint);
typedef GLint (APIENTRY *PFN_glGetUniformLocation)(GLuint, const GLchar*);
typedef void (APIENTRY *PFN_glUniform1i)(GLint, GLint);
typedef void (APIENTRY *PFN_glUniform1f)(GLint, GLfloat);
typedef void (APIENTRY *PFN_glUniform2f)(GLint, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_glUniform3f)(GLint, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_glUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void (APIENTRY *PFN_glUniform3fv)(GLint, GLsizei, const GLfloat*);
typedef void (APIENTRY *PFN_glUniform4fv)(GLint, GLsizei, const GLfloat*);
typedef void (APIENTRY *PFN_glUniformMatrix3fv)(GLint, GLsizei, GLboolean, const GLfloat*);
typedef void (APIENTRY *PFN_glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const GLfloat*);

typedef void (APIENTRY *PFN_glActiveTexture)(GLenum);
typedef void (APIENTRY *PFN_glGenerateMipmap)(GLenum);
typedef void (APIENTRY *PFN_glTexImage3D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);

typedef void (APIENTRY *PFN_glGenFramebuffers)(GLsizei, GLuint*);
typedef void (APIENTRY *PFN_glDeleteFramebuffers)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFN_glBindFramebuffer)(GLenum, GLuint);
typedef void (APIENTRY *PFN_glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef void (APIENTRY *PFN_glFramebufferTextureLayer)(GLenum, GLenum, GLuint, GLint, GLint);
typedef GLenum (APIENTRY *PFN_glCheckFramebufferStatus)(GLenum);
typedef void (APIENTRY *PFN_glDrawBuffers)(GLsizei, const GLenum*);
typedef void (APIENTRY *PFN_glGenRenderbuffers)(GLsizei, GLuint*);
typedef void (APIENTRY *PFN_glDeleteRenderbuffers)(GLsizei, const GLuint*);
typedef void (APIENTRY *PFN_glBindRenderbuffer)(GLenum, GLuint);
typedef void (APIENTRY *PFN_glRenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei);
typedef void (APIENTRY *PFN_glFramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
typedef void (APIENTRY *PFN_glBlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);

namespace apex::gl {

extern PFN_glGenVertexArrays GenVertexArrays;
extern PFN_glDeleteVertexArrays DeleteVertexArrays;
extern PFN_glBindVertexArray BindVertexArray;
extern PFN_glGenBuffers GenBuffers;
extern PFN_glDeleteBuffers DeleteBuffers;
extern PFN_glBindBuffer BindBuffer;
extern PFN_glBufferData BufferData;
extern PFN_glBufferSubData BufferSubData;
extern PFN_glEnableVertexAttribArray EnableVertexAttribArray;
extern PFN_glVertexAttribPointer VertexAttribPointer;
extern PFN_glVertexAttribDivisor VertexAttribDivisor;
extern PFN_glDrawElementsInstanced DrawElementsInstanced;
extern PFN_glDrawArraysInstanced DrawArraysInstanced;

extern PFN_glCreateShader CreateShader;
extern PFN_glDeleteShader DeleteShader;
extern PFN_glShaderSource ShaderSource;
extern PFN_glCompileShader CompileShader;
extern PFN_glGetShaderiv GetShaderiv;
extern PFN_glGetShaderInfoLog GetShaderInfoLog;
extern PFN_glCreateProgram CreateProgram;
extern PFN_glDeleteProgram DeleteProgram;
extern PFN_glAttachShader AttachShader;
extern PFN_glLinkProgram LinkProgram;
extern PFN_glGetProgramiv GetProgramiv;
extern PFN_glGetProgramInfoLog GetProgramInfoLog;
extern PFN_glUseProgram UseProgram;
extern PFN_glGetUniformLocation GetUniformLocation;
extern PFN_glUniform1i Uniform1i;
extern PFN_glUniform1f Uniform1f;
extern PFN_glUniform2f Uniform2f;
extern PFN_glUniform3f Uniform3f;
extern PFN_glUniform4f Uniform4f;
extern PFN_glUniform3fv Uniform3fv;
extern PFN_glUniform4fv Uniform4fv;
extern PFN_glUniformMatrix3fv UniformMatrix3fv;
extern PFN_glUniformMatrix4fv UniformMatrix4fv;

extern PFN_glActiveTexture ActiveTexture;
extern PFN_glGenerateMipmap GenerateMipmap;
extern PFN_glTexImage3D TexImage3D;

extern PFN_glGenFramebuffers GenFramebuffers;
extern PFN_glDeleteFramebuffers DeleteFramebuffers;
extern PFN_glBindFramebuffer BindFramebuffer;
extern PFN_glFramebufferTexture2D FramebufferTexture2D;
extern PFN_glFramebufferTextureLayer FramebufferTextureLayer;
extern PFN_glCheckFramebufferStatus CheckFramebufferStatus;
extern PFN_glDrawBuffers DrawBuffers;
extern PFN_glGenRenderbuffers GenRenderbuffers;
extern PFN_glDeleteRenderbuffers DeleteRenderbuffers;
extern PFN_glBindRenderbuffer BindRenderbuffer;
extern PFN_glRenderbufferStorage RenderbufferStorage;
extern PFN_glFramebufferRenderbuffer FramebufferRenderbuffer;
extern PFN_glBlitFramebuffer BlitFramebuffer;

// Load all OpenGL functions via GLFW. Returns true if all required pointers loaded.
bool loadFunctions();

} // namespace apex::gl
