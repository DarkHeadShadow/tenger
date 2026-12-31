/* Tenger képernyőkímélő – közös OpenGL renderelő (Windows + Linux) – (c) 2026 DarkHeadShadow */
#ifndef OCEAN_COMMON_H
#define OCEAN_COMMON_H

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "ocean_shader.h"

#ifndef APIENTRY
#define APIENTRY
#endif
#ifndef APIENTRYP
#define APIENTRYP APIENTRY *
#endif

typedef char GLcharX;
typedef unsigned int (APIENTRYP PFN_CreateShader)(unsigned int);
typedef void (APIENTRYP PFN_ShaderSource)(unsigned int, int, const GLcharX *const *, const int *);
typedef void (APIENTRYP PFN_CompileShader)(unsigned int);
typedef void (APIENTRYP PFN_GetShaderiv)(unsigned int, unsigned int, int *);
typedef void (APIENTRYP PFN_GetShaderInfoLog)(unsigned int, int, int *, GLcharX *);
typedef unsigned int (APIENTRYP PFN_CreateProgram)(void);
typedef void (APIENTRYP PFN_AttachShader)(unsigned int, unsigned int);
typedef void (APIENTRYP PFN_LinkProgram)(unsigned int);
typedef void (APIENTRYP PFN_GetProgramiv)(unsigned int, unsigned int, int *);
typedef void (APIENTRYP PFN_GetProgramInfoLog)(unsigned int, int, int *, GLcharX *);
typedef void (APIENTRYP PFN_UseProgram)(unsigned int);
typedef int  (APIENTRYP PFN_GetUniformLocation)(unsigned int, const GLcharX *);
typedef void (APIENTRYP PFN_Uniform1f)(int, float);
typedef void (APIENTRYP PFN_Uniform2f)(int, float, float);
typedef void (APIENTRYP PFN_Uniformfv)(int, int, const float *);

static PFN_CreateShader       oCreateShader;
static PFN_ShaderSource       oShaderSource;
static PFN_CompileShader      oCompileShader;
static PFN_GetShaderiv        oGetShaderiv;
static PFN_GetShaderInfoLog   oGetShaderInfoLog;
static PFN_CreateProgram      oCreateProgram;
static PFN_AttachShader       oAttachShader;
static PFN_LinkProgram        oLinkProgram;
static PFN_GetProgramiv       oGetProgramiv;
static PFN_GetProgramInfoLog  oGetProgramInfoLog;
static PFN_UseProgram         oUseProgram;
static PFN_GetUniformLocation oGetUniformLocation;
static PFN_Uniform1f          oUniform1f;
static PFN_Uniform2f          oUniform2f;
static PFN_Uniformfv          oUniform1fv, oUniform2fv, oUniform4fv;

#define O_VERTEX_SHADER   0x8B31
#define O_FRAGMENT_SHADER 0x8B30
#define O_COMPILE_STATUS  0x8B81
#define O_LINK_STATUS     0x8B82

/* Megjelenés; az alapérték mindenhol 1. */
typedef struct {
    float height, glow, foam, bright;
    float view;     /* 0 = ferde, 1 = felülnézet */
    int maxw;       /* belső felbontás felső határa; 0 = teljes felbontás */
} ocean_params;
static const ocean_params OCEAN_DEFAULT = { 1.f, 1.f, 1.f, 1.f, 0.f, 1920 };

typedef void *(*ocean_getproc)(const char *);

static unsigned int o_prog, o_tex;
static int o_uR, o_uV, o_uW, o_uS, o_uF, o_uN, o_uZ, o_uP, o_texW, o_texH;
static char o_err[2048];

static int ocean_load(ocean_getproc gp) {
#define L(name, var, type) var = (type)gp("gl" name); if (!var) { snprintf(o_err, sizeof o_err, "Hiányzó OpenGL függvény: gl%s", name); return 0; }
    L("CreateShader", oCreateShader, PFN_CreateShader)
    L("ShaderSource", oShaderSource, PFN_ShaderSource)
    L("CompileShader", oCompileShader, PFN_CompileShader)
    L("GetShaderiv", oGetShaderiv, PFN_GetShaderiv)
    L("GetShaderInfoLog", oGetShaderInfoLog, PFN_GetShaderInfoLog)
    L("CreateProgram", oCreateProgram, PFN_CreateProgram)
    L("AttachShader", oAttachShader, PFN_AttachShader)
    L("LinkProgram", oLinkProgram, PFN_LinkProgram)
    L("GetProgramiv", oGetProgramiv, PFN_GetProgramiv)
    L("GetProgramInfoLog", oGetProgramInfoLog, PFN_GetProgramInfoLog)
    L("UseProgram", oUseProgram, PFN_UseProgram)
    L("GetUniformLocation", oGetUniformLocation, PFN_GetUniformLocation)
    L("Uniform1f", oUniform1f, PFN_Uniform1f)
    L("Uniform2f", oUniform2f, PFN_Uniform2f)
    L("Uniform1fv", oUniform1fv, PFN_Uniformfv)
    L("Uniform2fv", oUniform2fv, PFN_Uniformfv)
    L("Uniform4fv", oUniform4fv, PFN_Uniformfv)
#undef L
    return 1;
}

