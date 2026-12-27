#include <stdlib.h>
#include <EGL/egl.h>
#include <stdio.h>
#include <string.h>
typedef unsigned int GLenum, GLuint; typedef int GLint; typedef char GLchar;
typedef const unsigned char GLubyte;
#define GL_VERSION 0x1F02
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_EXTENSIONS 0x1F03
#define GL_NUM_EXTENSIONS 0x821D
int main(int argc, char **argv) {
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY); EGLint mj, mn; eglInitialize(dpy,&mj,&mn);
    eglBindAPI(EGL_OPENGL_API);
    EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE };
    EGLConfig cfg; EGLint n=0;
    if (!eglChooseConfig(dpy, ca, &cfg, 1, &n) || !n) { EGLint ca2[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE }; eglChooseConfig(dpy, ca2, &cfg, 1, &n); }
    int maj = argc > 1 ? atoi(argv[1]) : 3, min = argc > 2 ? atoi(argv[2]) : 2;
    EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, maj, EGL_CONTEXT_MINOR_VERSION, min, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, xa);
    if (ctx == EGL_NO_CONTEXT) { printf("ctx %d.%d fail 0x%x\n", maj, min, eglGetError()); return 2; }
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx);
    const char *(*gs)(GLenum) = (void*)eglGetProcAddress("glGetString");
    const char *(*gsi)(GLenum, GLuint) = (void*)eglGetProcAddress("glGetStringi");
    void (*gi)(GLenum, GLint*) = (void*)eglGetProcAddress("glGetIntegerv");
    printf("GL_VERSION = %s\nGLSL = %s\n", gs(GL_VERSION), gs(GL_SHADING_LANGUAGE_VERSION));
    GLint ne = 0; gi(GL_NUM_EXTENSIONS, &ne);
    const char *req[] = { "GL_ARB_depth_clamp","GL_ARB_draw_elements_base_vertex","GL_ARB_fragment_coord_conventions","GL_EXT_provoking_vertex","GL_ARB_seamless_cube_map","GL_ARB_sync","GL_ARB_texture_multisample","GL_EXT_vertex_array_bgra","GL_ARB_blend_func_extended","GL_ARB_explicit_attrib_location","GL_ARB_instanced_arrays","GL_ARB_shader_bit_encoding","GL_ARB_texture_rgb10_a2ui","GL_ARB_timer_query","GL_ARB_vertex_type_2_10_10_10_rev","GL_EXT_texture_swizzle", NULL };
    int have[16] = {0};
    for (int i = 0; i < ne; i++) { const char *e = gsi(GL_EXTENSIONS, i); for (int j=0; req[j]; j++) if (!strcmp(e, req[j])) have[j]=1; }
    printf("extensoes=%d\n", ne);
    for (int j=0; req[j]; j++) if (!have[j]) printf("  FALTA %s\n", req[j]);
    return 0;
}
