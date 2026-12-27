#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef unsigned int GLenum, GLuint, GLbitfield;
typedef int GLint, GLsizei, GLsizeiptr;
typedef char GLchar;
typedef unsigned char GLubyte, GLboolean;
typedef float GLfloat;
typedef unsigned long long GLuint64;
typedef long long GLint64;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_EXTENSIONS 0x1F03
#define GL_NUM_EXTENSIONS 0x821D
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_SHORT 0x1403
#define GL_UNSIGNED_INT 0x1405
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_DEPTH_BUFFER_BIT 0x0100
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA8 0x8058
#define GL_RGB10_A2UI 0x906F
#define GL_RGBA 0x1908
#define GL_RGBA_INTEGER 0x8D99
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_RENDERBUFFER 0x8D41
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_NO_ERROR 0
#define GL_DEPTH_TEST 0x0B71
#define GL_LEQUAL 0x0203
#define GL_DEPTH_CLAMP 0x864F
#define GL_UNSIGNED_INT_2_10_10_10_REV 0x8368
#define GL_INT_2_10_10_10_REV 0x8D2F
#define GL_TIME_ELAPSED 0x88BF
#define GL_TIMESTAMP 0x8E28
#define GL_QUERY_RESULT 0x8866
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_COLOR_BUFFER_BIT_ 0x4000

static void *gp(const char *n) { void *f = (void *)eglGetProcAddress(n); if (!f) fprintf(stderr, "missing %s\n", n); return f; }
static int fails = 0;
static void res(const char *name, int ok) { printf("  %-42s %s\n", name, ok ? "PASS" : "FAIL"); if (!ok) fails++; }

typedef const GLubyte *(*PFN_GETSTR)(GLenum);
typedef void (*PFN_GETINT)(GLenum, GLint *);
typedef GLenum (*PFN_GETERR)(void);

