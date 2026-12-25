/*
 * Wat de drie werelden en het programma eromheen delen: het toeval, de regels, de kleuren en de vensters.
 * Met -DKAAL blijven Windows en OpenGL weg; dan is alleen de berekening te bouwen, om die te vergelijken met de site.
 */
#ifndef GEMEEN_H
#define GEMEEN_H
#ifndef KAAL
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifndef KAAL
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>

/* ---------- OpenGL: de functies die nodig zijn, opgevraagd bij de grafische kaart ---------- */
#define GLLIJST(F) \
  F(PFNGLCREATESHADERPROC, glCreateShader) F(PFNGLSHADERSOURCEPROC, glShaderSource) F(PFNGLCOMPILESHADERPROC, glCompileShader) \
  F(PFNGLCREATEPROGRAMPROC, glCreateProgram) F(PFNGLATTACHSHADERPROC, glAttachShader) F(PFNGLLINKPROGRAMPROC, glLinkProgram) \
  F(PFNGLGETPROGRAMIVPROC, glGetProgramiv) F(PFNGLUSEPROGRAMPROC, glUseProgram) F(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
  F(PFNGLUNIFORM1IPROC, glUniform1i) F(PFNGLUNIFORM1FPROC, glUniform1f) F(PFNGLUNIFORM2FPROC, glUniform2f) \
  F(PFNGLUNIFORM3FPROC, glUniform3f) F(PFNGLUNIFORM3FVPROC, glUniform3fv) F(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
  F(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) F(PFNGLGENBUFFERSPROC, glGenBuffers) F(PFNGLBINDBUFFERPROC, glBindBuffer) \
  F(PFNGLBUFFERDATAPROC, glBufferData) F(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
  F(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) F(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
  F(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor) F(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced) \
  F(PFNGLACTIVETEXTUREPROC, glActiveTexture) F(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
  F(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) F(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
  F(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) F(PFNGLDRAWBUFFERSPROC, glDrawBuffers) F(PFNGLBLENDEQUATIONPROC, glBlendEquation)
#define F(t, n) extern t n;
GLLIJST(F)
#undef F
GLuint prog(const char *vs, const char *fs);          /* 0 als het niet lukt */
GLint U(GLuint p, const char *nm);                    /* de plaats van een uniform, één keer opgezocht */
void doek(GLuint *t, int soort, int w, int h);        /* een lege textuur om op te tekenen */
#else
typedef unsigned GLuint; typedef void *HWND; typedef void *HDC;
#endif

#define K 6                     /* soorten, in elke wereld */
#define SPS 60                  /* stappen per seconde */
#define WERELD 240              /* seconden tot er nieuwe regels komen */
#define MAXBEELD 8
#define PI2 6.283185307179586

/* ---------- een beeld: één venster ---------- */
typedef struct {
  HWND achter, venster; HDC dc;        /* het zwarte venster over het hele scherm, en daarin het venster met de tekening */
  int pw, ph;                          /* beeldpunten van het venster */
  double schaal;                       /* de schaalfactor van Windows: 1 = 96 dpi */
  int W, H; double DPR;                /* de maat waarop getekend wordt, en tekenpunten per css-pixel */
  int aan;                             /* doet mee met OpenGL */
} Beeld;
extern Beeld beeld[MAXBEELD];
extern int nBeeld, voorbeeld;

/* ---------- de instellingen van de gekozen wereld ---------- */
enum { WILD, CELLEN, ACHTERVOLGING, SLANGEN, GAS, NPRESET };
enum { WISSELEND, SPECTRUM, VUUR, IJS, SNOEP, MONO, NPALET };
typedef struct { int preset, palet, evolve, zoom; } Keuze;   /* zoom: 0 tot 100 */
extern Keuze keuze;

/* ---------- een wereld ---------- */
typedef struct {
  const wchar_t *naam;
  Keuze standaard;
  void (*begin)(void);                 /* verse soep en verse regels; de vensters staan er al */
  void (*stap)(void);                  /* 1/60 seconde verder */
  void (*kijk)(double dt);             /* regie: camera, nieuwe regels, kleuren */
#ifndef KAAL
  int (*klaarzetten)(void);            /* shaders en buffers; 0 als het niet lukt */
  void (*maat)(int i);                 /* de tekendoeken van beeld i, op de maat W x H */
  void (*ruimOp)(int i);
  void (*teken)(int i, GLuint naar, double licht, int s);   /* s: het aantal stappen sinds de vorige tekening */
#endif
} Wereld;
extern const Wereld wPrimordium, wAbyssus, wNavis;
#ifdef PROEF   /* alleen in de testbouw: een vast moment klaarzetten; st: -1 begin, 0 en hoger na elke stap, -2 aan het eind */
void proefPrimordium(int st, uint32_t zaad, uint32_t soep, const double *p);
void proefAbyssus(int st, uint32_t zaad, uint32_t soep, const double *p);
void proefNavis(int st, uint32_t zaad, uint32_t soep, const double *p);
#endif

/* ---------- toeval en rekenwerk ---------- */
extern uint32_t kans;           /* de generator voor alles wat niet bij een wereld zelf hoort */
static inline double mulberry32(uint32_t *s)
{
  uint32_t a = *s += 0x6D2B79F5u, t = (a ^ a >> 15) * (1u | a);
  t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
  return (double)(t ^ t >> 14) / 4294967296.0;
}
static inline double toeval(void) { return mulberry32(&kans); }
static inline uint32_t rand32(void) { return (uint32_t)(toeval() * 4294967296.0); }
static inline double klem(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

/* ---------- regels en kleuren, gelijk aan die van de site ---------- */
void genSeed(float *mat, uint32_t zaad);              /* hetzelfde zaad geeft in elke wereld dezelfde regels */
void regels(float *mat);                              /* volgens de gekozen preset */
void muteer(float *mat, double hoeveel, double (*rnd)(void));
void palet(int p, int heel, float *kleur);            /* heel: afgerond zoals een kleur in css */
void volgendPalet(int heel, float *kleur);            /* het gekozen palet, of het volgende als dat op wisselend staat */
#endif
