/*
 * Navis: Primordium op een wereld die groter is dan het scherm, met een camera die reist. Wat over de verre rand
 * drijft, komt aan de overkant terug als verse soep, altijd buiten beeld. De functies heten zoals in ../navis.html
 * en rekenen in dezelfde volgorde.
 */
#include "gemeen.h"
#include "vlak.h"
#define NMAX 3600
#define CAP 800                 /* grootste vorm die gevolgd kan worden */
#define MINBODY 8
#define CELLEN_MAX 4096
static const double R0 = 80, DENS = 4.4 / (80.0 * 80.0), ZREL = 0.105, ZOUT = 0.62, ZIN = 4;
static const double RN = 0.105, FORCE = 11, FHL = 0.04, BETA = 0.3, DT = 0.02, FADE = 0.16;
static const double CH = 1.0 / SPS, CLIM = 264, CK = 0.45, CK2 = 0.18, CS0 = 0.3, CTA = 0.12, CAD = 0.85;
static double W, H, RM, Lx, Ly, cw, ch;
static int n, cols, rows, head[CELLEN_MAX], nxt[NMAX], cel[NMAX], stamp[NMAX], queue[NMAX], gen, bfsTrunc;
static float x[NMAX], y[NMAX], vx[NMAX], vy[NMAX], aff[NMAX], mat[K * K];
static uint8_t typ[NMAX];
static uint32_t rng = 1; static long stepN;
static int fol[CAP], folTmp[CAP], folN; static float folW[CAP];
static double camX, camY, tX, tY, cvx, cvy, fvx, fvy, driftX, driftY;   /* de camera, zijn volger, en de rustige vaart als er niets te volgen is */
static struct { double x, y, ox, oy; } VW;                              /* wat je ziet: de camera, met een overhelling naar de vorm */
static double zoom = 1, Bx, By, Mx, My;
static float kleur[3 * K], doelkleur[3 * K];

static double rnd(void) { return mulberry32(&rng); }
static double wd(double d, double L) { return d > L * .5 ? d - L : d < -L * .5 ? d + L : d; }   /* de kortste weg, binnen de wereld */
static double wr(double d, double L) { return d - L * floor(d / L + .5); }                      /* hetzelfde voor elke afstand */
static double z0(void) { return ZREL * fmin(W, H) / R0; }

static int cellOf(double v, double L, int c, double w) { const double m = v - L * floor(v / L); const int i = (int)(m / w); return i >= c ? c - 1 : i < 0 ? 0 : i; }
static void fillGrid(void)
{
  for (int c = 0; c < cols * rows; c++) head[c] = -1;
  for (int i = 0; i < n; i++) { const int c = cellOf(y[i], Ly, rows, ch) * cols + cellOf(x[i], Lx, cols, cw); cel[i] = c; nxt[i] = head[c]; head[c] = i; }
}
static void spawnPositions(uint32_t zaad)
{
  rng = zaad; folN = 0;
  for (int i = 0; i < n; i++) {
    x[i] = (float)(camX + (rnd() - .5) * Lx); y[i] = (float)(camY + (rnd() - .5) * Ly); vx[i] = vy[i] = aff[i] = 0; typ[i] = (uint8_t)(rnd() * K);
  }
}
static void resetWorld(uint32_t zaad)
{
  RM = R0 * RN / 0.105; const double zw = z0() * ZOUT; Lx = W / zw + 4 * RM; Ly = H / zw + 4 * RM;
  n = (int)fmin(NMAX, floor(DENS * Lx * Ly / 20 + .5) * 20);
  cols = (int)fmax(3, floor(Lx / RM)); rows = (int)fmax(3, floor(Ly / RM));
  while (cols * rows > CELLEN_MAX) { if (cols > rows) cols--; else rows--; }   /* alleen op een extreem lang scherm */
  cw = Lx / cols; ch = Ly / rows; tX = camX; tY = camY; cvx = cvy = fvx = fvy = 0; VW.ox = VW.oy = 0; stepN = 0;
  spawnPositions(zaad);
}

