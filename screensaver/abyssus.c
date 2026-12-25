/*
 * Abyssus als schermbeveiliging voor Windows.
 *
 * De diepte van Abyssus (../abyssus.html), maar dan als één zelfstandig .scr-bestand: dezelfde krachtwet,
 * dezelfde zaden en dezelfde shaders, zonder browser en zonder externe bibliotheken. Het gebruikt alleen
 * wat Windows zelf al heeft (OpenGL 3.3 uit de grafische kaart).
 *
 * De camera cirkelt om de diepte, reist af en toe een poosje mee met een vorm, en om de vier minuten
 * krijgt de wereld nieuwe regels en een ander palet. Een muisbeweging, klik of toets stopt hem.
 *
 * Bouwen:   ./bouw.sh          (Linux met mingw-w64; geeft Abyssus.scr)
 * Draaien:  Abyssus.scr /s     schermvullend
 *           Abyssus.scr /p <venster>   het voorbeeldje in het venster van Windows
 *           Abyssus.scr /c     uitleg (er valt niets in te stellen)
 *
 * De namen van de functies zijn die van abyssus.html, zodat de twee naast elkaar te leggen zijn. Dezelfde
 * begintoestand geeft exact dezelfde posities: posities staan in float, er wordt gerekend in double, en
 * alles gebeurt in dezelfde volgorde.
 */
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ---------- de wereld: een kubus met zijde L die op alle zes de vlakken doorloopt ---------- */
#define N 4600                  /* deeltjes */
#define K 6                     /* soorten */
#define MAXK 16                 /* kleur 16 is die van de zwevende stofjes */
#define NMOTE 480               /* stofjes: alleen voor het dieptegevoel */
#define CAP 1500                /* grootste vorm die gevolgd kan worden */
#define MINBODY 8               /* kleinste vorm */
#define SPS 60                  /* stappen per seconde */
#define GMAX 729                /* cellen van het rooster: 9 x 9 x 9 */
static const double L = 880, HL = 440, VIS = 0.475 * 880, FADE0 = 0.34 * 880;
static const double R0 = 91.2, LINKF = 0.42, PI2 = 6.283185307179586;
/* de schuiven van Abyssus op hun beginstand */
static const double rN = 0.12, FORCE = 11, FHL = 0.04, BETA = 0.3, DT = 0.02;
static const double STREEP = 0.35, MIST = 0.55, DOF = 0.5, GLOED = 0.7;

static double RM;
static float buf[12][N];
static float *X = buf[0], *Y = buf[1], *Z = buf[2], *VX = buf[3], *VY = buf[4], *VZ = buf[5];
static float *X2 = buf[6], *Y2 = buf[7], *Z2 = buf[8], *VX2 = buf[9], *VY2 = buf[10], *VZ2 = buf[11];
static uint8_t tbuf[2][N], *T = tbuf[0], *T2 = tbuf[1];
static int ibuf[2][N], *ID = ibuf[0], *ID2 = ibuf[1];
static int INV[N], CI[N], CEL[N], stamp[N], queue[N], gen;
static float AFF[N];
static int G, G3, cStart[GMAX + 1], cFill[GMAX];
static int nbA[27], nbB[27];
static float shX[27], shY[27], shZ[27];
static float MX[NMOTE], MY[NMOTE], MZ[NMOTE];
static float mat[K * K];
static uint32_t rng = 1, kans = 1;        /* de generator van de wereld, en die voor al het andere toeval */
static long stepN;

static int fol[CAP], folTmp[CAP], folN;   /* de gevolgde vorm, als vaste nummers */
static float folW[CAP];
static int bfsTrunc;
static struct {
  double tx, ty, tz, trX, trY, trZ, cvx, cvy, cvz, fvx, fvy, fvz;   /* het midden van de wereld, en de volger */
  double lx, ly, lz, vx, vy, vz;                                    /* overhellen naar de vorm; midden van het beeld */
  double yaw, pitch, dist;
} cam;

