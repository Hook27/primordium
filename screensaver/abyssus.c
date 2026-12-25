/*
 * Abyssus: Primordium in drie dimensies. De functies heten zoals in ../abyssus.html en rekenen in dezelfde volgorde;
 * dezelfde begintoestand geeft exact dezelfde posities. De shaders zijn letterlijk dezelfde.
 */
#include "gemeen.h"
/* ---------- de wereld: een kubus met zijde L die op alle zes de vlakken doorloopt ---------- */
#define N 4600                  /* deeltjes */
#define MAXK 16                 /* kleur 16 is die van de zwevende stofjes */
#define NMOTE 480               /* stofjes: alleen voor het dieptegevoel */
#define CAP 1500                /* grootste vorm die gevolgd kan worden */
#define MINBODY 8               /* kleinste vorm */
#define GMAX 729                /* cellen van het rooster: 9 x 9 x 9 */
static const double L = 880, HL = 440, VIS = 0.475 * 880, FADE0 = 0.34 * 880;
static const double R0 = 91.2, LINKF = 0.42;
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
static uint32_t rng = 1;                  /* de generator van de wereld */
static long stepN;

static int fol[CAP], folTmp[CAP], folN;   /* de gevolgde vorm, als vaste nummers */
static float folW[CAP];
static int bfsTrunc;
static struct {
  double tx, ty, tz, trX, trY, trZ, cvx, cvy, cvz, fvx, fvy, fvz;   /* het midden van de wereld, en de volger */
  double lx, ly, lz, vx, vy, vz;                                    /* overhellen naar de vorm; midden van het beeld */
  double yaw, pitch, dist;
} cam;

static double rnd(void) { return mulberry32(&rng); }
static double wr(double d) { return d - L * floor(d / L + 0.5); }   /* de kortste weg, over de naad heen */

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
  if (keuze.evolve && stepN % 80 == 0) muteer(mat, 0.07, rnd);
}


/* ---------- regie: overzicht, een poosje meereizen met een vorm, en af en toe een nieuwe wereld ---------- */
#define NMIP 6
static struct {
  int nm, mw[NMIP], mh[NMIP]; GLuint st, sf, mt[NMIP], mf[NMIP];   /* de tekendoeken: het beeld, en die van de gloed */
  double F, focus, ox, oy, oz, fx, fy, fz, rx, rz, ux, uy, uz;     /* camera, vooruit, rechts, omhoog */
} A[MAXBEELD];
static const double FOV2 = 26 * 3.141592653589793 / 180;   /* de halve beeldhoek */
static int volgt; static double shotT, wereldT, d1, tijd, hoog;
static float kleur[3 * (MAXK + 1)], doelkleur[3 * (MAXK + 1)];
static void camBasis(int i)
{
  const double w = cam.yaw + i * 1.1, cp = cos(cam.pitch), sp = sin(cam.pitch), cy = cos(w), sy = sin(w);   /* elk volgend scherm kijkt vanaf een andere kant */
  A[i].ox = cp * sy * cam.dist; A[i].oy = sp * cam.dist; A[i].oz = cp * cy * cam.dist;
  A[i].fx = -cp * sy; A[i].fy = -sp; A[i].fz = -cp * cy; A[i].rx = cy; A[i].rz = -sy; A[i].ux = -sy * sp; A[i].uy = cp; A[i].uz = -cy * sp;
}
static double afstand(void) { return 1.05 * L * hoog * pow(0.3 / 1.05, keuze.zoom / 100.0); }   /* van de hele bol tot er middenin */
static void stof(void) { float *o = doelkleur + 3 * MAXK; o[0] = 0.62f; o[1] = 0.68f; o[2] = 0.95f; }
static void begin(void)
{
  RM = R0 * rN / 0.12; regels(mat); scatter(rand32());
  for (int i = 0; i < NMOTE; i++) { MX[i] = (float)(toeval() * L); MY[i] = (float)(toeval() * L); MZ[i] = (float)(toeval() * L); }
  stof(); volgendPalet(0, doelkleur); memcpy(kleur, doelkleur, sizeof kleur);
  hoog = nBeeld ? klem(sqrt(0.75 * beeld[0].ph / beeld[0].pw), 1, 1.5) : 1;   /* een stap naar achteren op een hoog scherm */
  cam.yaw = toeval() * PI2; cam.pitch = 0.3; cam.dist = d1 = 1.3 * afstand(); volgt = 0; shotT = 26; wereldT = WERELD; tijd = 0;
  for (int i = 0; i < MAXBEELD; i++) A[i].focus = cam.dist;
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
    camBasis(i);
    double f = folN ? (px - cam.lx - A[i].ox) * A[i].fx + (py - cam.ly - A[i].oy) * A[i].fy + (pz - cam.lz - A[i].oz) * A[i].fz : cam.dist;
    if (f < 20) f = 20;
    A[i].focus += (f - A[i].focus) * kf;
  }
  cam.lx += (gx - cam.lx) * k; cam.ly += (gy - cam.ly) * k; cam.lz += (gz - cam.lz) * k;
  cam.vx = cam.tx + cam.lx; cam.vy = cam.ty + cam.ly; cam.vz = cam.tz + cam.lz;
}