/* ---------- de krachten: die van Primordium ---------- */
static void forces(void)
{
  const double hx = Lx * .5, hy = Ly * .5, rM = RM, r2 = rM * rM, ib = 1 / (1 - BETA), fpf = rM * FORCE, ff = pow(0.5, DT / FHL);
  fillGrid();
  for (int i = 0; i < n; i++) {
    double fx = 0, fy = 0; const double xi = x[i], yi = y[i]; const float *rij = mat + typ[i] * K; const int c = cel[i], cx = c % cols, cy = (c - cx) / cols;
    for (int oy = -1; oy <= 1; oy++) {
      const int row = (cy + oy + rows) % rows * cols;
      for (int ox = -1; ox <= 1; ox++)
        for (int j = head[row + (cx + ox + cols) % cols]; j != -1; j = nxt[j]) {
          if (j == i) continue;
          double dx = x[j] - xi, dy = y[j] - yi;
          if (dx > hx) dx -= Lx; else if (dx < -hx) dx += Lx;
          if (dy > hy) dy -= Ly; else if (dy < -hy) dy += Ly;
          const double d2 = dx * dx + dy * dy;
          if (d2 > 0 && d2 < r2) {
            const double d = sqrt(d2), rr = d / rM;
            const double f = rr < BETA ? rr / BETA - 1 : rij[typ[j]] * (1 - fabs(2 * rr - 1 - BETA) * ib);
            const double id = f / d; fx += dx * id; fy += dy * id;
          }
        }
    }
    vx[i] = (float)(vx[i] * ff + fx * fpf * DT); vy[i] = (float)(vy[i] * ff + fy * fpf * DT);
  }
}