static double mulberry32(uint32_t *s)
{
  uint32_t a = *s += 0x6D2B79F5u, t = (a ^ a >> 15) * (1u | a);
  t = (t + (t ^ t >> 7) * (61u | t)) ^ t;
  return (double)(t ^ t >> 14) / 4294967296.0;
}
static double rnd(void) { return mulberry32(&rng); }
static double toeval(void) { return mulberry32(&kans); }
static uint32_t rand32(void) { return (uint32_t)(toeval() * 4294967296.0); }
static double wr(double d) { return d - L * floor(d / L + 0.5); }   /* de kortste weg, over de naad heen */
static double klem(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

/* dezelfde generator als Primordium, Navis en Abyssus: hetzelfde zaad geeft dezelfde regels */
static void genSeed(uint32_t s)
{
  uint32_t r = s ? s : 1;
  for (int i = 0; i < K * K; i++) mat[i] = (float)(mulberry32(&r) * 2 - 1);
}
/* verse oersoep door de hele kubus */
static void scatter(uint32_t zaad)
{
  rng = zaad;
  for (int i = 0; i < N; i++) {
    X[i] = (float)(cam.tx + (rnd() - .5) * L); Y[i] = (float)(cam.ty + (rnd() - .5) * L); Z[i] = (float)(cam.tz + (rnd() - .5) * L);
    VX[i] = VY[i] = VZ[i] = 0; T[i] = (uint8_t)(rnd() * K); ID[i] = i; INV[i] = i;
  }
  memset(AFF, 0, sizeof AFF); folN = 0;
}

/* Wat over de verre kant van de kubus drijft, komt aan de overkant terug als verse soep, altijd buiten beeld. */
static void renew(void)
{
  if (fabs(cam.tx) > 4 * L || fabs(cam.ty) > 4 * L || fabs(cam.tz) > 4 * L) {   /* getallen klein houden */
    const double sx = L * floor(cam.tx / L + .5), sy = L * floor(cam.ty / L + .5), sz = L * floor(cam.tz / L + .5);
    cam.tx -= sx; cam.ty -= sy; cam.tz -= sz; cam.trX -= sx; cam.trY -= sy; cam.trZ -= sz;
    cam.vx -= sx; cam.vy -= sy; cam.vz -= sz;
    for (int i = 0; i < N; i++) { X[i] = (float)(X[i] - sx); Y[i] = (float)(Y[i] - sy); Z[i] = (float)(Z[i] - sz); }
  }
  const double tx = cam.tx, ty = cam.ty, tz = cam.tz;
  for (int i = 0; i < N; i++) {
    const double kx = floor((X[i] - tx) / L + .5), ky = floor((Y[i] - ty) / L + .5), kz = floor((Z[i] - tz) / L + .5);
    if (kx != 0 || ky != 0 || kz != 0) {
      X[i] = (float)(X[i] - kx * L); Y[i] = (float)(Y[i] - ky * L); Z[i] = (float)(Z[i] - kz * L);
      T[i] = (uint8_t)(rnd() * K); VX[i] = VY[i] = VZ[i] = 0; AFF[ID[i]] = 0;
    }
  }
}

/* Het rooster: cellen minstens zo breed als de straal. De deeltjes liggen per cel naast elkaar in het geheugen,
 * op volgorde van hun vaste nummer. */
static int cel1(double v, double o, double ic) { int c = (int)((v - o) * ic); return c >= G ? G - 1 : c < 0 ? 0 : c; }
static void buildGrid(void)
{
  G = (int)floor(L / RM); if (G < 3) G = 3;
  G3 = G * G * G;
  const double ox = cam.tx - HL, oy = cam.ty - HL, oz = cam.tz - HL, ic = 1 / (L / G);
  memset(cStart, 0, sizeof cStart);
  for (int id = 0; id < N; id++) {
    const int i = INV[id], c = (cel1(Z[i], oz, ic) * G + cel1(Y[i], oy, ic)) * G + cel1(X[i], ox, ic);
    CI[id] = c; cStart[c + 1]++;
  }
  for (int c = 0; c < G3; c++) { cStart[c + 1] += cStart[c]; cFill[c] = cStart[c]; }
  for (int id = 0; id < N; id++) {
    const int i = INV[id], c = CI[id], d = cFill[c]++;
    X2[d] = X[i]; Y2[d] = Y[i]; Z2[d] = Z[i]; VX2[d] = VX[i]; VY2[d] = VY[i]; VZ2[d] = VZ[i]; T2[d] = T[i]; ID2[d] = id; CEL[d] = c;
  }
#define RUIL(t, a, b) { t *h = a; a = b; b = h; }
  RUIL(float, X, X2) RUIL(float, Y, Y2) RUIL(float, Z, Z2) RUIL(float, VX, VX2) RUIL(float, VY, VY2) RUIL(float, VZ, VZ2)
  RUIL(uint8_t, T, T2) RUIL(int, ID, ID2)
  for (int d = 0; d < N; d++) INV[ID[d]] = d;
}
/* de 27 buurcellen, elk met de verschuiving die hem over de naad heen brengt */
static int neighbours(int c)
{
  const int cx = c % G, cy = c / G % G, cz = c / (G * G); int m = 0;
  for (int oz = -1; oz <= 1; oz++) { int zz = cz + oz; float sz = 0; if (zz < 0) { zz += G; sz = -(float)L; } else if (zz >= G) { zz -= G; sz = (float)L; }
    for (int oy = -1; oy <= 1; oy++) { int yy = cy + oy; float sy = 0; if (yy < 0) { yy += G; sy = -(float)L; } else if (yy >= G) { yy -= G; sy = (float)L; }
      for (int ox = -1; ox <= 1; ox++) { int xx = cx + ox; float sx = 0; if (xx < 0) { xx += G; sx = -(float)L; } else if (xx >= G) { xx -= G; sx = (float)L; }
        const int cc = (zz * G + yy) * G + xx, a = cStart[cc], b = cStart[cc + 1]; if (a == b) continue;
        nbA[m] = a; nbB[m] = b; shX[m] = sx; shY[m] = sy; shZ[m] = sz; m++; } } }
  return m;
}

/* ---------- vormen: deeltjes dichter bij elkaar dan LINKF maal de straal ---------- */
static int bfs(int start, int cap, int q0)
{
  const double L2 = (LINKF * RM) * (LINKF * RM); int qh = q0, qt = q0;
  queue[qt++] = start; stamp[start] = gen;
  while (qh < qt) {
    const int i = queue[qh++], m = neighbours(CEL[i]); const double xi = X[i], yi = Y[i], zi = Z[i];
    for (int q = 0; q < m; q++) {
      const double ox = shX[q] - xi, oy = shY[q] - yi, oz = shZ[q] - zi;
      for (int j = nbA[q]; j < nbB[q]; j++) {
        if (stamp[j] == gen) continue;
        const double dx = X[j] + ox, dy = Y[j] + oy, dz = Z[j] + oz;
        if (dx * dx + dy * dy + dz * dz < L2) { stamp[j] = gen; if (qt - q0 < cap) queue[qt++] = j; else bfsTrunc = 1; }
      }
    }
  }
  return qt;
}
static double Bx, By, Bz, Mx, My, Mz, Brad;   /* zwaartepunt, snelheid en straal van een vorm */
static void body(const int *list, int cnt, const float *w)
{
  const int i0 = INV[list[0]]; const double rx = X[i0], ry = Y[i0], rz = Z[i0]; double sx = 0, sy = 0, sz = 0, sw = 0, s2 = 0;
  for (int q = 0; q < cnt; q++) {
    const int i = INV[list[q]]; const double a = w[q], dx = wr(X[i] - rx), dy = wr(Y[i] - ry), dz = wr(Z[i] - rz);
    sx += dx * a; sy += dy * a; sz += dz * a; sw += a; s2 += (dx * dx + dy * dy + dz * dz) * a;
  }
  if (!(sw > 0)) sw = 1;
  sx /= sw; sy /= sw; sz /= sw; Bx = rx + sx; By = ry + sy; Bz = rz + sz;
  Brad = sqrt(klem(s2 / sw - sx * sx - sy * sy - sz * sz, 0, 1e9));
}
static void meanV(const int *list, int cnt, const float *w)
{
  double a = 0, b = 0, c = 0, sw = 0;
  for (int q = 0; q < cnt; q++) { const int i = INV[list[q]]; const double k = w[q]; a += VX[i] * k; b += VY[i] * k; c += VZ[i] * k; sw += k; }
  if (!(sw > 0)) sw = 1;
  Mx = a / sw; My = b / sw; Mz = c / sw;
}
/* Vier keer per seconde wordt de vorm opnieuw herkend: van alle klompen waar zijn deeltjes nu bij horen, telt die met
 * de sterkste band. Een nieuwkomer krijgt langzaam een band, een achterblijver verliest hem langzaam. */
static void refollow(void)
{
  const int on = folN; double wt = 0, bSc = 0; int qt = 0, bA = 0, bB = 0, bT = 0, k = 0;
  for (int q = 0; q < on; q++) wt += AFF[fol[q]];
  gen++;
  for (int q = 0; q < on; q++) {
    const int s = INV[fol[q]]; if (stamp[s] == gen) continue;
    bfsTrunc = 0; const int a = qt; qt = bfs(s, 2 * CAP, a);
    double sc = 0; for (int r = a; r < qt; r++) sc += AFF[ID[queue[r]]];
    if (sc > bSc) { bSc = sc; bA = a; bB = qt; bT = bfsTrunc; }
  }
  gen++; const int big = bT || bB - bA > CAP;
  if (bSc >= 0.3 * wt && bB - bA >= MINBODY)
    for (int r = bA; r < bB && k < CAP; r++) { const int i = queue[r], id = ID[i]; if (big && !(AFF[id] > 0)) continue; folTmp[k++] = id; stamp[i] = gen; }
  if (k < MINBODY) { folN = 0; return; }   /* uiteengevallen */
  for (int i = 0; i < N; i++) {
    const int id = ID[i]; const double a = AFF[id];
    if (stamp[i] == gen) AFF[id] = (float)(a > 0 ? (a + 0.03 < 1 ? a + 0.03 : 1) : 0.01);
    else if (a > 0) { const float b = (float)(a * 0.97); AFF[id] = b < 0.02 ? 0 : b; }
  }
  for (int q = 0; q < k; q++) { fol[q] = folTmp[q]; folW[q] = AFF[folTmp[q]]; }
  folN = k;
}
/* de grootste vorm rond het midden van het beeld gaan volgen */
static int follow(double R)
{
  static int best[CAP]; int bn = 0; gen++;
  for (int i = 0; i < N; i++) {
    if (stamp[i] == gen) continue;
    const double dx = X[i] - cam.vx, dy = Y[i] - cam.vy, dz = Z[i] - cam.vz; if (dx * dx + dy * dy + dz * dz > R * R) continue;
    const int e = bfs(i, CAP, 0); if (e > bn && e >= MINBODY) { bn = e; for (int q = 0; q < e; q++) best[q] = ID[queue[q]]; }
  }
  if (!bn) return 0;
  memset(AFF, 0, sizeof AFF);
  for (int q = 0; q < bn; q++) { AFF[best[q]] = 1; fol[q] = best[q]; folW[q] = 1; }
  folN = bn; return 1;
}
/* Het midden van de wereld glijdt achter de gevolgde vorm aan, rustig in het midden en steviger naarmate hij verder weg is. */
static void cameraStep(void)
{
  static const double CH = 1.0 / 60, CK = 0.45, CK2 = 0.18, CS0 = 0.3, CTA = 0.12, CAD = 0.85;
  const double CLIM = 2 * R0, CF = 1 - exp(-CH / 0.4);
  if (!folN) {   /* niets te volgen: uitglijden */
    const double k = exp(-CH / 0.35); cam.cvx *= k; cam.cvy *= k; cam.cvz *= k;
    cam.tx += cam.cvx * CH; cam.ty += cam.cvy * CH; cam.tz += cam.cvz * CH;
    cam.trX = cam.tx; cam.trY = cam.ty; cam.trZ = cam.tz; cam.fvx = cam.cvx; cam.fvy = cam.cvy; cam.fvz = cam.cvz;
    return;
  }
  body(fol, folN, folW); meanV(fol, folN, folW);
  const double ptx = cam.trX, pty = cam.trY, ptz = cam.trZ;
  cam.trX += Mx * DT + wr(Bx - cam.trX) * 0.05; cam.trY += My * DT + wr(By - cam.trY) * 0.05; cam.trZ += Mz * DT + wr(Bz - cam.trZ) * 0.05;
  cam.fvx += ((cam.trX - ptx) / CH - cam.fvx) * CF; cam.fvy += ((cam.trY - pty) / CH - cam.fvy) * CF; cam.fvz += ((cam.trZ - ptz) / CH - cam.fvz) * CF;
  const double ex = cam.trX - cam.tx, ey = cam.trY - cam.ty, ez = cam.trZ - cam.tz, d = sqrt(ex * ex + ey * ey + ez * ez);
  const double r0 = RM < 0.4 * CLIM ? RM : 0.4 * CLIM, s = klem((d - CS0 * CLIM) / ((1 - CS0) * CLIM), 0, 1);
  const double u = d > r0 ? ((d - r0) / CK + (d > CS0 * CLIM ? d - CS0 * CLIM : 0) / CK2) / d : 0;
  const double ka = 1 - exp(-CH / (CTA * (1 - CAD * s)));
  cam.cvx += (cam.fvx + ex * u - cam.cvx) * ka; cam.cvy += (cam.fvy + ey * u - cam.cvy) * ka; cam.cvz += (cam.fvz + ez * u - cam.cvz) * ka;
  cam.tx += cam.cvx * CH; cam.ty += cam.cvy * CH; cam.tz += cam.cvz * CH;
  const double ex2 = cam.trX - cam.tx, ey2 = cam.trY - cam.ty, ez2 = cam.trZ - cam.tz, d2 = sqrt(ex2 * ex2 + ey2 * ey2 + ez2 * ez2);
  if (d2 > CLIM) { const double f = (d2 - CLIM) / d2; cam.tx += ex2 * f; cam.ty += ey2 * f; cam.tz += ez2 * f; }
}

/* ---------- één stap: die van Primordium, in drie dimensies ---------- */
static void step(void)
{
  renew(); buildGrid();
  const double ff = pow(0.5, DT / FHL), r2 = RM * RM, fpf = RM * FORCE * DT, ib = 1 / (1 - BETA), ir = 1 / RM;
  for (int c = 0; c < G3; c++) {
    const int s0 = cStart[c], e0 = cStart[c + 1]; if (s0 == e0) continue;
    const int m = neighbours(c);
    for (int i = s0; i < e0; i++) {
      const double xi = X[i], yi = Y[i], zi = Z[i]; const float *rij = mat + T[i] * K; double fx = 0, fy = 0, fz = 0;
      for (int q = 0; q < m; q++) {
        const double ox = shX[q] - xi, oy = shY[q] - yi, oz = shZ[q] - zi;
        for (int j = nbA[q], b = nbB[q]; j < b; j++) {
          const double dx = X[j] + ox, dy = Y[j] + oy, dz = Z[j] + oz, d2 = dx * dx + dy * dy + dz * dz;
          if (d2 < r2 && d2 > 0) {
            const double d = sqrt(d2), rr = d * ir;
            const double f = rr < BETA ? rr / BETA - 1 : rij[T[j]] * (1 - fabs(2 * rr - 1 - BETA) * ib);
            const double id = f / d; fx += dx * id; fy += dy * id; fz += dz * id;
          }
        }
      }
      VX[i] = (float)(VX[i] * ff + fx * fpf); VY[i] = (float)(VY[i] * ff + fy * fpf); VZ[i] = (float)(VZ[i] * ff + fz * fpf);
    }
  }
  for (int i = 0; i < N; i++) { X[i] = (float)(X[i] + VX[i] * DT); Y[i] = (float)(Y[i] + VY[i] * DT); Z[i] = (float)(Z[i] + VZ[i] * DT); }
  for (int i = 0; i < NMOTE; i++) { double y = MY[i] - 0.05; if (y < 0) y += L; MY[i] = (float)y; }   /* de stofjes zinken heel langzaam */
  stepN++;
  if (folN && stepN % 15 == 0) refollow();
  cameraStep();
}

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
  F(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers)
#define F(t, n) static t n;
GLLIJST(F)
#undef F

/* De shaders zijn letterlijk die van abyssus.html; alleen de versieregel is anders en uFade is erbij gekomen. */
static const char VS_P[] =
  "precision highp float;\n"
  "layout(location=0) in vec2 aC;\n"
  "layout(location=1) in vec4 aP;   // position relative to the view's centre; species (16 = a mote)\n"
  "layout(location=2) in vec4 aV;   // velocity; fade at the rim of the ball\n"
  "uniform vec3 uCam,uRt,uUp,uFw,uCols[17];\n"
  "uniform vec2 uHalf;\n"
  "uniform float uF,uRad,uFocus,uAper,uMaxCoc,uStreak,uFogK,uFogZ,uNear;\n"
  "out vec2 vL,vS;out float vLen,vQ,vAA,vA,vFog;out vec3 vCol;\n"
  "void main(){\n"
  "  bool mote=aP.w>15.5;\n"
  "  vec3 v=aP.xyz-uCam;float z=dot(v,uFw);\n"
  "  if(z<uNear){gl_Position=vec4(2.,2.,2.,1.);vL=vS=vec2(0.);vLen=vQ=vAA=vA=vFog=0.;vCol=vec3(0.);return;}\n"
  "  vec2 sh=vec2(dot(v,uRt),dot(v,uUp))/z*uF;\n"
  "  vec3 vt=v-aV.xyz*(mote?0.:uStreak);float zt=max(dot(vt,uFw),uNear);\n"
  "  vec2 st=vec2(dot(vt,uRt),dot(vt,uUp))/zt*uF;\n"
  "  float rad=uRad*(mote?.3:1.),rs=uF*rad/z;\n"
  "  float coc=min(uAper*uF*abs(z-uFocus)/(z*uFocus),uMaxCoc);\n"
  "  float R=max(rs+coc,.9);\n"
  "  vec2 d=sh-st;float ln=length(d);\n"
  "  float cap=uF*.12;if(ln>cap){d*=cap/ln;ln=cap;st=sh-d;}\n"
  "  vec2 a=ln>1e-3?d/ln:vec2(1.,0.),p=vec2(-a.y,a.x);\n"
  "  vec2 pos=mix(st-a*R,sh+a*R,aC.x*.5+.5)+p*aC.y*R;\n"
  "  vL=vec2(dot(pos-sh,a),dot(pos-sh,p))/R;vS=(pos-sh)/R;\n"
  "  vLen=ln/R;vQ=rs/R;vAA=1./R;\n"
  "  float fog=1.-exp(-uFogK*max(z-uFogZ,0.));\n"
  "  float qs=rs/(rs+coc+1e-6),cover=min(1.,(rs+coc)/.9);\n"
  "  vA=aV.w*(1.-.8*fog)*cover*cover*max(pow(qs,1.4),.07)*(mote?.38:1.);\n"
  "  vFog=fog*.85;vCol=uCols[int(aP.w+.5)];\n"
  "  gl_Position=vec4(pos/uHalf,0.,1.);\n"
  "}\n";
static const char FS_P[] =
  "precision highp float;\n"
  "in vec2 vL,vS;in float vLen,vQ,vAA,vA,vFog;in vec3 vCol;\n"
  "uniform vec3 uLight,uHv,uFogC;\n"
  "out vec4 o;\n"
  "void main(){\n"
  "  float s=vL.x,t=vL.y;\n"
  "  float dc=s>0.?length(vL):(s<-vLen?length(vec2(s+vLen,t)):abs(t));\n"
  "  if(dc>=1.)discard;\n"
  "  float q=vQ,dh=length(vS),blur=clamp(1.-q,0.,1.);\n"
  "  float w=clamp(max(blur,vAA*1.5),.001,1.);\n"
  "  float head=1.-smoothstep(1.-w,1.,dh);\n"
  "  head*=mix(1.,.7+.55*smoothstep(.45,.96,dh),smoothstep(.2,.65,blur));   // bokeh: a brighter rim\n"
  "  float tail=0.;\n"
  "  if(vLen>.05){float al=clamp(1.+s/vLen,0.,1.);tail=(1.-dc)*al*al*.55;}\n"
  "  vec2 u=vS/max(q,1e-3);\n"
  "  vec3 nr=vec3(u,sqrt(max(0.,1.-dot(u,u))));\n"
  "  float lam=max(dot(nr,uLight),0.),sp=pow(max(dot(nr,uHv),0.),28.),rim=pow(1.-nr.z,3.);\n"
  "  vec3 lit=vCol*(.2+.95*lam)+vec3(sp*.85)+vCol*rim*.55;\n"
  "  vec3 c=mix(lit,vCol*.78,smoothstep(.1,.7,blur));\n"
  "  float a=max(head,tail);\n"
  "  vec3 col=head>=tail?c:vCol*.9;\n"
  "  col=mix(col,uFogC,vFog);\n"
  "  a*=vA;o=vec4(col*a,a);\n"
  "}\n";
static const char VS_Q[] =
  "out vec2 vUv;\n"
  "void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);vUv=p*.5+.5;gl_Position=vec4(p,0.,1.);}\n";
static const char FS_DOWN[] =
  "precision highp float;\n"
  "in vec2 vUv;uniform sampler2D uT;uniform vec2 uTx;uniform float uTh;out vec4 o;\n"
  "void main(){\n"
  "  vec3 c=(texture(uT,vUv+uTx*vec2(-1.,-1.)).rgb+texture(uT,vUv+uTx*vec2(1.,-1.)).rgb\n"
  "         +texture(uT,vUv+uTx*vec2(-1.,1.)).rgb+texture(uT,vUv+uTx*vec2(1.,1.)).rgb)*.25;\n"
  "  if(uTh>0.){float b=max(c.r,max(c.g,c.b));float k=clamp((b-uTh*.5)/uTh,0.,1.);c*=k*k;}\n"
  "  o=vec4(c,1.);\n"
  "}\n";
static const char FS_UP[] =
  "precision highp float;\n"
  "in vec2 vUv;uniform sampler2D uT;uniform vec2 uTx;out vec4 o;\n"
  "void main(){\n"
  "  vec3 c=texture(uT,vUv).rgb*4.;\n"
  "  c+=(texture(uT,vUv+vec2(uTx.x,0.)).rgb+texture(uT,vUv-vec2(uTx.x,0.)).rgb\n"
  "     +texture(uT,vUv+vec2(0.,uTx.y)).rgb+texture(uT,vUv-vec2(0.,uTx.y)).rgb)*2.;\n"
  "  c+=texture(uT,vUv+uTx).rgb+texture(uT,vUv-uTx).rgb\n"
  "    +texture(uT,vUv+vec2(uTx.x,-uTx.y)).rgb+texture(uT,vUv+vec2(-uTx.x,uTx.y)).rgb;\n"
  "  o=vec4(c/16.,1.);\n"
  "}\n";
static const char FS_COMP[] =
  "precision highp float;\n"
  "in vec2 vUv;uniform sampler2D uS,uB;uniform float uGlow,uSeed,uFade;uniform vec3 uTop,uBot;out vec4 o;\n"
  "float hash(uvec2 p){uint h=p.x*1597334677u^p.y*3812015801u^uint(uSeed)*2654435769u;\n"
  "  h^=h>>16;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;return float(h)/4294967295.;}\n"
  "void main(){\n"
  "  vec4 s=texture(uS,vUv);\n"
  "  vec3 bg=mix(uBot,uTop,smoothstep(0.,1.,vUv.y));\n"
  "  vec2 g=(vUv-vec2(.5,1.15))*vec2(1.25,1.);bg+=uTop*.9*exp(-dot(g,g)*3.2);   // light from far above\n"
  "  vec3 c=bg*(1.-s.a)+s.rgb+texture(uB,vUv).rgb*uGlow;\n"
  "  c=1.-exp(-c*1.8);\n"
  "  c+=(hash(uvec2(gl_FragCoord.xy))-.5)/255.;\n"
  "  o=vec4(c*uFade,1.);\n"
  "}\n";
static GLuint pP, pDown, pUp, pComp, vao, vaoQ, ib;

static GLuint prog(const char *vs, const char *fs)
{
  const char *src[2] = { "#version 330 core\n", NULL }; GLuint p = glCreateProgram(), s; GLint ok = 0;
  s = glCreateShader(GL_VERTEX_SHADER); src[1] = vs; glShaderSource(s, 2, src, NULL); glCompileShader(s); glAttachShader(p, s);
  s = glCreateShader(GL_FRAGMENT_SHADER); src[1] = fs; glShaderSource(s, 2, src, NULL); glCompileShader(s); glAttachShader(p, s);
  glLinkProgram(p); glGetProgramiv(p, GL_LINK_STATUS, &ok);
  return ok ? p : 0;
}
static GLint U(GLuint p, const char *nm)   /* de plaats van een uniform, één keer opgezocht */
{
  static struct { GLuint p; const char *nm; GLint l; } c[64]; static int n;
  for (int i = 0; i < n; i++) if (c[i].nm == nm && c[i].p == p) return c[i].l;
  const GLint l = glGetUniformLocation(p, nm); if (n < 64) { c[n].p = p; c[n].nm = nm; c[n++].l = l; }
  return l;
}

/* ---------- een beeld: één venster, met zijn eigen kijkhoek en zijn eigen tekendoeken ---------- */
#define NMIP 6
typedef struct {
  HWND achter, venster; HDC dc;        /* het zwarte venster over het hele scherm, en daarin het venster met de tekening */
  int pw, ph;                          /* beeldpunten van het venster */
  double schaal;                       /* de schaalfactor van Windows: 1 = 96 dpi */
  double yaw;                          /* elk volgend scherm kijkt vanaf een andere kant de diepte in */
  int W, H, nm, mw[NMIP], mh[NMIP];    /* de maat waarop getekend wordt, en die van de gloed */
  double DPR, F, focus;
  GLuint st, sf, mt[NMIP], mf[NMIP];
  double ox, oy, oz, fx, fy, fz, rx, rz, ux, uy, uz;   /* camera, vooruit, rechts, omhoog */
} Beeld;
#define MAXBEELD 8
static Beeld beeld[MAXBEELD];
static int nBeeld;

/* Automatische kwaliteit: kan het tekenen het niet bijhouden, dan met minder beeldpunten. */
static const double QL[] = { 1, 0.8, 0.65, 0.5, 0.4 };
#define NQL 5
static int niveau;
static double effDPR(const Beeld *b, int l)
{
  const double d = b->schaal < 2 ? b->schaal : 2, laagst = d < 0.6 ? d : 0.6;   /* nooit grover dan 0,6 beeldpunt per css-pixel */
  return d * QL[l] > laagst ? d * QL[l] : laagst;
}
static void doek(GLuint *t, GLuint *f, int w, int h)
{
  glGenTextures(1, t); glBindTexture(GL_TEXTURE_2D, *t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  glGenFramebuffers(1, f); glBindFramebuffer(GL_FRAMEBUFFER, *f);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *t, 0);
}
static void ruimOp(Beeld *b)
{
  if (!b->st) return;
  glDeleteTextures(1, &b->st); glDeleteFramebuffers(1, &b->sf); glDeleteTextures(b->nm, b->mt); glDeleteFramebuffers(b->nm, b->mf);
  b->st = 0; b->nm = 0;
}
static const double FOV2 = 26 * 3.141592653589793 / 180;   /* de halve beeldhoek */
static void maat(Beeld *b)
{
  b->DPR = effDPR(b, niveau);
  b->W = (int)floor(b->pw / b->schaal * b->DPR + .5); b->H = (int)floor(b->ph / b->schaal * b->DPR + .5);
  if (b->W < 1) b->W = 1;
  if (b->H < 1) b->H = 1;
  b->F = b->H / 2.0 / tan(FOV2);
  ruimOp(b); doek(&b->st, &b->sf, b->W, b->H);
  int w = b->W, h = b->H;
  while (b->nm < NMIP) {
    w = w > 1 ? w >> 1 : 1; h = h > 1 ? h >> 1 : 1;
    b->mw[b->nm] = w; b->mh[b->nm] = h; doek(&b->mt[b->nm], &b->mf[b->nm], w, h); b->nm++;
    if (w < 4 && h < 4) break;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
static void camBasis(Beeld *b)
{
  const double w = cam.yaw + b->yaw, cp = cos(cam.pitch), sp = sin(cam.pitch), cy = cos(w), sy = sin(w);
  b->ox = cp * sy * cam.dist; b->oy = sp * cam.dist; b->oz = cp * cy * cam.dist;
  b->fx = -cp * sy; b->fy = -sp; b->fz = -cp * cy;
  b->rx = cy; b->rz = -sy;
  b->ux = -sy * sp; b->uy = cp; b->uz = -cy * sp;
}

/* ---------- wat er getekend wordt: elk deeltje in de bol, gesorteerd van ver naar dichtbij ---------- */
#define NINST (N + NMOTE)
static float inst[NINST][8], instS[NINST][8];
static int zacht = 1;   /* deeltjes vlak voor de lens vervagen, anders zweven er van dichtbij reusachtige bollen langs */
static void buildInstances(const Beeld *b, int *aantal)
{
  static uint16_t sleutel[NINST]; static int o1[NINST], o2[NINST];
  const double tx = cam.tx, ty = cam.ty, tz = cam.tz, lx = cam.vx - tx, ly = cam.vy - ty, lz = cam.vz - tz;
  const double V2 = VIS * VIS, IW = 1 / (VIS - FADE0), limX = (b->W * 0.5 + 90 * b->DPR) / b->F, limY = (b->H * 0.5 + 90 * b->DPR) / b->F;
  int m = 0;
  for (int i = 0; i < NINST; i++) {
    const int stof = i >= N, q = stof ? i - N : INV[i]; double qx, qy, qz;
    if (stof) { qx = wr(MX[q] - tx); qy = wr(MY[q] - ty); qz = wr(MZ[q] - tz); } else { qx = X[q] - tx; qy = Y[q] - ty; qz = Z[q] - tz; }
    const double d2 = qx * qx + qy * qy + qz * qz; if (d2 >= V2) continue;
    const double px = qx - lx, py = qy - ly, pz = qz - lz, vx = px - b->ox, vy = py - b->oy, vz = pz - b->oz;
    const double z = vx * b->fx + vy * b->fy + vz * b->fz; if (z < 4) continue;
    const double sx = (vx * b->rx + vz * b->rz) / z, sy = (vx * b->ux + vy * b->uy + vz * b->uz) / z;
    if (sx > limX || sx < -limX || sy > limY || sy < -limY) continue;   /* ruim buiten beeld */
    double e = 1; if (d2 > FADE0 * FADE0) { const double t = (sqrt(d2) - FADE0) * IW; e = 1 - t * t * (3 - 2 * t); }
    if (zacht && z < 80) { if (z < 30) continue; const double t = (z - 30) / 50; e *= t * t * (3 - 2 * t); }
    float *o = inst[m];
    o[0] = (float)px; o[1] = (float)py; o[2] = (float)pz; o[3] = stof ? MAXK : T[q];
    o[4] = stof ? 0 : VX[q]; o[5] = stof ? 0 : VY[q]; o[6] = stof ? 0 : VZ[q]; o[7] = (float)e;
    int zq = (int)(z * 8); if (zq > 65535) zq = 65535;
    sleutel[m] = (uint16_t)(65535 - zq); o1[m] = m; m++;
  }
  for (int s = 0; s < 16; s += 8) {   /* tweemaal tellend sorteren; bij gelijke afstand blijft de volgorde staan */
    int tel[257] = { 0 }; const int *van = s ? o2 : o1; int *naar = s ? o1 : o2;
    for (int i = 0; i < m; i++) tel[(sleutel[i] >> s & 255) + 1]++;
    for (int i = 0; i < 256; i++) tel[i + 1] += tel[i];
    for (int i = 0; i < m; i++) naar[tel[sleutel[van[i]] >> s & 255]++] = van[i];
  }
  for (int i = 0; i < m; i++) memcpy(instS[i], inst[o1[i]], sizeof instS[i]);
  *aantal = m;
}

/* ---------- kleuren: de paletten van Abyssus ---------- */
static float kleur[3 * (MAXK + 1)], doelkleur[3 * (MAXK + 1)];
static void hsl2rgb(double h, double s, double l, float *o)
{
  s /= 100; l /= 100; const double a = s * (l < 1 - l ? l : 1 - l), m[3] = { 0, 8, 4 };
  for (int i = 0; i < 3; i++) { const double k = fmod(m[i] + h / 30, 12); double t = k - 3 < 9 - k ? k - 3 : 9 - k; t = klem(t, -1, 1); o[i] = (float)(l - a * t); }
}
static void palet(int p)
{
  for (int i = 0; i < K; i++) {
    const double h = (double)i / K; float *o = doelkleur + 3 * i;
    if (p == 0) hsl2rgb(h * 360, 95, 60, o);                    /* spectrum */
    else if (p == 1) hsl2rgb(h * 72, 100, 50 + h * 16, o);      /* vuur */
    else if (p == 2) hsl2rgb(170 + h * 130, 90, 62, o);         /* ijs */
    else if (p == 3) hsl2rgb(h * 330, 82, 73, o);               /* snoep */
    else hsl2rgb(155 + h * 45, 22, 38 + h * 48, o);             /* grijs */
  }
  float *o = doelkleur + 3 * MAXK; o[0] = 0.62f; o[1] = 0.68f; o[2] = 0.95f;
}

/* ---------- tekenen: deeltjes, gloed, en samen over de achtergrond van de diepte ---------- */
static double Lv[3], Hv[3];
static int teken_init(void)
{
  static const float hoek[] = { -1, -1, 1, -1, -1, 1, 1, 1 }; GLuint qb;
  if (!(pP = prog(VS_P, FS_P)) || !(pDown = prog(VS_Q, FS_DOWN)) || !(pUp = prog(VS_Q, FS_UP)) || !(pComp = prog(VS_Q, FS_COMP))) return 0;
  glGenVertexArrays(1, &vao); glBindVertexArray(vao);
  glGenBuffers(1, &qb); glBindBuffer(GL_ARRAY_BUFFER, qb); glBufferData(GL_ARRAY_BUFFER, sizeof hoek, hoek, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
  glGenBuffers(1, &ib); glBindBuffer(GL_ARRAY_BUFFER, ib); glBufferData(GL_ARRAY_BUFFER, sizeof instS, NULL, GL_STREAM_DRAW);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 32, NULL); glVertexAttribDivisor(1, 1);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 32, (void *)16); glVertexAttribDivisor(2, 1);
  glGenVertexArrays(1, &vaoQ); glBindVertexArray(vaoQ);
  const double lv[3] = { -0.5, 0.62, 0.6 }, ll = sqrt(lv[0] * lv[0] + lv[1] * lv[1] + lv[2] * lv[2]);   /* het licht komt van linksboven */
  for (int i = 0; i < 3; i++) Lv[i] = lv[i] / ll;
  const double hl = sqrt(Lv[0] * Lv[0] + Lv[1] * Lv[1] + (Lv[2] + 1) * (Lv[2] + 1));
  for (int i = 0; i < 3; i++) Hv[i] = (Lv[i] + (i == 2)) / hl;
  return 1;
}
static void drie(GLuint p, const char *nm, double a, double b, double c) { glUniform3f(U(p, nm), (float)a, (float)b, (float)c); }
static void een(GLuint p, const char *nm, double a) { glUniform1f(U(p, nm), (float)a); }
static void teken(Beeld *b, GLuint naar, double fade)
{
  static int fseed; int m; buildInstances(b, &m);
  glBindBuffer(GL_ARRAY_BUFFER, ib); glBufferData(GL_ARRAY_BUFFER, sizeof instS, NULL, GL_STREAM_DRAW);
  if (m) glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(m * sizeof instS[0]), instS);
  /* 1. de deeltjes, van ver naar dichtbij */
  glBindFramebuffer(GL_FRAMEBUFFER, b->sf); glViewport(0, 0, b->W, b->H);
  glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glUseProgram(pP);
  drie(pP, "uCam", b->ox, b->oy, b->oz); drie(pP, "uRt", b->rx, 0, b->rz); drie(pP, "uUp", b->ux, b->uy, b->uz); drie(pP, "uFw", b->fx, b->fy, b->fz);
  glUniform3fv(U(pP, "uCols"), MAXK + 1, kleur); glUniform2f(U(pP, "uHalf"), b->W / 2.0f, b->H / 2.0f);
  een(pP, "uF", b->F); een(pP, "uRad", 3.8); een(pP, "uFocus", b->focus); een(pP, "uAper", DOF * 45); een(pP, "uMaxCoc", 46 * b->DPR);
  een(pP, "uStreak", DT * STREEP * 9); een(pP, "uFogK", MIST * 2.6 / 760); een(pP, "uFogZ", cam.dist > 0.4 * L ? cam.dist - 0.4 * L : 0); een(pP, "uNear", 4);
  drie(pP, "uLight", Lv[0], Lv[1], Lv[2]); drie(pP, "uHv", Hv[0], Hv[1], Hv[2]); drie(pP, "uFogC", 0.10, 0.12, 0.30);
  glBindVertexArray(vao); if (m) glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, m);
  glBindVertexArray(vaoQ);
  /* 2. de gloed: in steeds kleinere doeken omlaag, en opgeteld weer omhoog */
  glDisable(GL_BLEND); glUseProgram(pDown); glUniform1i(U(pDown, "uT"), 0); glActiveTexture(GL_TEXTURE0);
  for (int i = 0; i < b->nm; i++) {
    glBindFramebuffer(GL_FRAMEBUFFER, b->mf[i]); glViewport(0, 0, b->mw[i], b->mh[i]); glBindTexture(GL_TEXTURE_2D, i ? b->mt[i - 1] : b->st);
    glUniform2f(U(pDown, "uTx"), 1.0f / (float)(i ? b->mw[i - 1] : b->W), 1.0f / (float)(i ? b->mh[i - 1] : b->H)); een(pDown, "uTh", i ? 0 : 0.3);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glUseProgram(pUp); glUniform1i(U(pUp, "uT"), 0);
  for (int i = b->nm - 1; i > 0; i--) {
    glBindFramebuffer(GL_FRAMEBUFFER, b->mf[i - 1]); glViewport(0, 0, b->mw[i - 1], b->mh[i - 1]); glBindTexture(GL_TEXTURE_2D, b->mt[i]);
    glUniform2f(U(pUp, "uTx"), 1.0f / (float)b->mw[i], 1.0f / (float)b->mh[i]); glDrawArrays(GL_TRIANGLES, 0, 3);
  }
  glDisable(GL_BLEND);
  /* 3. samen, op de volle maat van het venster */
  glBindFramebuffer(GL_FRAMEBUFFER, naar); glViewport(0, 0, b->pw, b->ph); glUseProgram(pComp);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, b->st); glUniform1i(U(pComp, "uS"), 0);
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, b->mt[0]); glUniform1i(U(pComp, "uB"), 1);
  fseed = (fseed + 1) % 61; een(pComp, "uGlow", GLOED * 0.85); een(pComp, "uSeed", fseed); een(pComp, "uFade", fade);
  drie(pComp, "uTop", 0.055, 0.055, 0.15); drie(pComp, "uBot", 0.008, 0.010, 0.028);
  glDrawArrays(GL_TRIANGLES, 0, 3); glActiveTexture(GL_TEXTURE0);
}