static PFN_GETSTR glGetString;
static PFN_GETINT glGetIntegerv;
static PFN_GETERR glGetError;
static GLuint (*glCreateShader)(GLenum);
static void (*glShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
static void (*glCompileShader)(GLuint);
static void (*glGetShaderiv)(GLuint, GLenum, GLint *);
static void (*glGetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
static GLuint (*glCreateProgram)(void);
static void (*glAttachShader)(GLuint, GLuint);
static void (*glLinkProgram)(GLuint);
static void (*glGetProgramiv)(GLuint, GLenum, GLint *);
static void (*glGetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
static void (*glUseProgram)(GLuint);
static void (*glGenVertexArrays)(GLsizei, GLuint *);
static void (*glBindVertexArray)(GLuint);
static void (*glGenBuffers)(GLsizei, GLuint *);
static void (*glBindBuffer)(GLenum, GLuint);
static void (*glBufferData)(GLenum, GLsizeiptr, const void *, GLenum);
static void (*glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
static void (*glEnableVertexAttribArray)(GLuint);
static void (*glDrawArrays)(GLenum, GLint, GLsizei);
static void (*glDrawElementsBaseVertex)(GLenum, GLsizei, GLenum, const void *, GLint);
static void (*glGenFramebuffers)(GLsizei, GLuint *);
static void (*glBindFramebuffer)(GLenum, GLuint);
static void (*glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
static void (*glFramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
static void (*glGenRenderbuffers)(GLsizei, GLuint *);
static void (*glBindRenderbuffer)(GLenum, GLuint);
static void (*glRenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei);
static void (*glGenTextures)(GLsizei, GLuint *);
static void (*glBindTexture)(GLenum, GLuint);
static void (*glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
static void (*glReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
static void (*glViewport)(GLint, GLint, GLsizei, GLsizei);
static void (*glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (*glClearDepth)(double);
static void (*glClear)(GLbitfield);
static void (*glFinish)(void);
static void (*glEnable)(GLenum);
static void (*glDisable)(GLenum);
static void (*glDepthFunc)(GLenum);
static void (*glGenQueries)(GLsizei, GLuint *);
static void (*glBeginQuery)(GLenum, GLuint);
static void (*glEndQuery)(GLenum);
static void (*glGetQueryObjectiv)(GLuint, GLenum, GLint *);
static void (*glGetQueryObjectui64v)(GLuint, GLenum, GLuint64 *);
static void (*glQueryCounter)(GLuint, GLenum);

static int load_all(void) {
#define L(v, n) v = gp(n); if (!v) return 0;
    L(glGetString, "glGetString"); L(glGetIntegerv, "glGetIntegerv"); L(glGetError, "glGetError");
    L(glCreateShader, "glCreateShader"); L(glShaderSource, "glShaderSource"); L(glCompileShader, "glCompileShader");
    L(glGetShaderiv, "glGetShaderiv"); L(glGetShaderInfoLog, "glGetShaderInfoLog"); L(glCreateProgram, "glCreateProgram");
    L(glAttachShader, "glAttachShader"); L(glLinkProgram, "glLinkProgram"); L(glGetProgramiv, "glGetProgramiv");
    L(glGetProgramInfoLog, "glGetProgramInfoLog"); L(glUseProgram, "glUseProgram"); L(glGenVertexArrays, "glGenVertexArrays");
    L(glBindVertexArray, "glBindVertexArray"); L(glGenBuffers, "glGenBuffers"); L(glBindBuffer, "glBindBuffer");
    L(glBufferData, "glBufferData"); L(glVertexAttribPointer, "glVertexAttribPointer"); L(glEnableVertexAttribArray, "glEnableVertexAttribArray");
    L(glDrawArrays, "glDrawArrays"); L(glDrawElementsBaseVertex, "glDrawElementsBaseVertex");
    L(glGenFramebuffers, "glGenFramebuffers"); L(glBindFramebuffer, "glBindFramebuffer"); L(glFramebufferTexture2D, "glFramebufferTexture2D");
    L(glFramebufferRenderbuffer, "glFramebufferRenderbuffer"); L(glGenRenderbuffers, "glGenRenderbuffers"); L(glBindRenderbuffer, "glBindRenderbuffer");
    L(glRenderbufferStorage, "glRenderbufferStorage"); L(glGenTextures, "glGenTextures"); L(glBindTexture, "glBindTexture");
    L(glTexImage2D, "glTexImage2D"); L(glReadPixels, "glReadPixels"); L(glViewport, "glViewport"); L(glClearColor, "glClearColor");
    L(glClearDepth, "glClearDepth"); L(glClear, "glClear"); L(glFinish, "glFinish"); L(glEnable, "glEnable"); L(glDisable, "glDisable");
    L(glDepthFunc, "glDepthFunc"); L(glGenQueries, "glGenQueries"); L(glBeginQuery, "glBeginQuery"); L(glEndQuery, "glEndQuery");
    L(glGetQueryObjectiv, "glGetQueryObjectiv"); L(glGetQueryObjectui64v, "glGetQueryObjectui64v"); L(glQueryCounter, "glQueryCounter");
#undef L
    return 1;
}

static GLuint mkprog(const char *vs_src, const char *fs_src) {
    GLuint vs = glCreateShader(GL_VERTEX_SHADER); glShaderSource(vs, 1, &vs_src, NULL); glCompileShader(vs);
    GLint ok = 0; glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(vs, sizeof log, NULL, log); printf("VS FAIL: %s\n", log); return 0; }
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER); glShaderSource(fs, 1, &fs_src, NULL); glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(fs, sizeof log, NULL, log); printf("FS FAIL: %s\n", log); return 0; }
    GLuint p = glCreateProgram(); glAttachShader(p, vs); glAttachShader(p, fs); glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(p, sizeof log, NULL, log); printf("LINK FAIL: %s\n", log); return 0; }
    return p;
}

static void readpx(int x, int y, unsigned char *p) { glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p); }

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
    EGLint ctx_attribs[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attribs);
    if (ctx == EGL_NO_CONTEXT) { printf("ctx fail 0x%x\n", eglGetError()); return 2; }
    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) { printf("makecurrent fail 0x%x\n", eglGetError()); return 2; }
    if (!load_all()) return 2;
    printf("GL: %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    const int W = 64, H = 64;
    GLuint tex, fbo; glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    GLuint vao; glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    float tri[] = { -1,-1, 3,-1, -1,3 };
    GLuint vbo; glGenBuffers(1, &vbo); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, sizeof tri, tri, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0); glEnableVertexAttribArray(0);
    glViewport(0, 0, W, H);

    const char *vs_simple = "#version 330 core\nlayout(location=0) in vec2 a; void main(){gl_Position=vec4(a,0,1);}\n";
    unsigned char px[4];

    /* A: bit encoding */
    {
        const char *fs = "#version 330 core\nout vec4 o; void main(){ int i=floatBitsToInt(0.25f); float f=intBitsToFloat(i); o=vec4(f,0.5,0.75,1.0);}\n";
        GLuint p = mkprog(vs_simple, fs);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(p); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish();
        readpx(32, 32, px);
        res("ARB_shader_bit_encoding (floatBitsToInt)", p && abs(px[0]-64)<=2 && abs(px[1]-128)<=2 && abs(px[2]-191)<=2 && glGetError()==0);
    }
    /* B: 2_10_10_10 vertex attrib */
    {
        const char *vs = "#version 330 core\nlayout(location=0) in vec2 a; layout(location=1) in vec4 c; out vec4 v; void main(){gl_Position=vec4(a,0,1); v=c;}\n";
        const char *fs = "#version 330 core\nin vec4 v; out vec4 o; void main(){ o=v; }\n";
        GLuint p = mkprog(vs, fs);
        GLuint cbo; glGenBuffers(1, &cbo); glBindBuffer(GL_ARRAY_BUFFER, cbo);
        uint32_t packed = 0xE00003FFu; /* r=1023 g=0 b=512 a=3 */
        uint32_t packed3[3] = { packed, packed, packed };
        glBufferData(GL_ARRAY_BUFFER, sizeof packed3, packed3, GL_STATIC_DRAW);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_INT_2_10_10_10_REV, GL_TRUE, 4, (void*)0);
        glEnableVertexAttribArray(1);
        /* restore position attrib 0 from tri VBO */
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(p); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish();
        readpx(32, 32, px);
        res("ARB_vertex_type_2_10_10_10_rev", p && abs(px[0]-255)<=1 && px[1]==0 && abs(px[2]-128)<=2 && px[3]==255 && glGetError()==0);

    }
    /* C: draw_elements_base_vertex */
    {
        const char *fs = "#version 330 core\nout vec4 o; void main(){ o=vec4(1.0,0.0,0.0,1.0); }\n";
        GLuint p = mkprog(vs_simple, fs);
        float data[] = { 0,0, 0,0, 0,0, -1,-1, 3,-1, -1,3 };
        GLuint vb; glGenBuffers(1, &vb); glBindBuffer(GL_ARRAY_BUFFER, vb); glBufferData(GL_ARRAY_BUFFER, sizeof data, data, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        GLuint ib; glGenBuffers(1, &ib); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
        unsigned short idx[3] = { 0, 1, 2 }; glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof idx, idx, GL_STATIC_DRAW);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(p); glDrawElementsBaseVertex(GL_TRIANGLES, 3, GL_UNSIGNED_SHORT, (void*)0, 3); glFinish();
        readpx(32, 32, px);
        res("ARB_draw_elements_base_vertex", p && px[0]==255 && px[1]==0 && px[2]==0 && px[3]==255 && glGetError()==0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    /* D: gl_ClipDistance */
    {
        const char *vs = "#version 330 core\nlayout(location=0) in vec2 a; void main(){gl_Position=vec4(a,0,1); gl_ClipDistance[0]=a.x;}\n";
        const char *fs = "#version 330 core\nout vec4 o; void main(){ o=vec4(0.0,1.0,0.0,1.0); }\n";
        GLuint p = mkprog(vs, fs);
        glBindBuffer(GL_ARRAY_BUFFER, vbo); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glEnable(0x3000); /* GL_CLIP_DISTANCE0 */
        glUseProgram(p); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish();
        unsigned char l[4], r[4]; readpx(16, 32, l); readpx(48, 32, r);
        glDisable(0x3000);
        res("gl_ClipDistance (nir_lower_clip_fs)", p && l[0]==0 && l[1]==0 && r[1]==255 && glGetError()==0);
    }
    /* E: depth clamp */
    {
        const char *vs = "#version 330 core\nlayout(location=0) in vec2 a; void main(){gl_Position=vec4(a,2.0,1.0);}\n";
        const char *fs = "#version 330 core\nout vec4 o; void main(){ o=vec4(0.0,0.0,1.0,1.0); }\n";
        GLuint p = mkprog(vs, fs);
        GLuint rb; glGenRenderbuffers(1, &rb); glBindRenderbuffer(GL_RENDERBUFFER, rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
        glBindBuffer(GL_ARRAY_BUFFER, vbo); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glClearDepth(1.0);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glUseProgram(p); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish(); readpx(32,32,px);
        int sem_clamp_ok = (px[2]==0);
        glEnable(GL_DEPTH_CLAMP);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 3); glFinish(); readpx(32,32,px);
        int com_clamp_ok = (px[2]==255);
        glDisable(GL_DEPTH_CLAMP); glDisable(GL_DEPTH_TEST);
        res("ARB_depth_clamp (fora do far plane)", p && sem_clamp_ok && com_clamp_ok && glGetError()==0);
    }
    /* F: rgb10_a2ui integer RT */
    {
        const char *vs = "#version 330 core\nlayout(location=0) in vec2 a; void main(){gl_Position=vec4(a,0,1);}\n";
        const char *fs = "#version 330 core\nout uvec4 o; void main(){ o=uvec4(1u,1023u,512u,3u); }\n";
        GLuint p = mkprog(vs, fs);
        GLuint itex; glGenTextures(1, &itex); glBindTexture(GL_TEXTURE_2D, itex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB10_A2UI, W, H, 0, GL_RGBA_INTEGER, GL_UNSIGNED_INT, NULL);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, itex, 0);
        glBindBuffer(GL_ARRAY_BUFFER, vbo); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, (void*)0);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(p); glDrawArrays(GL_TRIANGLES, 0, 3); glFinish();
        GLuint ipx[4] = {0,0,0,0}; glReadPixels(32, 32, 1, 1, GL_RGBA_INTEGER, GL_UNSIGNED_INT, ipx);
        GLenum e = glGetError();
        res("ARB_texture_rgb10_a2ui (RT integer)", p && ipx[0]==1 && ipx[1]==1023 && ipx[2]==512 && ipx[3]==3 && e==0);
        printf("    readback: %u %u %u %u err=0x%x\n", ipx[0], ipx[1], ipx[2], ipx[3], e);
    }
    /* G: timer query */
    {
        GLuint qel = 0, qts = 0; glGenQueries(1, &qel); glGenQueries(1, &qts);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        glBeginQuery(GL_TIME_ELAPSED, qel);
        glClearColor(0.1f,0.2f,0.3f,1); glClear(GL_COLOR_BUFFER_BIT); glFinish();
        glEndQuery(GL_TIME_ELAPSED);
        GLint avail = 0; for (int i = 0; i < 100 && !avail; i++) glGetQueryObjectiv(qel, GL_QUERY_RESULT_AVAILABLE, &avail);
        GLuint64 ns = 0; glGetQueryObjectui64v(qel, GL_QUERY_RESULT, &ns);
        glQueryCounter(qts, GL_TIMESTAMP);
        GLuint64 ts = 0; glGetQueryObjectui64v(qts, GL_QUERY_RESULT, &ts);
        GLenum e = glGetError();
        printf("    TIME_ELAPSED=%llu ns GL_TIMESTAMP=%llu err=0x%x\n", (unsigned long long)ns, (unsigned long long)ts, e);
        res("ARB_timer_query (GL_TIME_ELAPSED/GL_TIMESTAMP)", e==0 && ts > 0);
    }

    printf("RESUMO: %d falhas\n", fails);
    return fails ? 1 : 0;
}