/* ---------- vormen: deeltjes dichter bij elkaar dan de halve straal ---------- */
static int bfsFrom(int start, int cap, int q0)
{
  const double hx = Lx * .5, hy = Ly * .5, L2 = (0.5 * RM) * (0.5 * RM); int qh = q0, qt = q0; queue[qt++] = start; stamp[start] = gen;
  while (qh < qt) {
    const int i = queue[qh++], c = cel[i], cx = c % cols, cy = (c - cx) / cols; const double xi = x[i], yi = y[i];
    for (int oy = -1; oy <= 1; oy++) {
      const int row = (cy + oy + rows) % rows * cols;
      for (int ox = -1; ox <= 1; ox++)
        for (int j = head[row + (cx + ox + cols) % cols]; j != -1; j = nxt[j]) {
          if (stamp[j] == gen) continue;
          double dx = x[j] - xi, dy = y[j] - yi;
          if (dx > hx) dx -= Lx; else if (dx < -hx) dx += Lx;
          if (dy > hy) dy -= Ly; else if (dy < -hy) dy += Ly;
          if (dx * dx + dy * dy < L2) { stamp[j] = gen; if (qt - q0 < cap) queue[qt++] = j; else bfsTrunc = 1; }
        }
    }
  }
  return qt;
}
static void body(void)
{
  const double rx = x[fol[0]], ry = y[fol[0]]; double sx = 0, sy = 0, sw = 0;
  for (int q = 0; q < folN; q++) { const int i = fol[q]; const double a = folW[q]; sx += wd(x[i] - rx, Lx) * a; sy += wd(y[i] - ry, Ly) * a; sw += a; }
  Bx = rx + sx / sw; By = ry + sy / sw;
}
static void meanV(void)
{
  double a = 0, b = 0, sw = 0;
  for (int q = 0; q < folN; q++) { const int i = fol[q]; const double k = folW[q]; a += vx[i] * k; b += vy[i] * k; sw += k; }
  Mx = a / sw; My = b / sw;
}
/* Vier keer per seconde wordt de vorm opnieuw herkend: van alle klompen waar zijn deeltjes nu bij horen, telt die met de sterkste band. */
static void refollow(void)
{
  const int on = folN; double wt = 0, bSc = 0; int qt = 0, bA = 0, bB = 0, bT = 0, k = 0;
  for (int q = 0; q < on; q++) wt += aff[fol[q]];
  gen++;
  for (int q = 0; q < on; q++) {
    const int s = fol[q]; if (stamp[s] == gen) continue;
    bfsTrunc = 0; const int a = qt; qt = bfsFrom(s, 2 * CAP, a);
    double sc = 0; for (int r = a; r < qt; r++) sc += aff[queue[r]];
    if (sc > bSc) { bSc = sc; bA = a; bB = qt; bT = bfsTrunc; }
  }
  gen++; const int big = bT || bB - bA > CAP;
  if (bSc >= 0.3 * wt && bB - bA >= MINBODY)
    for (int r = bA; r < bB && k < CAP; r++) { const int i = queue[r]; if (big && !(aff[i] > 0)) continue; folTmp[k++] = i; stamp[i] = gen; }
  if (k < MINBODY) { folN = 0; return; }   /* uiteengevallen */
  for (int i = 0; i < n; i++) {
    const double a = aff[i];
    if (stamp[i] == gen) aff[i] = (float)(a > 0 ? fmin(1, a + 0.03) : 0.01);
    else if (a > 0) { const float b = (float)(a * 0.97); aff[i] = b < 0.02 ? 0 : b; }
  }
  for (int q = 0; q < k; q++) { fol[q] = folTmp[q]; folW[q] = aff[folTmp[q]]; }
  folN = k;
}
static int follow(void)   /* de grootste vorm rond het midden van het beeld */
{
  const double R = 0.3 * fmin(W, H) / zoom; int qt = 0, bA = 0, bs = 0; fillGrid(); gen++;
  for (int i = 0; i < n; i++) {
    if (stamp[i] == gen) continue;
    const double dx = wr(x[i] - VW.x, Lx), dy = wr(y[i] - VW.y, Ly); if (dx * dx + dy * dy > R * R) continue;
    const int a = qt; qt = bfsFrom(i, CAP, a); if (qt - a > bs) { bs = qt - a; bA = a; }
  }
  if (bs < MINBODY) return 0;
  memset(aff, 0, sizeof aff); for (int q = 0; q < bs; q++) { fol[q] = queue[bA + q]; folW[q] = 1; aff[fol[q]] = 1; }
  folN = bs; return 1;
}
static void camera(void)
{
  if (!folN) {   /* niets te volgen: rustig verder drijven */
    const double k = exp(-CH / 0.35); cvx = driftX + (cvx - driftX) * k; cvy = driftY + (cvy - driftY) * k;
    camX += cvx * CH; camY += cvy * CH; tX = camX; tY = camY; fvx = cvx; fvy = cvy; return;
  }
  const double CF = 1 - exp(-CH / 0.4), ptx = tX, pty = tY; body(); meanV();
  tX += Mx * DT + wd(Bx - tX, Lx) * 0.05; tY += My * DT + wd(By - tY, Ly) * 0.05;
  fvx += (wd(tX - ptx, Lx) / CH - fvx) * CF; fvy += (wd(tY - pty, Ly) / CH - fvy) * CF;
  const double ex = wd(tX - camX, Lx), ey = wd(tY - camY, Ly), d = sqrt(ex * ex + ey * ey);
  const double r0 = fmin(RM, 0.4 * CLIM), s = klem((d - CS0 * CLIM) / ((1 - CS0) * CLIM), 0, 1);
  const double u = d > r0 ? ((d - r0) / CK + fmax(0, d - CS0 * CLIM) / CK2) / d : 0, ka = 1 - exp(-CH / (CTA * (1 - CAD * s)));
  cvx += (fvx + ex * u - cvx) * ka; cvy += (fvy + ey * u - cvy) * ka; camX += cvx * CH; camY += cvy * CH;
  const double ex2 = wd(tX - camX, Lx), ey2 = wd(tY - camY, Ly), d2 = sqrt(ex2 * ex2 + ey2 * ey2);
  if (d2 > CLIM) { const double f = (d2 - CLIM) / d2; camX += ex2 * f; camY += ey2 * f; }
}
static void renew(void)
{
  if (fabs(camX) > 1e5 || fabs(camY) > 1e5) {   /* getallen klein houden */
    const double sx = Lx * floor(camX / Lx + .5), sy = Ly * floor(camY / Ly + .5); camX -= sx; camY -= sy; tX -= sx; tY -= sy; VW.x -= sx; VW.y -= sy;
    for (int i = 0; i < n; i++) { x[i] = (float)(x[i] - sx); y[i] = (float)(y[i] - sy); }
  }
  for (int i = 0; i < n; i++) {
    const double kx = floor((x[i] - camX) / Lx + .5), ky = floor((y[i] - camY) / Ly + .5);
    if (kx != 0 || ky != 0) { x[i] = (float)(x[i] - kx * Lx); y[i] = (float)(y[i] - ky * Ly); typ[i] = (uint8_t)(rnd() * K); vx[i] = vy[i] = aff[i] = 0; }
  }
}
static void tick(void)
{
  forces();
  for (int i = 0; i < n; i++) { x[i] = (float)(x[i] + vx[i] * DT); y[i] = (float)(y[i] + vy[i] * DT); }
  if (folN && stepN % 15 == 0) refollow();
  camera(); renew();
  if (keuze.evolve && stepN > 0 && stepN % 80 == 0) muteer(mat, 0.07, rnd);
  stepN++;
}