/* ---------- vensters en OpenGL ---------- */
static HINSTANCE prog_h; static HWND ouder, hulp; static HDC hulpdc; static HGLRC rc;
static PFNWGLSWAPINTERVALEXTPROC wissel;
static int klaar, voorbeeld, opnieuw, gl, muisOK; static POINT muis; static double t0, wanneer;
static double nu(void)   /* seconden */
{
  static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t); return (double)t.QuadPart / (double)f.QuadPart;
}
/* Een verslagje van de laatste keer, in de tijdelijke map. Het staat onder Instellingen, zodat ook van een afstand te zien
 * is wat er op een computer gebeurt. */
static WCHAR kaart[200] = L"geen OpenGL", schermen[200], oorzaak[60] = L"nog bezig of afgebroken";
static int nTekeningen, nMelding, nHerbouw, tekenduur, stand;
static void verslag(void)
{
  if (voorbeeld) return;
  WCHAR p[MAX_PATH + 20], t[800]; DWORD n = GetTempPathW(MAX_PATH, p); if (!n) return;
  lstrcatW(p, L"Abyssus.txt");
  n = (DWORD)wsprintfW(t, L"\xFEFF%s\r\nschermen: %s\r\nscherpte %d%% (%d ms), %d beelden in %d s\r\nmeldingen over het scherm: %d, vensters vernieuwd: %d\r\ngestopt door: %s",
    kaart, schermen, stand, tekenduur, nTekeningen, (int)(nu() - t0), nMelding, nHerbouw, oorzaak);
  const HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return;
  WriteFile(f, t, n * 2, &n, NULL); CloseHandle(f);
}
static void leesVerslag(WCHAR *t, int max)
{
  WCHAR p[MAX_PATH + 20]; DWORD n = GetTempPathW(MAX_PATH, p); *t = 0; if (!n) return;
  lstrcatW(p, L"Abyssus.txt");
  const HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return;
  if (ReadFile(f, t, (DWORD)(max - 1) * 2, &n, NULL)) { t[n / 2] = 0; if (*t == 0xFEFF) *t = ' '; }
  CloseHandle(f);
}
static LONG WINAPI vastgelopen(EXCEPTION_POINTERS *e)
{
  wsprintfW(oorzaak, L"een fout, %08lX op %lX", e->ExceptionRecord->ExceptionCode, (ULONG)((ULONG_PTR)e->ExceptionRecord->ExceptionAddress - (ULONG_PTR)GetModuleHandleW(NULL)));
  verslag(); return EXCEPTION_EXECUTE_HANDLER;
}
static FARPROC user32(const char *nm) { return GetProcAddress(GetModuleHandleW(L"user32.dll"), nm); }
static int formaat(HDC dc)
{
  static const PIXELFORMATDESCRIPTOR p = { .nSize = sizeof p, .nVersion = 1, .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
    .iPixelType = PFD_TYPE_RGBA, .cColorBits = 24, .cAlphaBits = 0 };
  const int f = ChoosePixelFormat(dc, &p); return f && SetPixelFormat(dc, f, &p);
}
/* OpenGL 3.3 op een onzichtbaar hulpvenster; de echte vensters gebruiken daarna dezelfde context */
static int glStart(void)
{
  hulp = CreateWindowExW(0, L"AbyssusHulp", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, prog_h, NULL);
  hulpdc = GetDC(hulp); if (!formaat(hulpdc)) return 0;
  HGLRC oud = wglCreateContext(hulpdc); if (!oud || !wglMakeCurrent(hulpdc, oud)) return 0;
  PFNWGLCREATECONTEXTATTRIBSARBPROC maak = (PFNWGLCREATECONTEXTATTRIBSARBPROC)(void *)wglGetProcAddress("wglCreateContextAttribsARB");
  wissel = (PFNWGLSWAPINTERVALEXTPROC)(void *)wglGetProcAddress("wglSwapIntervalEXT");
  if (!maak) return 0;
  const int a[] = { WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3, WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0 };
  rc = maak(hulpdc, NULL, a); if (!rc || !wglMakeCurrent(hulpdc, rc)) return 0;
  wglDeleteContext(oud);
#define F(t, n) if (!(n = (t)(void *)wglGetProcAddress(#n))) return 0;
  GLLIJST(F)
#undef F
  return teken_init();
}
static void stop(const WCHAR *waardoor) { if (!voorbeeld && !klaar) { klaar = 1; lstrcpynW(oorzaak, waardoor, 60); } }
static LRESULT CALLBACK venster(HWND w, UINT m, WPARAM a, LPARAM b)
{
  if (!voorbeeld) switch (m) {
    case WM_MOUSEMOVE: {   /* de eerste seconde, en een tikje tegen de tafel, tellen niet */
      POINT p; GetCursorPos(&p);
      if (!muisOK || nu() - t0 < 1) { muis = p; muisOK = 1; } else if (labs(p.x - muis.x) > 10 || labs(p.y - muis.y) > 10) stop(L"de muis");
      break; }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: stop(L"een klik"); break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: stop(L"een toets"); break;
    case WM_ACTIVATEAPP: if (!a && nu() - t0 > 2) stop(L"een ander programma"); break;   /* niet door geharrewar bij het starten */
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    case WM_SYSCOMMAND: if ((a & 0xFFF0) == SC_SCREENSAVE || (a & 0xFFF0) == SC_CLOSE) return 0; break;
    case WM_DISPLAYCHANGE: opnieuw = 1; wanneer = nu() + 1; nMelding++; break;   /* misschien een scherm erbij, eraf of gedraaid */
  }
  if (m == WM_ERASEBKGND && gl && GetWindowLongW(w, GWL_STYLE) & WS_CHILD) return 1;
  if (m == WM_CLOSE) { if (!klaar) lstrcpyW(oorzaak, L"Windows"); klaar = 1; return 0; }
  return DefWindowProcW(w, m, a, b);
}
static double schaalVan(HWND w)
{
  UINT (WINAPI *dpi)(HWND) = (UINT (WINAPI *)(HWND))(void *)user32("GetDpiForWindow"); const UINT d = dpi ? dpi(w) : 0;
  return d >= 48 ? d / 96.0 : 1;
}
/* Over elk scherm komt een gewoon zwart venster, met daarin het venster waarin getekend wordt, één rij beeldpunten
 * korter. Een OpenGL-venster dat het scherm precies vult, tonen sommige drivers buiten Windows om, en dan flitst het
 * bureaublad erdoorheen. */