static unsigned int ocean_compile(unsigned int type, const char *src) {
    unsigned int s = oCreateShader(type);
    int ok = 0;
    oShaderSource(s, 1, &src, NULL);
    oCompileShader(s);
    oGetShaderiv(s, O_COMPILE_STATUS, &ok);
    if (!ok) { oGetShaderInfoLog(s, sizeof o_err, NULL, o_err); return 0; }
    return s;
}

static const char *OCEAN_VS =
    "#version 120\n"
    "void main(){ gl_Position = gl_Vertex; }\n";

/* 0 = hiba (o_err tartalmazza az okát) */
static int ocean_init(ocean_getproc gp) {
    unsigned int vs, fs;
    int ok = 0;
    if (!ocean_load(gp)) return 0;
    vs = ocean_compile(O_VERTEX_SHADER, OCEAN_VS);
    if (!vs) return 0;
    fs = ocean_compile(O_FRAGMENT_SHADER, OCEAN_FS);
    if (!fs) return 0;
    o_prog = oCreateProgram();
    oAttachShader(o_prog, vs);
    oAttachShader(o_prog, fs);
    oLinkProgram(o_prog);
    oGetProgramiv(o_prog, O_LINK_STATUS, &ok);
    if (!ok) { oGetProgramInfoLog(o_prog, sizeof o_err, NULL, o_err); return 0; }
    o_uR = oGetUniformLocation(o_prog, "R");
    o_uW = oGetUniformLocation(o_prog, "W");
    o_uS = oGetUniformLocation(o_prog, "S");
    o_uF = oGetUniformLocation(o_prog, "F");
    o_uN = oGetUniformLocation(o_prog, "N");
    o_uZ = oGetUniformLocation(o_prog, "Z");
    o_uP = oGetUniformLocation(o_prog, "P");
    o_uV = oGetUniformLocation(o_prog, "V");
    glGenTextures(1, &o_tex);
    return 1;
}

/* Egy periódusra vágott fázis. A t dupla pontosságú, ezért hosszú futás után sem
   fogynak el a tizedesjegyek (egyszeres pontossággal egy óra után már rácsos lett a víz). */
static float o_wrap(double x, double period) {
    x = fmod(x, period);
    return (float)(x < 0 ? x + period : x);
}

static void ocean_phases(double t) {
    const double TAU_D = 6.283185307179586;
    float W[9], S[2], F[4], N[10];
    double freq = 0.26, k = 1.0, ft = t * 0.35 + 17.0;
    int i;
    for (i = 0; i < 9; i++) { W[i] = o_wrap(t * sqrt(9.8 * freq) * 1.25 + i * 1.7, TAU_D); freq *= 1.68; }
    S[0] = o_wrap(t * 0.8, TAU_D); S[1] = o_wrap(t * 0.1, TAU_D);
    for (i = 0; i < 4; i++) F[i] = o_wrap(ft * (1.0 - 3.5 / (i + 1)), TAU_D);
    for (i = 0; i < 5; i++) { N[2*i] = o_wrap(t * 0.5 * k, 256.0); N[2*i+1] = o_wrap(-t * 1.6 * k, 256.0); k *= 2.03; }
    oUniform1fv(o_uW, 9, W); oUniform2fv(o_uS, 1, S); oUniform4fv(o_uF, 1, F); oUniform2fv(o_uN, 5, N);
    oUniform1f(o_uZ, o_wrap(t, 61.0));
}

static void ocean_render(int w, int h, double t, const ocean_params *op) {
    float P[4];
    int rw = w, rh = h;
    if (w <= 0 || h <= 0) return;
    if (op->maxw > 0 && w > op->maxw) { rw = op->maxw; rh = (int)((long long)h * rw / w); if (rh < 1) rh = 1; }

    glViewport(0, 0, rw, rh);
    oUseProgram(o_prog);
    oUniform2f(o_uR, (float)rw, (float)rh);
    ocean_phases(t);
    P[0] = op->height; P[1] = op->glow; P[2] = op->foam; P[3] = op->bright;
    oUniform4fv(o_uP, 1, P);
    oUniform1f(o_uV, op->view);
    glBegin(GL_TRIANGLES);
    glVertex2f(-1.f, -1.f); glVertex2f(3.f, -1.f); glVertex2f(-1.f, 3.f);
    glEnd();
    oUseProgram(0);

    if (rw != w || rh != h) {
        /* a kisebb képet textúrába másolja és teljes méretre nagyítja */
        glBindTexture(GL_TEXTURE_2D, o_tex);
        if (o_texW != rw || o_texH != rh) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, rw, rh, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); /* CLAMP_TO_EDGE */
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
            o_texW = rw; o_texH = rh;
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, rw, rh);
        glViewport(0, 0, w, h);
        glEnable(GL_TEXTURE_2D);
        glColor3f(1.f, 1.f, 1.f);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(-1, -1);
        glTexCoord2f(1, 0); glVertex2f(1, -1);
        glTexCoord2f(1, 1); glVertex2f(1, 1);
        glTexCoord2f(0, 1); glVertex2f(-1, 1);
        glEnd();
        glDisable(GL_TEXTURE_2D);
    }
}

#endif
