#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei;
typedef char GLchar;
typedef unsigned char GLubyte, GLboolean;
typedef float GLfloat;
typedef long GLsizeiptr;

#define GL_VERSION 0x1F02
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_RENDERER 0x1F01
#define GL_VENDOR 0x1F00
#define GL_EXTENSIONS 0x1F03
#define GL_NUM_EXTENSIONS 0x821D
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TRIANGLES 0x0004
#define GL_FLOAT 0x1406
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_COLOR_BUFFER_BIT 0x0000
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA8 0x8058
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_NO_ERROR 0

static void *p(const char *n) { void *f = (void *)eglGetProcAddress(n); if (!f) fprintf(stderr, "missing %s\n", n); return f; }

int main(void) {
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint maj, min;
    if (!eglInitialize(dpy, &maj, &min)) { printf("eglInit fail\n"); return 2; }
    eglBindAPI(EGL_OPENGL_API);
    EGLint cfg_attribs[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                             EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
    EGLConfig cfg; EGLint ncfg = 0;
    if (!eglChooseConfig(dpy, cfg_attribs, &cfg, 1, &ncfg) || !ncfg) {
        EGLint attrs2[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE };
        if (!eglChooseConfig(dpy, attrs2, &cfg, 1, &ncfg) || !ncfg) { printf("no config\n"); return 2; }
    }
    EGLint ctx_attribs[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
                             EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attribs);
    if (ctx == EGL_NO_CONTEXT) { printf("ctx fail 0x%x\n", eglGetError()); return 2; }
    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) { printf("makecurrent fail 0x%x\n", eglGetError()); return 2; }

    const GLubyte *(*glGetString)(GLenum) = p("glGetString");
    const GLubyte *(*glGetStringi)(GLenum, GLuint) = p("glGetStringi");
    void (*glGetIntegerv)(GLenum, GLint *) = p("glGetIntegerv");
    GLenum (*glGetError)(void) = p("glGetError");
    GLuint (*glCreateShader)(GLenum) = p("glCreateShader");
    void (*glShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *) = p("glShaderSource");
    void (*glCompileShader)(GLuint) = p("glCompileShader");
    void (*glGetShaderiv)(GLuint, GLenum, GLint *) = p("glGetShaderiv");
    void (*glGetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *) = p("glGetShaderInfoLog");
    GLuint (*glCreateProgram)(void) = p("glCreateProgram");
    void (*glAttachShader)(GLuint, GLuint) = p("glAttachShader");
    void (*glLinkProgram)(GLuint) = p("glLinkProgram");
    void (*glGetProgramiv)(GLuint, GLenum, GLint *) = p("glGetProgramiv");
    void (*glGetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *) = p("glGetProgramInfoLog");
    void (*glUseProgram)(GLuint) = p("glUseProgram");
    void (*glGenVertexArrays)(GLsizei, GLuint *) = p("glGenVertexArrays");
    void (*glBindVertexArray)(GLuint) = p("glBindVertexArray");
    void (*glGenBuffers)(GLsizei, GLuint *) = p("glGenBuffers");
    void (*glBindBuffer)(GLenum, GLuint) = p("glBindBuffer");
    void (*glBufferData)(GLenum, GLsizeiptr, const void *, GLenum) = p("glBufferData");
    void (*glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *) = p("glVertexAttribPointer");
    void (*glEnableVertexAttribArray)(GLuint) = p("glEnableVertexAttribArray");
    void (*glDrawArrays)(GLenum, GLint, GLsizei) = p("glDrawArrays");
    void (*glGenFramebuffers)(GLsizei, GLuint *) = p("glGenFramebuffers");
    void (*glBindFramebuffer)(GLenum, GLuint) = p("glBindFramebuffer");
    void (*glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = p("glFramebufferTexture2D");
    void (*glGenTextures)(GLsizei, GLuint *) = p("glGenTextures");
    void (*glBindTexture)(GLenum, GLuint) = p("glBindTexture");
    void (*glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *) = p("glTexImage2D");
    void (*glReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *) = p("glReadPixels");
    void (*glViewport)(GLint, GLint, GLsizei, GLsizei) = p("glViewport");
    void (*glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = p("glClearColor");
    void (*glClear)(GLbitfield) = p("glClear");
    void (*glFinish)(void) = p("glFinish");
    if (!glGetStringi || !glCreateShader) return 2;

    printf("GL_VERSION  = %s\n", glGetString(GL_VERSION));
    printf("GLSL        = %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));
    printf("GL_RENDERER = %s\n", glGetString(GL_RENDERER));

    GLint next = 0; int have[16] = {0};
    const char *req[] = {
        "GL_ARB_depth_clamp", "GL_ARB_draw_elements_base_vertex", "GL_ARB_fragment_coord_conventions",
        "GL_EXT_provoking_vertex", "GL_ARB_seamless_cube_map", "GL_ARB_sync", "GL_ARB_texture_multisample",
        "GL_EXT_vertex_array_bgra", "GL_ARB_blend_func_extended", "GL_ARB_explicit_attrib_location",
        "GL_ARB_instanced_arrays", "GL_ARB_shader_bit_encoding", "GL_ARB_texture_rgb10_a2ui",
        "GL_ARB_timer_query", "GL_ARB_vertex_type_2_10_10_10_rev", "GL_EXT_texture_swizzle", NULL };
    glGetIntegerv(GL_NUM_EXTENSIONS, &next);
    for (int i = 0; i < next; i++) {
        const char *e = (const char *)glGetStringi(GL_EXTENSIONS, i);
        for (int j = 0; req[j]; j++) if (strcmp(e, req[j]) == 0) have[j] = 1;
    }
    printf("extensoes core: %d\n", next);
    for (int j = 0; req[j]; j++) printf("  %-42s %s\n", req[j], have[j] ? "SIM" : "NAO");

    const char *vs_src = "#version 330 core\nlayout(location=0) in vec2 a; out vec2 v; void main(){ v=a; gl_Position=vec4(a,0.0,1.0); }\n";
    const char *fs_src = "#version 330 core\nin vec2 v; out vec4 o; void main(){ o=vec4(0.25,0.5,0.75,1.0); }\n";
    GLuint vs = glCreateShader(GL_VERTEX_SHADER); glShaderSource(vs, 1, &vs_src, NULL); glCompileShader(vs);
    GLint ok = 0; glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(vs, sizeof log, NULL, log); printf("VS FAIL: %s\n", log); return 1; }
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER); glShaderSource(fs, 1, &fs_src, NULL); glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(fs, sizeof log, NULL, log); printf("FS FAIL: %s\n", log); return 1; }
    GLuint prog = glCreateProgram(); glAttachShader(prog, vs); glAttachShader(prog, fs); glLinkProgram(prog);
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(prog, sizeof log, NULL, log); printf("LINK FAIL: %s\n", log); return 1; }

    GLuint tex, fbo; glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    GLuint vao, vbo; glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    float verts[] = { -1,-1, 3,-1, -1,3 };
    glGenBuffers(1, &vbo); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 8, (void*)0); glEnableVertexAttribArray(0);
    glViewport(0, 0, 64, 64); glClearColor(0,0,0,1); glClear(0x00004000);
    glUseProgram(prog); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish();
    unsigned char pix[4] = {0};
    glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    GLenum err = glGetError();
    printf("pixel = %d,%d,%d,%d (esperado 64,128,191,255) glGetError=0x%x\n", pix[0], pix[1], pix[2], pix[3], err);
    int pass = (abs(pix[0]-64)<=2 && abs(pix[1]-128)<=2 && abs(pix[2]-191)<=2 && pix[3]==255 && err == 0);
    printf("RESULTADO GL 3.3 Core: %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