static void maakVenster(int x, int y, int w, int h)
{
  if (nBeeld >= MAXBEELD || w < 1 || h < 1) return;
  Beeld *b = &beeld[nBeeld]; memset(b, 0, sizeof *b); HWND in = ouder;
  if (!ouder) {
    b->achter = in = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"Abyssus", L"Abyssus", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, x, y, w, h, NULL, NULL, prog_h, NULL);
    if (!in) return;
    x = y = 0; if (h > 1) h--;
  }
  b->venster = CreateWindowExW(0, L"Abyssus", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, x, y, w, h, in, NULL, prog_h, NULL);
  if (!b->venster) { if (b->achter) DestroyWindow(b->achter); return; }
  b->dc = GetDC(b->venster); b->pw = w; b->ph = h; b->schaal = schaalVan(b->venster); b->yaw = nBeeld * 1.1; nBeeld++;
  UpdateWindow(in); UpdateWindow(b->venster);
}
static void sluit(Beeld *b) { ruimOp(b); DestroyWindow(b->achter ? b->achter : b->venster); }
static RECT scherm[MAXBEELD]; static int nScherm;
static BOOL CALLBACK perScherm(HMONITOR s, HDC dc, LPRECT r, LPARAM p)
{
  (void)s; (void)dc; (void)p; for (int i = 0; i < nScherm; i++) if (EqualRect(&scherm[i], r)) return TRUE;   /* een gespiegeld scherm telt niet mee */
  if (nScherm < MAXBEELD) scherm[nScherm++] = *r;
  return TRUE;
}
static int zoekSchermen(void)   /* geeft aan of er iets veranderd is */
{
  RECT oud[MAXBEELD]; const int n = nScherm; memcpy(oud, scherm, sizeof oud); nScherm = 0;
#ifdef PROEF
  static int keer; const RECT t[3] = { { 0, 0, 800, 912 }, { 800, 200, 1368, 600 }, { 800, 100, 1368, 700 } };
  if (getenv("TWEE")) { nScherm = 2; scherm[0] = t[0]; scherm[1] = t[getenv("WISSEL") ? 1 + keer++ % 2 : 1]; }
  else
#endif
  EnumDisplayMonitors(NULL, NULL, perScherm, 0);
  return n != nScherm || memcmp(oud, scherm, (size_t)n * sizeof *oud);
}
static void maakVensters(void)
{
  if (ouder) { RECT r; GetClientRect(ouder, &r); maakVenster(0, 0, r.right, r.bottom); return; }
  *schermen = 0;
  for (int i = 0; i < nScherm; i++) {
    const RECT *r = &scherm[i]; maakVenster(r->left, r->top, r->right - r->left, r->bottom - r->top);
    if (nBeeld && i < 4) wsprintfW(schermen + lstrlenW(schermen), L"%s%dx%d (%d%%)", i ? L", " : L"", r->right - r->left, r->bottom - r->top, (int)(beeld[nBeeld - 1].schaal * 100 + .5));
  }
  if (nBeeld) { SetForegroundWindow(beeld[0].achter); SetFocus(beeld[0].achter); }
}
static void gelijkLopen(int aan)   /* wachten op het scherm; bij meer schermen alleen op het eerste */
{
  if (wissel) for (int i = 0; i < nBeeld; i++) if (beeld[i].st && wglMakeCurrent(beeld[i].dc, rc)) wissel(aan && !i);
}
static int koppel(void)   /* de vensters aan OpenGL */
{
  for (int i = 0; i < nBeeld; i++) {
    Beeld *b = &beeld[i]; if (!formaat(b->dc) || !wglMakeCurrent(b->dc, rc)) { if (i) continue; return 0; }   /* een tweede scherm dat niet meedoet, blijft zwart */
    b->focus = cam.dist; maat(b);
  }
  gelijkLopen(1); return nBeeld > 0;
}