/* ---------- regie: rustig varen, een poosje meereizen met een vorm, en af en toe nieuwe regels ---------- */
static int volgt; static double shotT, wereldT, koers, d1;
static double basis(void) { return z0() * ZOUT * pow(3 / ZOUT, keuze.zoom / 100.0); }   /* hoe ver er is ingezoomd */
static void begin(void)
{
  W = H = 1;
  for (int i = 0; i < nBeeld; i++) { W = fmax(W, floor(beeld[i].pw / beeld[i].schaal + .5)); H = fmax(H, floor(beeld[i].ph / beeld[i].schaal + .5)); }
  camX = camY = VW.x = VW.y = 0; volgt = 0; shotT = 20; wereldT = WERELD; koers = toeval() * PI2;
  regels(mat); resetWorld(rand32()); zoom = d1 = basis(); volgendPalet(1, doelkleur); memcpy(kleur, doelkleur, sizeof kleur);
}
static void updateView(double dt)
{
  const double hw = W / 2 / zoom, hh = H / 2 / zoom; double gx = 0, gy = 0;
  if (folN) {
    body(); const double fx = wd(Bx - camX, Lx), fy = wd(By - camY, Ly), ax = 0.7 * hw, ay = 0.7 * hh, sx = fmax(0, Lx / 2 - hw - RM), sy = fmax(0, Ly / 2 - hh - RM);
    gx = klem(fx > ax ? fx - ax : fx < -ax ? fx + ax : 0, -sx, sx); gy = klem(fy > ay ? fy - ay : fy < -ay ? fy + ay : 0, -sy, sy);
  }
  const double k = 1 - exp(-fmin(0.05, dt) / 0.3); VW.ox += (gx - VW.ox) * k; VW.oy += (gy - VW.oy) * k; VW.x = camX + VW.ox; VW.y = camY + VW.oy;
}
static void schud(void) { for (int i = 0; i < n; i++) { vx[i] += (float)((toeval() * 2 - 1) * 15 * RM); vy[i] += (float)((toeval() * 2 - 1) * 15 * RM); } }   /* een vaste preset komt anders tot rust */
static void kijk(double dt)
{
  shotT -= dt; koers += dt * 0.04; driftX = 24 * cos(koers); driftY = 24 * sin(koers);
  if ((wereldT -= dt) <= 0) {
    wereldT = WERELD; if (keuze.preset == WILD) regels(mat); else schud();
    folN = 0; volgt = 0; shotT = 25; volgendPalet(1, doelkleur);
  }
  if (volgt && !folN) shotT = 0;
  if (shotT <= 0) {
    if (volgt) { folN = 0; volgt = 0; shotT = 14 + 12 * toeval(); }
    else if (follow()) { volgt = 1; shotT = 40 + 25 * toeval(); }
    else shotT = 4;
  }
  const double lo = fmax(W / (Lx - 4 * RM), H / (Ly - 4 * RM)), k = 1 - exp(-dt / 2.6), doel = klem(basis() * (volgt ? 1.35 : 1), lo, z0() * ZIN);
  d1 += (doel - d1) * k; zoom = klem(zoom + (d1 - zoom) * k, lo, z0() * ZIN); updateView(dt);
  for (int i = 0; i < 3 * K; i++) kleur[i] += (float)((doelkleur[i] - kleur[i]) * (1 - exp(-dt / 2)));
}
#ifndef KAAL
static void teken(int i, GLuint naar, double licht, int s)
{
  static float stip[NMAX][3]; static struct { double x, y, z; int W, H; } tc[MAXBEELD];   /* waar de camera stond toen de sporen getekend werden */
  const Beeld *b = &beeld[i]; const double q = zoom * b->DPR, mx = b->W * .5, my = b->H * .5, rad = klem(2.5 * zoom / z0(), 1.3, 7) * b->DPR; int m = 0;
  double ox = 0, oy = 0, sc = 1;
  if (s) {
    if (tc[i].W != b->W || tc[i].H != b->H) { tc[i].x = VW.x; tc[i].y = VW.y; tc[i].z = zoom; tc[i].W = b->W; tc[i].H = b->H; }
    ox = wr(tc[i].x - VW.x, Lx) * q; oy = wr(tc[i].y - VW.y, Ly) * q; sc = zoom / tc[i].z;
    if (fabs(sc - 1) < 1e-9) {   /* een heel aantal beeldpunten, dan blijven de sporen scherp; de rest schuift later mee */
      ox = floor(ox + .5); oy = floor(oy + .5); tc[i].x = VW.x + wr(tc[i].x - ox / q - VW.x, Lx); tc[i].y = VW.y + wr(tc[i].y - oy / q - VW.y, Ly);
    } else { tc[i].x = VW.x; tc[i].y = VW.y; tc[i].z = zoom; }
    for (int p = 0; p < n; p++) {
      const double sx = mx + wd(x[p] - VW.x, Lx) * q, sy = my + wd(y[p] - VW.y, Ly) * q;
      if (sx < -rad || sx > b->W + rad || sy < -rad || sy > b->H + rad) continue;
      stip[m][0] = (float)sx; stip[m][1] = (float)sy; stip[m++][2] = typ[p];
    }
  }
  vlak_teken(i, &stip[0][0], m, rad, kleur, s, FADE, 1 / 255.0, ox, oy, sc, naar, licht);
}
const Wereld wNavis = { L"Navis", { WILD, SPECTRUM, 0, 30 }, begin, tick, kijk, vlak_klaarzetten, vlak_maat, vlak_ruimOp, teken };
#endif
#ifdef PROEF
void proefNavis(int st, uint32_t zaad, uint32_t soep, const double *p)   /* p[0]: bij welke stap het meereizen begint (0: niet) */
{
  if (st == -1) { W = beeld[0].pw; H = beeld[0].ph; camX = camY = driftX = driftY = 0; zoom = z0(); genSeed(mat, zaad); resetWorld(soep); VW.x = camX; VW.y = camY; palet(SPECTRUM, 1, kleur); }
  if (st < 0) return;
  if (st && st == (int)p[0]) follow();
  updateView(1.0 / 60);
}
#endif