static void schud(void)   /* een vaste preset komt anders tot rust */
{
  for (int i = 0; i < N; i++) { VX[i] += (float)((toeval() * 2 - 1) * 15 * RM); VY[i] += (float)((toeval() * 2 - 1) * 15 * RM); VZ[i] += (float)((toeval() * 2 - 1) * 15 * RM); }
}
static void kijk(double dt)
{
  tijd += dt; wereldT -= dt; shotT -= dt;
  if (wereldT <= 0) {   /* nieuwe regels: de vormen lossen op en er groeien andere */
    wereldT = WERELD; if (keuze.preset == WILD) regels(mat); else schud();
    folN = 0; volgt = 0; shotT = 30; volgendPalet(0, doelkleur);
  }
  if (volgt && !folN) shotT = 0;
  if (shotT <= 0) {
    if (volgt) { folN = 0; volgt = 0; shotT = 18 + 14 * toeval(); }
    else if (follow(0.6 * cam.dist * tan(FOV2) * (beeld[0].pw < beeld[0].ph ? (double)beeld[0].pw / beeld[0].ph : 1))) { volgt = 1; shotT = 35 + 25 * toeval(); }
    else shotT = 5;
  }
  if (folN) body(fol, folN, folW);
  const double ver = afstand(), doel = volgt ? klem(7 * Brad, 0.33 * L, fmax(0.36 * L, ver)) : ver * (1 + 0.1 * cos(tijd * PI2 / 71)), k = 1 - exp(-dt / 2.6);
  d1 += (doel - d1) * k; cam.dist += (d1 - cam.dist) * k;
  cam.yaw += 0.07 * dt; if (cam.yaw > PI2) cam.yaw -= PI2;
  cam.pitch = 0.3 + 0.26 * sin(tijd * PI2 / 113);
  for (int i = 0; i < 3 * (MAXK + 1); i++) kleur[i] += (float)((doelkleur[i] - kleur[i]) * (1 - exp(-dt / 2)));
  updateView(dt);
}