/* ---------- regie: overzicht, een poosje meereizen met een vorm, en af en toe een nieuwe wereld ---------- */
#define WERELD 240              /* seconden per wereld */
static int volgt, pal; static double shotT = 26, wereldT = WERELD, d1, tijd, ruim;
static void begin(void)
{
  LARGE_INTEGER q; QueryPerformanceCounter(&q); kans = (uint32_t)q.QuadPart ^ (uint32_t)GetTickCount64() * 2654435761u ^ GetCurrentProcessId() << 16;
  RM = R0 * rN / 0.12; genSeed(rand32()); scatter(rand32());
  for (int i = 0; i < NMOTE; i++) { MX[i] = (float)(toeval() * L); MY[i] = (float)(toeval() * L); MZ[i] = (float)(toeval() * L); }
  palet(0); memcpy(kleur, doelkleur, sizeof kleur);
  const double v = nBeeld ? sqrt(0.75 * beeld[0].ph / beeld[0].pw) : 1; ruim = 1.05 * L * klem(v, 1, 1.5) * (voorbeeld ? 0.6 : 1);   /* een stap naar achteren op een hoog scherm, dichterbij in het voorbeeldje */
  cam.yaw = toeval() * PI2; cam.pitch = 0.3; cam.dist = d1 = 1.25 * ruim;
}
static void regie(double dt)
{
  tijd += dt; wereldT -= dt; shotT -= dt;
  if (wereldT <= 0) {   /* nieuwe regels: de vormen lossen op en er groeien andere */
    wereldT = WERELD; genSeed(rand32()); pal = (pal + 1 + (int)(toeval() * 4)) % 5; palet(pal);
    folN = 0; volgt = 0; shotT = 30;
  }
  if (volgt && !folN) shotT = 0;
  if (shotT <= 0) {
    if (volgt) { folN = 0; volgt = 0; shotT = 18 + 14 * toeval(); }
    else if (follow(0.6 * cam.dist * tan(FOV2) * (beeld[0].pw < beeld[0].ph ? (double)beeld[0].pw / beeld[0].ph : 1))) { volgt = 1; shotT = 35 + 25 * toeval(); }
    else shotT = 5;
  }
  if (folN) body(fol, folN, folW);
  const double doel = volgt ? klem(7 * Brad, 0.36 * L, 0.8 * L) : ruim * (0.76 + 0.14 * cos(tijd * PI2 / 71)), k = 1 - exp(-dt / 2.6);
  d1 += (doel - d1) * k; cam.dist += (d1 - cam.dist) * k;
  cam.yaw += 0.07 * dt; if (cam.yaw > PI2) cam.yaw -= PI2;
  cam.pitch = 0.3 + 0.26 * sin(tijd * PI2 / 113);
  for (int i = 0; i < 3 * (MAXK + 1); i++) kleur[i] += (float)((doelkleur[i] - kleur[i]) * (1 - exp(-dt / 2)));
}
/* Van dichtbij helt het beeld over naar de vorm, en het objectief stelt erop scherp. */
static void updateView(double dt)
{
  const double t = dt < 0.05 ? dt : 0.05, k = 1 - exp(-t / 0.3), kf = 1 - exp(-t / 0.25);
  double gx = 0, gy = 0, gz = 0, px = 0, py = 0, pz = 0;
  if (folN) {
    px = wr(Bx - cam.tx); py = wr(By - cam.ty); pz = wr(Bz - cam.tz);
    const double d = sqrt(px * px + py * py + pz * pz), a = 0.22 * cam.dist; if (d > a) { const double s = 1 - a / d; gx = px * s; gy = py * s; gz = pz * s; }
  }
  for (int i = 0; i < nBeeld; i++) {
    Beeld *b = &beeld[i]; camBasis(b);
    double f = folN ? (px - cam.lx - b->ox) * b->fx + (py - cam.ly - b->oy) * b->fy + (pz - cam.lz - b->oz) * b->fz : cam.dist;
    if (f < 20) f = 20;
    b->focus += (f - b->focus) * kf;
  }
  cam.lx += (gx - cam.lx) * k; cam.ly += (gy - cam.ly) * k; cam.lz += (gz - cam.lz) * k;
  cam.vx = cam.tx + cam.lx; cam.vy = cam.ty + cam.ly; cam.vz = cam.tz + cam.lz;
}

