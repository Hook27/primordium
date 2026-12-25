/*
 * Primordium: deeltjesleven in het platte vlak, op een wereld zo groot als het scherm die aan de randen doorloopt.
 * De functies heten zoals in ../primordium.html en rekenen in dezelfde volgorde.
 */
#include "gemeen.h"
#include "vlak.h"
#define N 700
#define CELLEN_MAX 1024
static const double RN = 0.105, FORCE = 11, FHL = 0.04, BETA = 0.3, DT = 0.02, FADE = 0.16;
static double W, H, rMax;
static float x[N], y[N], vx[N], vy[N], mat[K * K];
static uint8_t typ[N];
static int nxt[N], head[CELLEN_MAX], evc;
static double wereldT, zoom = 1;
static float kleur[3 * K], doelkleur[3 * K];

static void spawn(void)
{
  for (int i = 0; i < N; i++) { x[i] = (float)(toeval() * W); y[i] = (float)(toeval() * H); vx[i] = vy[i] = 0; typ[i] = (uint8_t)(toeval() * K); }
}
static void step(void)
{
  const double ff = pow(0.5, DT / FHL), rM = rMax, r2 = rM * rM;
  int cols = (int)floor(W / rM), rows = (int)floor(H / rM);
  while (cols * rows > CELLEN_MAX) { if (cols > rows) cols--; else rows--; }   /* alleen op een extreem lang scherm */
  const double cw = W / cols, ch = H / rows;
  for (int c = 0; c < cols * rows; c++) head[c] = -1;
  for (int i = 0; i < N; i++) {
    int cx = (int)(x[i] / cw); if (cx >= cols) cx = cols - 1; else if (cx < 0) cx = 0;
    int cy = (int)(y[i] / ch); if (cy >= rows) cy = rows - 1; else if (cy < 0) cy = 0;
    const int c = cy * cols + cx; nxt[i] = head[c]; head[c] = i;
  }
  const double fpf = rM * FORCE, ib = 1 / (1 - BETA);
  for (int i = 0; i < N; i++) {
    double fx = 0, fy = 0; const double xi = x[i], yi = y[i]; const float *rij = mat + typ[i] * K;
    int cx = (int)(xi / cw); if (cx >= cols) cx = cols - 1; else if (cx < 0) cx = 0;
    int cy = (int)(yi / ch); if (cy >= rows) cy = rows - 1; else if (cy < 0) cy = 0;
    for (int oy = -1; oy <= 1; oy++) {
      const int ccy = (cy + oy + rows) % rows;
      for (int ox = -1; ox <= 1; ox++)
        for (int j = head[ccy * cols + (cx + ox + cols) % cols]; j != -1; j = nxt[j]) {
          if (j == i) continue;
          double dx = x[j] - xi, dy = y[j] - yi;
          if (dx > W * .5) dx -= W; else if (dx < -W * .5) dx += W;
          if (dy > H * .5) dy -= H; else if (dy < -H * .5) dy += H;
          const double d2 = dx * dx + dy * dy;
          if (d2 > 0 && d2 < r2) {
            const double d = sqrt(d2), rr = d / rM;
            const double f = rr < BETA ? rr / BETA - 1 : rij[typ[j]] * (1 - fabs(2 * rr - 1 - BETA) * ib);
            const double id = f / d; fx += dx * id; fy += dy * id;
          }
        }
    }
    fx *= fpf; fy *= fpf;
    vx[i] = (float)(vx[i] * ff + fx * DT); vy[i] = (float)(vy[i] * ff + fy * DT);
  }
  for (int i = 0; i < N; i++) {
    x[i] = (float)(x[i] + vx[i] * DT); y[i] = (float)(y[i] + vy[i] * DT);
    if (x[i] < 0) x[i] = (float)(x[i] + W); else if (x[i] >= W) x[i] = (float)(x[i] - W);
    if (y[i] < 0) y[i] = (float)(y[i] + H); else if (y[i] >= H) y[i] = (float)(y[i] - H);
  }
}
static void stap(void) { step(); if (keuze.evolve && ++evc > 80) { evc = 0; muteer(mat, 0.07, toeval); } }

/* De wereld is zo groot als het grootste scherm; op een kleiner scherm zie je er een deel van. */
static void begin(void)
{
  W = H = 1;
  for (int i = 0; i < nBeeld; i++) { W = fmax(W, floor(beeld[i].pw / beeld[i].schaal + .5)); H = fmax(H, floor(beeld[i].ph / beeld[i].schaal + .5)); }
  rMax = RN * fmin(W, H); regels(mat); spawn(); wereldT = WERELD;
  volgendPalet(1, doelkleur); memcpy(kleur, doelkleur, sizeof kleur);
}
/* een vaste preset komt tot rust; een schermbeveiliging niet: even opschudden, dan vormt alles zich opnieuw */
static void schud(void) { for (int i = 0; i < N; i++) { vx[i] += (float)((toeval() * 2 - 1) * 15 * rMax); vy[i] += (float)((toeval() * 2 - 1) * 15 * rMax); } }
static void kijk(double dt)
{
  if ((wereldT -= dt) <= 0) { wereldT = WERELD; if (keuze.preset == WILD) regels(mat); else schud(); volgendPalet(1, doelkleur); }
  zoom = pow(3, keuze.zoom / 100.0);
  for (int i = 0; i < 3 * K; i++) kleur[i] += (float)((doelkleur[i] - kleur[i]) * (1 - exp(-dt / 2)));
}
#ifndef KAAL
static void teken(int i, GLuint naar, double licht, int s)
{
  static float stip[N][3]; const Beeld *b = &beeld[i]; const double q = zoom * b->DPR, mx = b->W * .5, my = b->H * .5, cx = W * (i & 1 ? 0 : .5), cy = H * .5; int m = 0;
  if (s) for (int p = 0; p < N; p++) {
    double dx = x[p] - cx, dy = y[p] - cy;
    if (dx < -W * .5) dx += W; else if (dx >= W * .5) dx -= W;
    stip[m][0] = (float)(mx + dx * q); stip[m][1] = (float)(my + dy * q); stip[m++][2] = typ[p];
  }
  vlak_teken(i, &stip[0][0], m, 2.5 * q, kleur, s, FADE, 0, 0, 0, 1, naar, licht);
}
const Wereld wPrimordium = { L"Primordium", { WILD, SPECTRUM, 0, 0 }, begin, stap, kijk, vlak_klaarzetten, vlak_maat, vlak_ruimOp, teken };
#endif
#ifdef PROEF
void proefPrimordium(int st, uint32_t zaad, uint32_t soep, const double *p)
{
  (void)p; if (st != -1) return;
  W = beeld[0].pw; H = beeld[0].ph; rMax = RN * fmin(W, H); genSeed(mat, zaad); kans = soep; spawn(); palet(SPECTRUM, 1, kleur); zoom = 1;
}
#endif