/* ---------- wat er getekend wordt: elk deeltje in de bol, gesorteerd van ver naar dichtbij ---------- */
#define NINST (N + NMOTE)
static float inst[NINST][8], instS[NINST][8];
static int zacht = 1;   /* deeltjes vlak voor de lens vervagen, anders zweven er van dichtbij reusachtige bollen langs */
static int buildInstances(int i0)
{
  const Beeld *b = &beeld[i0];
  static uint16_t sleutel[NINST]; static int o1[NINST], o2[NINST];
  const double tx = cam.tx, ty = cam.ty, tz = cam.tz, lx = cam.vx - tx, ly = cam.vy - ty, lz = cam.vz - tz;
  const double V2 = VIS * VIS, IW = 1 / (VIS - FADE0), limX = (b->W * 0.5 + 90 * b->DPR) / A[i0].F, limY = (b->H * 0.5 + 90 * b->DPR) / A[i0].F;
  int m = 0;
  for (int i = 0; i < NINST; i++) {
    const int stof = i >= N, q = stof ? i - N : INV[i]; double qx, qy, qz;
    if (stof) { qx = wr(MX[q] - tx); qy = wr(MY[q] - ty); qz = wr(MZ[q] - tz); } else { qx = X[q] - tx; qy = Y[q] - ty; qz = Z[q] - tz; }
    const double d2 = qx * qx + qy * qy + qz * qz; if (d2 >= V2) continue;
    const double px = qx - lx, py = qy - ly, pz = qz - lz, vx = px - A[i0].ox, vy = py - A[i0].oy, vz = pz - A[i0].oz;
    const double z = vx * A[i0].fx + vy * A[i0].fy + vz * A[i0].fz; if (z < 4) continue;
    const double sx = (vx * A[i0].rx + vz * A[i0].rz) / z, sy = (vx * A[i0].ux + vy * A[i0].uy + vz * A[i0].uz) / z;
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
  return m;
}

#ifndef KAAL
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

/* ---------- de tekendoeken ---------- */
static void paar(GLuint *t, GLuint *f, int w, int h)
{
  doek(t, GL_RGBA16F, w, h); glGenFramebuffers(1, f); glBindFramebuffer(GL_FRAMEBUFFER, *f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, *t, 0);
}
static void ruimOp(int i)
{
  if (!A[i].st) return;
  glDeleteTextures(1, &A[i].st); glDeleteFramebuffers(1, &A[i].sf); glDeleteTextures(A[i].nm, A[i].mt); glDeleteFramebuffers(A[i].nm, A[i].mf); A[i].st = 0; A[i].nm = 0;
}
static void maat(int i)
{
  int w = beeld[i].W, h = beeld[i].H; A[i].F = h / 2.0 / tan(FOV2); ruimOp(i); paar(&A[i].st, &A[i].sf, w, h);
  while (A[i].nm < NMIP) {
    const int k = A[i].nm++; w = w > 1 ? w >> 1 : 1; h = h > 1 ? h >> 1 : 1; A[i].mw[k] = w; A[i].mh[k] = h; paar(&A[i].mt[k], &A[i].mf[k], w, h); if (w < 4 && h < 4) break;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/* ---------- tekenen: deeltjes, gloed, en samen over de achtergrond van de diepte ---------- */
static double Lv[3], Hv[3];
static int klaarzetten(void)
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
static void teken(int i0, GLuint naar, double licht, int s)
{
  static int fseed; const Beeld *b = &beeld[i0]; (void)s; camBasis(i0); const int m = buildInstances(i0);
  glBindBuffer(GL_ARRAY_BUFFER, ib); glBufferData(GL_ARRAY_BUFFER, sizeof instS, NULL, GL_STREAM_DRAW);
  if (m) glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(m * sizeof instS[0]), instS);
  /* 1. de deeltjes, van ver naar dichtbij */
  glBindFramebuffer(GL_FRAMEBUFFER, A[i0].sf); glViewport(0, 0, b->W, b->H);
  glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glUseProgram(pP);
  drie(pP, "uCam", A[i0].ox, A[i0].oy, A[i0].oz); drie(pP, "uRt", A[i0].rx, 0, A[i0].rz); drie(pP, "uUp", A[i0].ux, A[i0].uy, A[i0].uz); drie(pP, "uFw", A[i0].fx, A[i0].fy, A[i0].fz);
  glUniform3fv(U(pP, "uCols"), MAXK + 1, kleur); glUniform2f(U(pP, "uHalf"), b->W / 2.0f, b->H / 2.0f);
  een(pP, "uF", A[i0].F); een(pP, "uRad", 3.8); een(pP, "uFocus", A[i0].focus); een(pP, "uAper", DOF * 45); een(pP, "uMaxCoc", 46 * b->DPR);
  een(pP, "uStreak", DT * STREEP * 9); een(pP, "uFogK", MIST * 2.6 / 760); een(pP, "uFogZ", cam.dist > 0.4 * L ? cam.dist - 0.4 * L : 0); een(pP, "uNear", 4);
  drie(pP, "uLight", Lv[0], Lv[1], Lv[2]); drie(pP, "uHv", Hv[0], Hv[1], Hv[2]); drie(pP, "uFogC", 0.10, 0.12, 0.30);
  glBindVertexArray(vao); if (m) glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, m);
  glBindVertexArray(vaoQ);
  /* 2. de gloed: in steeds kleinere doeken omlaag, en opgeteld weer omhoog */
  glDisable(GL_BLEND); glUseProgram(pDown); glUniform1i(U(pDown, "uT"), 0); glActiveTexture(GL_TEXTURE0);
  for (int i = 0; i < A[i0].nm; i++) {
    glBindFramebuffer(GL_FRAMEBUFFER, A[i0].mf[i]); glViewport(0, 0, A[i0].mw[i], A[i0].mh[i]); glBindTexture(GL_TEXTURE_2D, i ? A[i0].mt[i - 1] : A[i0].st);
    glUniform2f(U(pDown, "uTx"), 1.0f / (float)(i ? A[i0].mw[i - 1] : b->W), 1.0f / (float)(i ? A[i0].mh[i - 1] : b->H)); een(pDown, "uTh", i ? 0 : 0.3);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }
  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glUseProgram(pUp); glUniform1i(U(pUp, "uT"), 0);
  for (int i = A[i0].nm - 1; i > 0; i--) {
    glBindFramebuffer(GL_FRAMEBUFFER, A[i0].mf[i - 1]); glViewport(0, 0, A[i0].mw[i - 1], A[i0].mh[i - 1]); glBindTexture(GL_TEXTURE_2D, A[i0].mt[i]);
    glUniform2f(U(pUp, "uTx"), 1.0f / (float)A[i0].mw[i], 1.0f / (float)A[i0].mh[i]); glDrawArrays(GL_TRIANGLES, 0, 3);
  }
  glDisable(GL_BLEND);
  /* 3. samen, op de volle maat van het venster */
  glBindFramebuffer(GL_FRAMEBUFFER, naar); glViewport(0, 0, b->pw, b->ph); glUseProgram(pComp);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, A[i0].st); glUniform1i(U(pComp, "uS"), 0);
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, A[i0].mt[0]); glUniform1i(U(pComp, "uB"), 1);
  fseed = (fseed + 1) % 61; een(pComp, "uGlow", GLOED * 0.85); een(pComp, "uSeed", fseed); een(pComp, "uFade", licht);
  drie(pComp, "uTop", 0.055, 0.055, 0.15); drie(pComp, "uBot", 0.008, 0.010, 0.028);
  glDrawArrays(GL_TRIANGLES, 0, 3); glActiveTexture(GL_TEXTURE0);
}

const Wereld wAbyssus = { L"Abyssus", { WILD, WISSELEND, 0, 60 }, begin, step, kijk, klaarzetten, maat, ruimOp, teken };
#endif
#ifdef PROEF
void proefAbyssus(int st, uint32_t zaad, uint32_t soep, const double *p)   /* p: yaw, pitch en afstand van de camera aan het eind */
{
  uint32_t q = 4242;
  if (st == -1) {
    RM = R0 * rN / 0.12; genSeed(mat, zaad); scatter(soep); zacht = 0; stof(); palet(SPECTRUM, 0, doelkleur); memcpy(kleur, doelkleur, sizeof kleur);
    for (int i = 0; i < NMOTE; i++) { MX[i] = (float)(mulberry32(&q) * L); MY[i] = (float)(mulberry32(&q) * L); MZ[i] = (float)(mulberry32(&q) * L); }
  }
  if (st == -2) { cam.yaw = p[0]; cam.pitch = p[1]; cam.dist = A[0].focus = p[2]; cam.vx = cam.tx; cam.vy = cam.ty; cam.vz = cam.tz; }
}
#endif