/* ---------- automatische kwaliteit: de regels van Abyssus, maar na elke stap tien minuten rust, zodat het
 * beeld niet steeds even hapert ---------- */
static struct { double ft, cpu, skip, f0, nietHoger, nietLager; int frames, good, van; } kw = { .skip = 2, .van = -1 };
static void zetNiveau(int l)
{
  niveau = l; for (int i = 0; i < nBeeld; i++) if (beeld[i].st) maat(&beeld[i]);
  kw.skip = 2; kw.ft = kw.cpu = 0; kw.frames = 0;
}
static int naastNiveau(int richting)   /* de volgende stand die echt iets uitmaakt */
{
  const double e = effDPR(&beeld[0], niveau);
  for (int l = niveau + richting; l >= 0 && l < NQL; l += richting) if ((effDPR(&beeld[0], l) - e) * richting < -1e-6) return l;
  return -1;
}
static void kwaliteit(double t, double ft, double cpu)   /* seconden: nu, sinds het vorige beeld, en daarvan het rekenwerk */
{
  if (!(ft > 0) || ft > 1) return;
  if (kw.skip > 0) { kw.skip -= ft; return; }
  kw.ft += ft; kw.cpu += cpu; kw.frames++; if (kw.ft < 1.5) return;
  const double f = kw.frames / kw.ft, deel = kw.cpu / kw.ft; int l; kw.ft = kw.cpu = 0; kw.frames = 0;
  if (kw.van >= 0) {   /* het eerste oordeel na een stap omlaag: hielp het niet, dan lag het niet aan het tekenen */
    l = kw.van; kw.van = -1; if (f < 1.12 * kw.f0) { kw.nietLager = t + 600; zetNiveau(l); return; }
  }
  if (f < 48) {
    kw.good = 0;
    if (deel < 0.6 && t > kw.nietLager && (l = naastNiveau(1)) >= 0) { kw.van = niveau; kw.f0 = f; kw.nietHoger = t + 600; zetNiveau(l); }
  } else if (f > 57) {
    if (++kw.good >= 4 && t > kw.nietHoger && (l = naastNiveau(-1)) >= 0) { kw.good = 0; zetNiveau(l); }
  } else kw.good = 0;
}

/* ---------- de lus ---------- */
static void tekenAlles(double fade)
{
  for (int i = 0; i < nBeeld; i++) if (beeld[i].st && wglMakeCurrent(beeld[i].dc, rc)) { teken(&beeld[i], 0, fade); SwapBuffers(beeld[i].dc); }
  nTekeningen++; stand = (int)(100 * effDPR(&beeld[0], niveau) / effDPR(&beeld[0], 0) + .5);
}
static double tekentijd(void)
{
  double k = 1; for (int i = 0; i < 3; i++) { const double t = nu(); tekenAlles(0); glFinish(); if (nu() - t < k) k = nu() - t; }
  return k;
}
static void proefmeting(void)   /* achter het zwarte begin: meteen een stand kiezen die dit apparaat aankan */
{
  updateView(0); gelijkLopen(0);
  for (const double t = nu(); nu() - t < 0.4;) tekentijd();   /* de grafische kaart eerst op gang laten komen */
  double t; int l; while ((t = tekentijd()) > 0.011 && (l = naastNiveau(1)) >= 0) zetNiveau(l);
  tekenduur = (int)(t * 1000 + .5); nTekeningen = 0; gelijkLopen(1);
}
static void draai(void)
{
  double vorig = nu(), acc = 0; const double start = vorig; MSG m; int voor = 0;
  while (!klaar) {
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) klaar = 1; TranslateMessage(&m); DispatchMessageW(&m); }
    if (klaar || (ouder && !IsWindow(ouder))) break;
    if (!ouder && !voor && nu() - t0 > 2) { voor = 1; if (GetForegroundWindow() != beeld[0].achter) SetForegroundWindow(beeld[0].achter); }   /* voor het toetsenbord */
    if (opnieuw && nu() > wanneer) {   /* Windows meldt ook een andere verversing of kleurinstelling: alleen iets doen als de schermen echt anders zijn */
      opnieuw = 0;
      if (zoekSchermen()) {
        Beeld oud[MAXBEELD]; const int n = nBeeld; memcpy(oud, beeld, sizeof oud);
        muisOK = 0; wglMakeCurrent(hulpdc, rc); nHerbouw++;
        nBeeld = 0; maakVensters();   /* eerst de nieuwe, dan pas de oude weg: zo blijft hij op de voorgrond */
        for (int i = 0; i < n; i++) sluit(&oud[i]);
        if (!nBeeld) { opnieuw = 1; wanneer = 0; nScherm = 0; Sleep(500); continue; }   /* even geen enkel scherm */
        if (!koppel()) break;
        vorig = nu(); verslag();
      }
    }
    const double t = nu(), ft = t - vorig, dt = klem(ft, 0, 0.1); vorig = t;
    acc += dt; int s = (int)floor(acc * SPS + 0.3); if (s > 2) s = 2;   /* 60 stappen per seconde, hoe snel het scherm ook is */
    for (int i = 0; i < s; i++) step();
    acc -= (double)s / SPS; if (acc > 2.0 / SPS || acc < -0.5 / SPS) acc = 0;
    regie(dt); updateView(dt);
    const double cpu = nu() - t, f = klem((t - start) / 2.5, 0, 1); tekenAlles(f * f * (3 - 2 * f));
    kwaliteit(t, ft, cpu);
    while (nu() - t < 0.004) Sleep(1);   /* staat het scherm uit, dan wacht niets: niet voor niets hard werken */
  }
}
/* Zonder bruikbare OpenGL (bijvoorbeeld via Extern bureaublad): zwart, met een zinnetje dat steeds ergens anders staat. */
static void zonderGL(void)
{
  double volgende = 0; MSG m;
  while (!klaar && !(ouder && !IsWindow(ouder))) {
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) klaar = 1; TranslateMessage(&m); DispatchMessageW(&m); }
    if (nu() > volgende) {
      volgende = nu() + 8;
      for (int i = 0; i < nBeeld; i++) {
        RECT r = { 0, 0, beeld[i].pw, beeld[i].ph }; SIZE z; HDC d = beeld[i].dc; FillRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
        const WCHAR *zin = voorbeeld ? L"geen OpenGL 3.3" : L"Abyssus heeft een grafische kaart met OpenGL 3.3 nodig."; const int n = (int)wcslen(zin);
        SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(110, 110, 140)); GetTextExtentPoint32W(d, zin, n, &z);
        TextOutW(d, (int)(toeval() * klem(r.right - z.cx, 0, 1e5)), (int)(toeval() * klem(r.bottom - z.cy, 0, 1e5)), zin, n);
      }
    }
    Sleep(50);
  }
}
#ifdef PROEF   /* alleen in de testbouw: /t zaad soep stappen breed hoog yaw pitch dist bestand, of /f toeval breed hoog seconden tussenpoos naam */
#include <stdio.h>
static int film(const char *regel)   /* de regie op een klok die 60 beelden per seconde aangeeft: zo is een hele cyclus snel te bekijken */
{
  unsigned z; int w, h, sec; double stap; char naam[200], uit[260];
  if (sscanf(regel, " /f %u %d %d %d %lf %199s", &z, &w, &h, &sec, &stap, naam) != 6) return 2;
  WNDCLASSW k = { .style = CS_OWNDC, .lpfnWndProc = DefWindowProcW, .hInstance = prog_h, .lpszClassName = L"AbyssusHulp" }; RegisterClassW(&k);
  if (!glStart()) return 3;
  Beeld *b = beeld; b->pw = w; b->ph = h; b->schaal = 1; nBeeld = 1; begin(); kans = z; genSeed(rand32()); scatter(rand32()); cam.yaw = 0.65; b->focus = cam.dist; maat(b);
  GLuint t, f; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
  unsigned char *p = malloc((size_t)w * h * 4); double volgende = stap; int nr = 0; snprintf(uit, sizeof uit, "%s.txt", naam); FILE *log = fopen(uit, "w");
  for (int i = 1; i <= sec * 60; i++) {
    step(); regie(1 / 60.0); updateView(1 / 60.0);
    if (i / 60.0 + 1e-9 < volgende) continue;
    volgende += stap; teken(b, f, 1); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p);
    snprintf(uit, sizeof uit, "%s_%03d.raw", naam, nr++); FILE *u = fopen(uit, "wb"); if (!u) return 4;
    fwrite(p, 4, (size_t)w * h, u); fclose(u);
    if (log) { fprintf(log, "%d s volgt %d n %d straal %.0f dist %.0f focus %.0f pitch %.2f palet %d\n", i / 60, volgt, folN, Brad, cam.dist, b->focus, cam.pitch, pal); fflush(log); }
  }
  if (log) fclose(log);
  return 0;
}
static int proef(const char *regel)
{
  unsigned z, r; int n, w, h; double yw, pt, ds; char naam[260];
  if (sscanf(regel, " /t %u %u %d %d %d %lf %lf %lf %259s", &z, &r, &n, &w, &h, &yw, &pt, &ds, naam) != 9) return 2;
  WNDCLASSW k = { .style = CS_OWNDC, .lpfnWndProc = DefWindowProcW, .hInstance = prog_h, .lpszClassName = L"AbyssusHulp" }; RegisterClassW(&k);
  if (!glStart()) return 3;
  RM = R0 * rN / 0.12; genSeed(z); scatter(r); uint32_t q = 4242; zacht = 0;   /* precies zoals abyssus.html */
  for (int i = 0; i < NMOTE; i++) { MX[i] = (float)(mulberry32(&q) * L); MY[i] = (float)(mulberry32(&q) * L); MZ[i] = (float)(mulberry32(&q) * L); }
  for (int i = 0; i < n; i++) step();
  palet(0); memcpy(kleur, doelkleur, sizeof kleur); cam.yaw = yw; cam.pitch = pt; cam.dist = ds; cam.vx = cam.tx; cam.vy = cam.ty; cam.vz = cam.tz;
  Beeld *b = beeld; b->pw = w; b->ph = h; b->schaal = 1; b->focus = ds; nBeeld = 1; maat(b); camBasis(b);
  GLuint t, f; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
  glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
  teken(b, f, 1); unsigned char *p = malloc((size_t)w * h * 4); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p);
  FILE *u = fopen(naam, "wb"); if (!u) return 4;
  fwrite(p, 4, (size_t)w * h, u); fclose(u); return glGetError() ? 5 : 0;
}
#endif
/* ---------- hoe Windows een schermbeveiliging start: /s, /p <venster>, /c of /c:<venster> ----------
 * De opdracht staat altijd achteraan, dus hij wordt van achteren gelezen. Ervoor staat het pad van het bestand, vaak
 * zonder aanhalingstekens; de regel die WinMain krijgt, breekt daarin af bij een letter als de o met puntjes. */
static WCHAR opdracht(HWND *bij)
{
  const WCHAR *r = GetCommandLineW(); int e = (int)wcslen(r); *bij = NULL;
  while (e && (r[e - 1] == ' ' || r[e - 1] == '"')) e--;
  int i = e; while (i && r[i - 1] >= '0' && r[i - 1] <= '9') i--;
  if (i < e) *bij = (HWND)(UINT_PTR)_wcstoui64(r + i, NULL, 10);
  while (i && (r[i - 1] == ' ' || r[i - 1] == ':')) i--;
  if (i < 2 || (r[i - 2] != '/' && r[i - 2] != '-') || (i > 2 && r[i - 3] != ' ' && r[i - 3] != '"')) return 'c';   /* geen opdracht */
  return r[i - 1] | 32;
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE hp, LPSTR regel, int toon)
{
  (void)hp; (void)regel; (void)toon; prog_h = h; HWND bij; const WCHAR wat = opdracht(&bij);
#ifdef PROEF
  if ((regel = strstr(GetCommandLineA(), " /t "))) return proef(regel);
  if ((regel = strstr(GetCommandLineA(), " /f "))) return film(regel);
#endif
  if (wat != 's' && wat != 'p') {
    WCHAR t[1500], v[900]; leesVerslag(v, 900);
    lstrcpyW(t, L"Abyssus 1.0.2 heeft geen instellingen.\n\nDe camera cirkelt om de diepte en reist af en toe een poosje mee met een vorm. "
      L"Om de vier minuten krijgt de wereld nieuwe regels.\n\nBeweeg de muis, klik of druk op een toets om te stoppen.");
    if (*v) { lstrcatW(t, L"\n\nDe laatste keer:\n"); lstrcatW(t, v + (*v == ' ')); }
    MessageBoxW(IsWindow(bij) ? bij : NULL, t, L"Abyssus", MB_OK | MB_ICONINFORMATION);
    return 0;
  }
  if (wat == 'p') {
    if (!IsWindow(bij)) return 0;
    ouder = bij; voorbeeld = 1;   /* het voorbeeldje neemt de schaalinstelling van het venster van Windows over */
    HANDLE (WINAPI *van)(HWND) = (HANDLE (WINAPI *)(HWND))(void *)user32("GetWindowDpiAwarenessContext");
    HANDLE (WINAPI *zet)(HANDLE) = (HANDLE (WINAPI *)(HANDLE))(void *)user32("SetThreadDpiAwarenessContext");
    if (van && zet) zet(van(ouder));
  }
  WNDCLASSW k = { .style = CS_OWNDC, .lpfnWndProc = venster, .hInstance = h, .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH), .lpszClassName = L"Abyssus" };
  RegisterClassW(&k); k.lpfnWndProc = DefWindowProcW; k.lpszClassName = L"AbyssusHulp"; RegisterClassW(&k);
  SetUnhandledExceptionFilter(vastgelopen);
  t0 = nu(); if (!voorbeeld) ShowCursor(FALSE);
  zoekSchermen(); maakVensters(); begin();
  gl = nBeeld && glStart() && koppel();
  if (gl) { wsprintfW(kaart, L"%.90hs, OpenGL %.50hs", glGetString(GL_RENDERER), glGetString(GL_VERSION)); proefmeting(); }
  verslag();
  if (gl) { draai(); wglMakeCurrent(NULL, NULL); wglDeleteContext(rc); }
  else zonderGL();
  verslag(); if (!voorbeeld) ShowCursor(TRUE);
  return 0;
}
