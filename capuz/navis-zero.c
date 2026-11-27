/*
 * Navis Zero — een eenvoudige Navis voor de CaPuZ (M5Stack CardputerZero).
 *
 * Navis (../navis.html) in het klein: deeltjesleven met de krachtwet van Primordium op een wereld
 * zonder randen, altijd gecentreerd op de camera. Wat over de verre rand drijft komt aan de andere
 * kant terug als verse oersoep, buiten beeld. Volg een vorm, sleep hem, voer hem en neem hem mee naar
 * een nieuwe wereld. Eén C-bestand, geen externe bibliotheken: tekent zelf op /dev/fb0 (320x170,
 * RGB565) en leest zelf het toetsenbord (evdev).
 *
 * Bouwen:   gcc -O2 -o navis-zero navis-zero.c -lm
 * Draaien:  ./navis-zero                       scherm + toetsenbord
 *           ./navis-zero --bench 1800          zonder scherm: snelheid en een functietest
 *           ./navis-zero --shot 900 beeld.raw  zonder scherm: één beeld (RGB565) na 900 stappen
 *           --seed <getal>                     vaste regels en soep (herhaalbaar)
 *
 * Bewust weggelaten t.o.v. Navis: terugspoelen, spookbeelden, levensverhaal, portret, geluid,
 * eigen natuurwetten per soort, schuifjes en matrix-editor.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <ctype.h>
#include <errno.h>
#include <dirent.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <linux/input.h>

/* ---------- instellingen (de waarden van Navis, de zoom aangepast aan het kleine scherm) ---------- */
#define SW 320
#define SH 170
#define KLOC 6                  /* soorten van de wereld zelf */
#define MAXG 6                  /* gastsoorten na een reis */
#define MAXK (KLOC + MAXG)
#define R0 80.0f                /* interactiestraal in wereldeenheden */
#define FORCE 11.0f
#define FHL 0.04f               /* halfwaardetijd van de snelheid (glijden) */
#define BETA 0.3f               /* kern: daarbinnen altijd afstoten */
#define DT 0.02f
#define FADE 0.16f              /* sporen: elk beeld verdwijnt 16% van het vorige */
#define DENS (4.4f / (R0 * R0)) /* dichtheid van Primordium: ~4,4 deeltjes per straal^2 */
#define ZREL 0.18f              /* standaardzoom: straal = 18% van de korte schermzijde */
#define ZOUT 0.7f               /* verste zoom, relatief */
#define ZIN 3.0f                /* dichtste zoom, relatief */
#define CAP 800                 /* grootste vorm die gevolgd wordt */
#define MINBODY 8               /* kleinste vorm */
#define SPS 60                  /* stappen per seconde */
#define MAXFORMS 96
#define W_NEW 0.01f
#define W_GROW 0.03f
#define W_FADE 0.97f
static const float LINK2 = (0.5f * R0) * (0.5f * R0); /* vormen: dichter dan een halve straal */

/* ---------- wereld ---------- */
static int n, gk, voyages = 1;
static float Lx, Ly;
static float *X, *Y, *VX, *VY, *AFF;
static uint8_t *TYP;
static int *HEAD, *NXT, *CEL, *STAMP, *QUEUE;
static int cols, rows, gen;
static float cw, chh;
static float mat[MAXK * MAXK];
static float hue[MAXK];
static uint8_t COL[MAXK][3];
static uint32_t rng, seed, entropy;
static float camX, camY, cvx, cvy, tX, tY, fvx, fvy;
static int fol[CAP], folTmp[CAP], folN;
static float folW[CAP];
static long step, folStart;
static float zoom, z0;
static int up, down, left, right, paused;

static inline int nk(void) { return KLOC + gk; }
static inline float wd(float d, float L) { return d > L * .5f ? d - L : d < -L * .5f ? d + L : d; }

/* mulberry32, net als in Navis */
static double mb32(uint32_t *s)
{
    uint32_t a = (*s += 0x6D2B79F5u);
    uint32_t t = (a ^ (a >> 15)) * (1u | a);
    t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
    return (double)(t ^ (t >> 14)) / 4294967296.0;
}
static float rnd(void) { return (float)mb32(&rng); }
static uint32_t newSeed(void) { return (uint32_t)(mb32(&entropy) * 4294967296.0); }

/* ---------- kleuren ---------- */
static void hsl(float h, float s, float l, uint8_t *o)
{
    float c = (1 - fabsf(2 * l - 1)) * s, hp = fmodf(h, 1.0f) * 6, x = c * (1 - fabsf(fmodf(hp, 2) - 1));
    float r = 0, g = 0, b = 0;
    switch ((int)hp % 6) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
    }
    float m = l - c / 2;
    o[0] = (uint8_t)lroundf((r + m) * 255); o[1] = (uint8_t)lroundf((g + m) * 255); o[2] = (uint8_t)lroundf((b + m) * 255);
}
static void buildColors(void) { for (int t = 0; t < nk(); t++) hsl(hue[t], 0.95f, 0.60f, COL[t]); }
static void homeHues(void) { for (int i = 0; i < KLOC; i++) hue[i] = (float)i / KLOC; }

/* ---------- ruimtelijk raster (cellen zo breed als de straal) ---------- */
static inline int cellOf(float v, float L, int c, float w)
{
    float m = v - L * floorf(v / L);
    int i = (int)(m / w);
    return i >= c ? c - 1 : i < 0 ? 0 : i;
}
static void fillGrid(void)
{
    for (int c = 0; c < cols * rows; c++) HEAD[c] = -1;
    for (int i = 0; i < n; i++) {
        int c = cellOf(Y[i], Ly, rows, chh) * cols + cellOf(X[i], Lx, cols, cw);
        CEL[i] = c; NXT[i] = HEAD[c]; HEAD[c] = i;
    }
}

/* ---------- regels ---------- */
static void genSeed(uint32_t s)   /* alleen het eigen blok van de wereld, net als Navis */
{
    seed = s; uint32_t r = s ? s : 1;
    for (int i = 0; i < KLOC; i++)
        for (int j = 0; j < KLOC; j++) mat[i * MAXK + j] = (float)(mb32(&r) * 2 - 1);
}
static void spawn(void)            /* verse soep rond de camera, gasten verdwijnen */
{
    gk = 0; folN = 0; homeHues(); buildColors();
    for (int i = 0; i < n; i++) {
        X[i] = camX + (rnd() - .5f) * Lx; Y[i] = camY + (rnd() - .5f) * Ly;
        VX[i] = VY[i] = 0; TYP[i] = (uint8_t)(rnd() * KLOC); AFF[i] = 0;
    }
}

/* ---------- simulatie: de stap van Primordium op een torus rond de camera ---------- */
static void forces(void)
{
    const float hx = Lx * .5f, hy = Ly * .5f, r2 = R0 * R0, ib = 1 / (1 - BETA);
    const float fpf = R0 * FORCE, ff = powf(0.5f, DT / FHL);
    fillGrid();
    for (int i = 0; i < n; i++) {
        float fx = 0, fy = 0;
        const float xi = X[i], yi = Y[i];
        const float *mrow = mat + TYP[i] * MAXK;
        const int c = CEL[i], cx = c % cols, cy = c / cols;
        for (int oy = -1; oy <= 1; oy++) {
            const int row = ((cy + oy + rows) % rows) * cols;
            for (int ox = -1; ox <= 1; ox++) {
                for (int j = HEAD[row + (cx + ox + cols) % cols]; j != -1; j = NXT[j]) {
                    if (j == i) continue;
                    float dx = X[j] - xi, dy = Y[j] - yi;
                    if (dx > hx) dx -= Lx; else if (dx < -hx) dx += Lx;
                    if (dy > hy) dy -= Ly; else if (dy < -hy) dy += Ly;
                    const float d2 = dx * dx + dy * dy;
                    if (d2 > 0 && d2 < r2) {
                        const float d = sqrtf(d2), rr = d / R0;
                        const float f = rr < BETA ? rr / BETA - 1 : mrow[TYP[j]] * (1 - fabsf(2 * rr - 1 - BETA) * ib);
                        const float id = f / d;
                        fx += dx * id; fy += dy * id;
                    }
                }
            }
        }
        VX[i] = VX[i] * ff + fx * fpf * DT;
        VY[i] = VY[i] * ff + fy * fpf * DT;
    }
}

/* zwaartepunt (minimum-beeld rond het eerste lid) en gemiddelde snelheid, eventueel gewogen */
static void centroid(const int *list, int cnt, const float *w, float *bx, float *by)
{
    const float rx = X[list[0]], ry = Y[list[0]];
    float sx = 0, sy = 0, sw = 0;
    for (int q = 0; q < cnt; q++) {
        const int i = list[q]; const float a = w ? w[q] : 1;
        sx += wd(X[i] - rx, Lx) * a; sy += wd(Y[i] - ry, Ly) * a; sw += a;
    }
    *bx = rx + sx / sw; *by = ry + sy / sw;
}
static void meanV(const int *list, int cnt, const float *w, float *mx, float *my)
{
    float a = 0, b = 0, sw = 0;
    for (int q = 0; q < cnt; q++) { const int i = list[q]; const float k = w ? w[q] : 1; a += VX[i] * k; b += VY[i] * k; sw += k; }
    *mx = a / sw; *my = b / sw;
}
/* dezelfde snelheidsverandering voor elk lid: de vorm beweegt als geheel */
static void push(const int *list, int cnt, float ux, float uy, float gain)
{
    float mx, my; meanV(list, cnt, NULL, &mx, &my);
    const float ax = (ux - mx) * gain, ay = (uy - my) * gain;
    for (int q = 0; q < cnt; q++) { VX[list[q]] += ax; VY[list[q]] += ay; }
}
static float formRadius(float bx, float by)
{
    float m = 0;
    for (int q = 0; q < folN; q++) { const float d = hypotf(wd(X[fol[q]] - bx, Lx), wd(Y[fol[q]] - by, Ly)); if (d > m) m = d; }
    return fminf(m, 3 * R0);
}

/* de camera glijdt achter een gevolgde vorm aan (de afstemming van Navis) */
static void camera(void)
{
    const float CH = 1.0f / SPS, CF = 1 - expf(-CH / 0.4f), CK = 0.45f, CK2 = 0.18f, CS0 = 0.3f, CTA = 0.12f, CAD = 0.85f;
    const float CLIM = 0.42f * fminf(SW, SH) / zoom;   /* verder dan dit mag de vorm niet van het midden */
    if (!folN) {   /* niets te volgen: schuiven met de pijltjes, anders uitglijden */
        const float k = expf(-CH / 0.35f), spd = 0.6f * SW / zoom;
        const float px = (float)(right - left), py = (float)(down - up);
        if (px || py) { cvx += (px * spd - cvx) * (1 - k); cvy += (py * spd - cvy) * (1 - k); }
        else { cvx *= k; cvy *= k; }
        camX += cvx * CH; camY += cvy * CH; tX = camX; tY = camY; fvx = cvx; fvy = cvy;
        return;
    }
    float bx, by, mx, my;
    centroid(fol, folN, folW, &bx, &by); meanV(fol, folN, folW, &mx, &my);
    const float ptx = tX, pty = tY;
    tX += mx * DT + wd(bx - tX, Lx) * 0.05f; tY += my * DT + wd(by - tY, Ly) * 0.05f;
    fvx += (wd(tX - ptx, Lx) / CH - fvx) * CF; fvy += (wd(tY - pty, Ly) / CH - fvy) * CF;
    const float ex = wd(tX - camX, Lx), ey = wd(tY - camY, Ly), d = hypotf(ex, ey);
    const float r0 = fminf(R0, 0.4f * CLIM);
    float s = (d - CS0 * CLIM) / ((1 - CS0) * CLIM); s = s < 0 ? 0 : s > 1 ? 1 : s;
    const float u = d > r0 ? ((d - r0) / CK + fmaxf(0, d - CS0 * CLIM) / CK2) / d : 0;
    const float ka = 1 - expf(-CH / (CTA * (1 - CAD * s)));
    cvx += (fvx + ex * u - cvx) * ka; cvy += (fvy + ey * u - cvy) * ka;
    camX += cvx * CH; camY += cvy * CH;
    const float ex2 = wd(tX - camX, Lx), ey2 = wd(tY - camY, Ly), d2 = hypotf(ex2, ey2);
    if (d2 > CLIM) { const float f = (d2 - CLIM) / d2; camX += ex2 * f; camY += ey2 * f; }
}

/* wat over de verre rand drijft, komt aan de andere kant terug als verse soep (een eigen soort, in rust) */
static void renew(void)
{
    if (fabsf(camX) > 1e5f || fabsf(camY) > 1e5f) {   /* coördinaten klein houden */
        const float sx = Lx * roundf(camX / Lx), sy = Ly * roundf(camY / Ly);
        camX -= sx; camY -= sy; tX -= sx; tY -= sy;
        for (int i = 0; i < n; i++) { X[i] -= sx; Y[i] -= sy; }
    }
    for (int i = 0; i < n; i++) {
        const float kx = floorf((X[i] - camX) / Lx + .5f), ky = floorf((Y[i] - camY) / Ly + .5f);
        if (kx != 0 || ky != 0) {
            X[i] -= kx * Lx; Y[i] -= ky * Ly;
            TYP[i] = (uint8_t)(rnd() * KLOC); VX[i] = VY[i] = 0; AFF[i] = 0;
        }
    }
}

/* ---------- vormen: verbonden deeltjes ---------- */
static int bfs(int start, int cap, int q0, int *trunc)
{
    const float hx = Lx * .5f, hy = Ly * .5f;
    int qh = q0, qt = q0;
    QUEUE[qt++] = start; STAMP[start] = gen;
    while (qh < qt) {
        const int i = QUEUE[qh++], c = CEL[i], cx = c % cols, cy = c / cols;
        const float xi = X[i], yi = Y[i];
        for (int oy = -1; oy <= 1; oy++) {
            const int row = ((cy + oy + rows) % rows) * cols;
            for (int ox = -1; ox <= 1; ox++) {
                for (int j = HEAD[row + (cx + ox + cols) % cols]; j != -1; j = NXT[j]) {
                    if (STAMP[j] == gen) continue;
                    float dx = X[j] - xi, dy = Y[j] - yi;
                    if (dx > hx) dx -= Lx; else if (dx < -hx) dx += Lx;
                    if (dy > hy) dy -= Ly; else if (dy < -hy) dy += Ly;
                    if (dx * dx + dy * dy < LINK2) {
                        STAMP[j] = gen;
                        if (qt - q0 < cap) QUEUE[qt++] = j; else *trunc = 1;
                    }
                }
            }
        }
    }
    return qt;
}

static void follow(const int *list, int cnt)   /* een vorm kiezen: zijn eigen deeltjes hebben band 1 */
{
    if (cnt > CAP) cnt = CAP;
    for (int i = 0; i < n; i++) AFF[i] = 0;
    for (int q = 0; q < cnt; q++) { fol[q] = list[q]; folW[q] = 1; AFF[list[q]] = 1; }
    folN = cnt; folStart = step;
    float bx, by; centroid(fol, folN, NULL, &bx, &by);
    tX = bx; tY = by; fvx = cvx; fvy = cvy;
}

static char toastBuf[64];
static double toastUntil, nowSec;
static void toast(const char *s) { snprintf(toastBuf, sizeof toastBuf, "%s", s); toastUntil = nowSec + 2.2; }

/* Vier keer per seconde opnieuw herkennen: van alle clusters waar de leden nu in zitten, die met de
 * sterkste band aan de vorm. Een nieuwkomer begint met band 0,01 en groeit in ~8 s naar 1; wie
 * weggaat, verliest langzaam zijn band. Zo blijft een vorm die langs een grotere strijkt zichzelf. */
static void refollow(void)
{
    float wt = 0;
    for (int q = 0; q < folN; q++) wt += AFF[fol[q]];
    gen++;
    int qt = 0, bA = 0, bB = 0, bT = 0; float bSc = 0;
    for (int q = 0; q < folN; q++) {
        const int s = fol[q];
        if (STAMP[s] == gen) continue;
        int tr = 0; const int a = qt;
        qt = bfs(s, 2 * CAP, a, &tr);
        float sc = 0; for (int r = a; r < qt; r++) sc += AFF[QUEUE[r]];
        if (sc > bSc) { bSc = sc; bA = a; bB = qt; bT = tr; }
    }
    int k = 0; gen++;
    const int big = bT || bB - bA > CAP;
    if (bSc >= 0.3f * wt && bB - bA >= MINBODY) {
        for (int r = bA; r < bB && k < CAP; r++) {
            const int i = QUEUE[r];
            if (big && !(AFF[i] > 0)) continue;   /* opgeslokt door een te grote massa: alleen de eigen deeltjes */
            folTmp[k++] = i; STAMP[i] = gen;
        }
    }
    if (k < MINBODY) { folN = 0; toast("VORM OPGELOST"); return; }
    for (int i = 0; i < n; i++) {
        if (STAMP[i] == gen) AFF[i] = AFF[i] > 0 ? fminf(1, AFF[i] + W_GROW) : W_NEW;
        else if (AFF[i] > 0) { AFF[i] *= W_FADE; if (AFF[i] < 0.02f) AFF[i] = 0; }
    }
    for (int q = 0; q < k; q++) { fol[q] = folTmp[q]; folW[q] = AFF[folTmp[q]]; }
    folN = k;
}

/* alle vormen in beeld, met grootte en afstand tot het midden */
typedef struct { int a, b; float x, y, d; } Form;
static Form forms[MAXFORMS];
static int nForms;
static void findForms(void)
{
    fillGrid(); gen++;
    int qt = 0; nForms = 0;
    const float vw = SW / zoom * .5f, vh = SH / zoom * .5f;
    for (int i = 0; i < n && nForms < MAXFORMS; i++) {
        if (STAMP[i] == gen) continue;
        const float dx = wd(X[i] - camX, Lx), dy = wd(Y[i] - camY, Ly);
        if (fabsf(dx) > vw || fabsf(dy) > vh) continue;
        int tr = 0; const int a = qt;
        qt = bfs(i, CAP, a, &tr);
        if (qt - a >= MINBODY) {
            Form *f = &forms[nForms++];
            f->a = a; f->b = qt;
            centroid(QUEUE + a, qt - a, NULL, &f->x, &f->y);
            f->d = hypotf(wd(f->x - camX, Lx), wd(f->y - camY, Ly));
        } else qt = a;   /* te klein: plek in de rij teruggeven */
    }
}
static int bySize(const void *a, const void *b) { return (((const Form *)b)->b - ((const Form *)b)->a) - (((const Form *)a)->b - ((const Form *)a)->a); }

static void pickNearest(void)
{
    findForms();
    if (!nForms) { toast("GEEN VORM IN BEELD"); return; }
    int best = 0;
    for (int f = 1; f < nForms; f++) if (forms[f].d < forms[best].d) best = f;
    follow(QUEUE + forms[best].a, forms[best].b - forms[best].a);
    toast("VOLGEN");
}
static void pickNext(void)   /* TAB: de volgende vorm in grootte, na de huidige */
{
    findForms();
    if (!nForms) { toast("GEEN VORM IN BEELD"); return; }
    qsort(forms, nForms, sizeof(Form), bySize);
    int cur = -1;
    if (folN) {   /* de huidige vorm = het cluster met de meeste van zijn eigen deeltjes */
        int bestHits = 0;
        for (int f = 0; f < nForms; f++) {
            int hits = 0;
            for (int r = forms[f].a; r < forms[f].b; r++) if (AFF[QUEUE[r]] >= 0.5f) hits++;
            if (hits > bestHits) { bestHits = hits; cur = f; }
        }
    }
    const int f = (cur + 1) % nForms;
    follow(QUEUE + forms[f].a, forms[f].b - forms[f].a);
    toast("VOLGENDE VORM");
}

/* G: voer — deeltjes ver buiten beeld worden gehaald en in een ring rond de vorm gezet */
static void feed(void)
{
    if (!folN) { toast("EERST EEN VORM VOLGEN (ENTER)"); return; }
    float bx, by, mx, my;
    centroid(fol, folN, folW, &bx, &by); meanV(fol, folN, folW, &mx, &my);
    const float r = formRadius(bx, by) + 0.6f * R0;
    const float vw = SW / zoom * .5f + R0, vh = SH / zoom * .5f + R0;
    int got = 0; const int start = (int)(rnd() * n);
    for (int t = 0; t < n && got < 20; t++) {
        const int i = (start + t) % n;
        if (AFF[i] > 0) continue;
        if (fabsf(wd(X[i] - camX, Lx)) <= vw && fabsf(wd(Y[i] - camY, Ly)) <= vh) continue;
        const float a = 6.2831853f * got / 20;
        X[i] = bx + cosf(a) * r; Y[i] = by + sinf(a) * r; VX[i] = mx; VY[i] = my;
        TYP[i] = (uint8_t)(rnd() * KLOC);
        got++;
    }
    char b[32]; snprintf(b, sizeof b, "VOER +%d", got); toast(b);
}

/* T: reis — nieuwe regels en verse soep rond een vrije zone; onder zijn eigen deeltjes houdt de
 * vorm de regels en kleuren van zijn oude wereld. Hoe gasten en bewoners elkaar behandelen wordt
 * nieuw geworpen. */
static void clearTrails(void);
static void travel(void)
{
    if (!folN) { toast("EERST EEN VORM VOLGEN (ENTER)"); return; }
    const int K = nk();
    int cnt[MAXK] = {0}, ord[MAXK], no = 0, map[MAXK];
    for (int q = 0; q < folN; q++) cnt[TYP[fol[q]]]++;
    for (int s = 0; s < K; s++) if (cnt[s]) ord[no++] = s;
    for (int a = 0; a < no; a++)   /* meeste eerst */
        for (int b = a + 1; b < no; b++) if (cnt[ord[b]] > cnt[ord[a]]) { int t = ord[a]; ord[a] = ord[b]; ord[b] = t; }
    const int ng = no < MAXG ? no : MAXG;
    for (int s = 0; s < MAXK; s++) map[s] = KLOC;
    for (int g = 0; g < ng; g++) map[ord[g]] = KLOC + g;   /* zeldzaamste soorten (boven MAXG) gaan op in de grootste */
    float om[MAXK * MAXK], oh[MAXK];
    memcpy(om, mat, sizeof om); memcpy(oh, hue, sizeof oh);
    seed = newSeed(); uint32_t s = seed ? seed : 1;
    for (int i = 0; i < KLOC; i++) for (int j = 0; j < KLOC; j++) mat[i * MAXK + j] = (float)(mb32(&s) * 2 - 1);
    for (int g = 0; g < ng; g++) for (int h = 0; h < ng; h++) mat[(KLOC + g) * MAXK + KLOC + h] = om[ord[g] * MAXK + ord[h]];
    for (int g = 0; g < ng; g++) for (int j = 0; j < KLOC; j++) {   /* de ontmoeting */
        mat[(KLOC + g) * MAXK + j] = (float)(mb32(&s) * 2 - 1);
        mat[j * MAXK + KLOC + g] = (float)(mb32(&s) * 2 - 1);
    }
    for (int g = 0; g < ng; g++) hue[KLOC + g] = oh[ord[g]];
    for (int i = 0; i < KLOC; i++) hue[i] = fmodf(hue[KLOC] + (i + 0.5f) / KLOC, 1.0f);   /* bewoners: kleuren ertussen */
    gk = ng; buildColors();
    float bx, by; centroid(fol, folN, folW, &bx, &by);
    const float clear = formRadius(bx, by) + 2 * R0;
    gen++;
    for (int q = 0; q < folN; q++) STAMP[fol[q]] = gen;
    for (int i = 0; i < n; i++) {
        if (STAMP[i] == gen) { TYP[i] = (uint8_t)map[TYP[i]]; continue; }
        float x, y; int tries = 0;
        do { x = camX + (rnd() - .5f) * Lx; y = camY + (rnd() - .5f) * Ly; }
        while (hypotf(wd(x - bx, Lx), wd(y - by, Ly)) < clear && ++tries < 50);
        X[i] = x; Y[i] = y; VX[i] = VY[i] = 0; TYP[i] = (uint8_t)(rnd() * KLOC); AFF[i] = 0;
    }
    voyages++; clearTrails();
    char b[32]; snprintf(b, sizeof b, "REIS NAAR WERELD %d", voyages); toast(b);
}

static void tick(void)
{
    forces();
    if (folN && (up | down | left | right)) {   /* slepen met de pijltjes */
        float px = (float)(right - left), py = (float)(down - up), l = hypotf(px, py), v = 3 / DT;
        push(fol, folN, px / l * v, py / l * v, 0.3f);
    }
    for (int i = 0; i < n; i++) { X[i] += VX[i] * DT; Y[i] += VY[i] * DT; }
    if (folN && step % 15 == 0) refollow();
    camera();
    renew();
    step++;
}

/* ---------- tekenen ---------- */
#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
static const uint8_t BG[3] = {5, 6, 10};          /* #05060a, de achtergrond van Navis */
static uint8_t acc[SH][SW][3];                    /* sporen */
static uint16_t out[SH * SW];

static void clearTrails(void)
{
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) { acc[y][x][0] = BG[0]; acc[y][x][1] = BG[1]; acc[y][x][2] = BG[2]; }
}

/* 5x7-letters, alleen hoofdletters, cijfers en wat tekens (vaste breedte: 6 px per teken) */
static const struct { char c; const char *r[7]; } GLYPHS[] = {
    {' ', {".....", ".....", ".....", ".....", ".....", ".....", "....."}},
    {'0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
    {'1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
    {'3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
    {'4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
    {'5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
    {'6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
    {'7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
    {'8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
    {'9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
    {'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
    {'C', {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."}},
    {'D', {"###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."}},
    {'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
    {'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
    {'G', {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".####"}},
    {'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
    {'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
    {'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
    {'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
    {'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
    {'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
    {'N', {"#...#", "#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#"}},
    {'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
    {'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
    {'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
    {'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
    {'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
    {'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
    {'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
    {'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."}},
    {'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
    {'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
    {'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
    {'.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
    {':', {".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."}},
    {'/', {".....", "....#", "...#.", "..#..", ".#...", "#....", "....."}},
    {'-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
    {'+', {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."}},
    {'%', {"##...", "##..#", "...#.", "..#..", ".#...", "#..##", "...##"}},
    {'(', {"...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."}},
    {')', {".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."}},
    {',', {".....", ".....", ".....", ".....", ".##..", "..#..", ".#..."}},
    {'=', {".....", ".....", "#####", ".....", "#####", ".....", "....."}},
    {'?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
    {'!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
    {'<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
    {'>', {".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."}},
};
static uint8_t FONT[128][7];
static void fontInit(void)
{
    for (size_t g = 0; g < sizeof GLYPHS / sizeof GLYPHS[0]; g++)
        for (int r = 0; r < 7; r++) {
            uint8_t bits = 0;
            for (int c = 0; c < 5; c++) if (GLYPHS[g].r[r][c] == '#') bits |= (uint8_t)(1 << (4 - c));
            FONT[(int)GLYPHS[g].c][r] = bits;
        }
}
static inline void put(int x, int y, uint16_t c) { if (x >= 0 && x < SW && y >= 0 && y < SH) out[y * SW + x] = c; }
static int text(int x, int y, const char *s, uint16_t c)
{
    for (; *s; s++, x += 6) {
        const int ch = toupper((unsigned char)*s);
        if (ch < 0 || ch >= 128) continue;
        for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (FONT[ch][r] & (1 << (4 - k))) put(x + k, y + r, c);
    }
    return x;
}
static void shade(int x, int y, int w, int h)   /* donkere ondergrond voor tekst (kwart helderheid) */
{
    for (int yy = y; yy < y + h; yy++) for (int xx = x; xx < x + w; xx++)
        if (xx >= 0 && xx < SW && yy >= 0 && yy < SH) { uint16_t p = out[yy * SW + xx]; out[yy * SW + xx] = (uint16_t)((p >> 2) & 0x39E7); }
}

static int showHelp = 1;
static double helpUntil;
static double fpsShown;

static void render(void)
{
    /* sporen laten vervagen */
    const int fk = (int)((1 - FADE) * 256);
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++)
        for (int c = 0; c < 3; c++) acc[y][x][c] = (uint8_t)(BG[c] + (((acc[y][x][c] - BG[c]) * fk) >> 8));
    /* deeltjes */
    int ps = 1 + (int)(zoom / z0 * 1.2f); if (ps > 6) ps = 6;
    const int h0 = ps / 2;
    for (int i = 0; i < n; i++) {
        const int sx = (int)lroundf(wd(X[i] - camX, Lx) * zoom + SW / 2.0f) - h0;
        const int sy = (int)lroundf(wd(Y[i] - camY, Ly) * zoom + SH / 2.0f) - h0;
        if (sx + ps < 0 || sy + ps < 0 || sx >= SW || sy >= SH) continue;
        const uint8_t *cl = COL[TYP[i]];
        for (int yy = sy; yy < sy + ps; yy++) if (yy >= 0 && yy < SH)
            for (int xx = sx; xx < sx + ps; xx++) if (xx >= 0 && xx < SW) { acc[yy][xx][0] = cl[0]; acc[yy][xx][1] = cl[1]; acc[yy][xx][2] = cl[2]; }
    }
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) out[y * SW + x] = RGB565(acc[y][x][0], acc[y][x][1], acc[y][x][2]);

    const uint16_t T1 = RGB565(200, 206, 216), T2 = RGB565(120, 128, 142), BR = RGB565(210, 215, 225);
    /* hoekhaken om de gevolgde vorm */
    if (folN) {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int q = 0; q < folN; q++) {
            if (folW[q] < 0.3f) continue;
            const float sx = wd(X[fol[q]] - camX, Lx) * zoom + SW / 2.0f, sy = wd(Y[fol[q]] - camY, Ly) * zoom + SH / 2.0f;
            x0 = fminf(x0, sx); x1 = fmaxf(x1, sx); y0 = fminf(y0, sy); y1 = fmaxf(y1, sy);
        }
        if (x1 >= x0) {
            const int a = (int)x0 - 4, b = (int)y0 - 4, c = (int)x1 + 4, d = (int)y1 + 4, L = 5;
            for (int t = 0; t < L; t++) {
                put(a + t, b, BR); put(a, b + t, BR); put(c - t, b, BR); put(c, b + t, BR);
                put(a + t, d, BR); put(a, d - t, BR); put(c - t, d, BR); put(c, d - t, BR);
            }
        }
    }
    char b[80];
    /* onderregel: vorm, leeftijd, wereld */
    if (folN) {
        const long s = (step - folStart) / SPS;
        snprintf(b, sizeof b, "VORM %3d  %ld:%02ld", folN, s / 60, s % 60);
        shade(0, SH - 10, (int)strlen(b) * 6 + 4, 10); text(2, SH - 9, b, T1);
    }
    snprintf(b, sizeof b, "WERELD %d%s", voyages, gk ? "  +GASTEN" : "");
    { const int w = (int)strlen(b) * 6 + 4; shade(SW - w, SH - 10, w, 10); text(SW - w + 2, SH - 9, b, T2); }
    if (paused) { shade(0, 0, 40, 10); text(2, 1, "PAUZE", T1); }
    /* melding */
    if (nowSec < toastUntil) {
        const int w = (int)strlen(toastBuf) * 6 + 6, x = (SW - w) / 2;
        shade(x, 2, w, 11); text(x + 3, 4, toastBuf, T1);
    }
    /* hulp */
    if (showHelp && (helpUntil == 0 || nowSec < helpUntil)) {
        static const char *H[] = {
            "NAVIS ZERO",
            "ENTER   VOLG VORM / LOSLATEN",
            "TAB     VOLGENDE VORM",
            "F X Z C SCHUIVEN / VORM SLEPEN",
            "I  O    IN- EN UITZOOMEN",
            "R REGELS  N SOEP  G VOER  T REIS",
            "SPATIE PAUZE  H HULP  ESC STOP",
        };
        const int lines = 7, w = 34 * 6 + 8, x = (SW - w) / 2, y = 20;
        shade(x, y, w, lines * 10 + 6);
        for (int l = 0; l < lines; l++) text(x + 4, y + 4 + l * 10, H[l], l ? T1 : BR);
    } else showHelp = 0;
    (void)fpsShown;
}

/* ---------- scherm en toetsenbord ---------- */
static uint16_t *fbmem; static size_t fblen; static int fbfd = -1, fbw, fbh, fbstride;
static int openFb(void)
{
    fbfd = open("/dev/fb0", O_RDWR | O_CLOEXEC);
    if (fbfd < 0) { perror("/dev/fb0"); return -1; }
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (ioctl(fbfd, FBIOGET_VSCREENINFO, &v) || ioctl(fbfd, FBIOGET_FSCREENINFO, &f)) { perror("fb ioctl"); return -1; }
    if (v.bits_per_pixel != 16) { fprintf(stderr, "scherm is %u bpp, verwacht 16\n", v.bits_per_pixel); return -1; }
    fbw = (int)v.xres; fbh = (int)v.yres; fbstride = (int)f.line_length; fblen = f.smem_len;
    fbmem = mmap(NULL, fblen, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if (fbmem == MAP_FAILED) { perror("mmap fb"); return -1; }
    return 0;
}
static void present(void)
{
    const int w = fbw < SW ? fbw : SW, h = fbh < SH ? fbh : SH;
    for (int y = 0; y < h; y++) memcpy((uint8_t *)fbmem + (size_t)y * fbstride, out + y * SW, (size_t)w * 2);
}
static int kbd = -1;
static int testBit(const unsigned long *bits, int b) { return (bits[b / (8 * sizeof(long))] >> (b % (8 * sizeof(long)))) & 1; }
static void openKeyboard(void)
{
    for (int e = 0; e < 32 && kbd < 0; e++) {
        char p[32]; snprintf(p, sizeof p, "/dev/input/event%d", e);
        const int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long bits[KEY_MAX / (8 * sizeof(long)) + 1] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof bits), bits) >= 0 && testBit(bits, KEY_ESC) && testBit(bits, KEY_ENTER) && testBit(bits, KEY_R)) {
            kbd = fd;
            if (ioctl(kbd, EVIOCGRAB, 1) < 0) fprintf(stderr, "let op: toetsenbord niet exclusief (%s)\n", strerror(errno));
        } else close(fd);
    }
    if (kbd < 0) fprintf(stderr, "geen toetsenbord gevonden\n");
}

/* Schermverlichting: staat die uit (na een poos niets doen zet het startscherm hem op 0), dan weer aan
 * op de helderheid uit de instellingen van de CaPuZ. Bij de start en bij elke toets. */
static char blPath[300];
static int blWanted = 40;
static void backlightInit(void)
{
    DIR *dir = opendir("/sys/class/backlight");   /* de eerste (en enige) schermverlichting */
    if (dir) {
        struct dirent *e;
        while ((e = readdir(dir)) && !blPath[0])
            if (e->d_name[0] != '.') snprintf(blPath, sizeof blPath, "/sys/class/backlight/%s/brightness", e->d_name);
        closedir(dir);
    }
    const char *home = getenv("HOME");
    char cfg[300]; snprintf(cfg, sizeof cfg, "%s/.config/cardputerzero/config.json", home ? home : "");
    FILE *f = fopen(cfg, "r");
    if (f) {
        static char buf[16384]; const size_t len = fread(buf, 1, sizeof buf - 1, f); buf[len] = 0; fclose(f);
        const char *k = strstr(buf, "\"brightness\"");
        if (k && (k = strchr(k, ':'))) { const int v = atoi(k + 1); if (v >= 5 && v <= 100) blWanted = v; }
    }
}
static void wakeScreen(void)
{
    if (!blPath[0]) return;
    FILE *f = fopen(blPath, "r"); int v = -1;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
    if (v == 0 && (f = fopen(blPath, "w"))) { fprintf(f, "%d\n", blWanted); fclose(f); }
}

static volatile sig_atomic_t quit;
static void onSig(int s) { (void)s; quit = 1; }
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static void zoomBy(float f) { zoom *= f; const float lo = z0 * ZOUT, hi = z0 * ZIN; zoom = zoom < lo ? lo : zoom > hi ? hi : zoom; clearTrails(); }

static void key(int code, int val)
{
    const int down_ = val != 0;
    switch (code) {   /* richting: fn+F/X/Z/C geeft pijltjes, F/X/Z/C zelf werkt ook */
    case KEY_UP: case KEY_F: up = down_; return;
    case KEY_DOWN: case KEY_X: down = down_; return;
    case KEY_LEFT: case KEY_Z: left = down_; return;
    case KEY_RIGHT: case KEY_C: right = down_; return;
    }
    if (val != 1) return;   /* acties alleen bij indrukken, niet bij herhalen */
    wakeScreen();
    switch (code) {
    case KEY_ESC: quit = 1; break;
    case KEY_ENTER: if (folN) { folN = 0; toast("LOSGELATEN"); } else pickNearest(); break;
    case KEY_TAB: pickNext(); break;
    case KEY_I: case KEY_KPPLUS: case KEY_EQUAL: zoomBy(1.25f); break;
    case KEY_O: case KEY_KPMINUS: case KEY_MINUS: zoomBy(1 / 1.25f); break;
    case KEY_R: genSeed(newSeed()); toast("NIEUWE REGELS"); break;
    case KEY_N: spawn(); clearTrails(); toast("NIEUWE SOEP"); break;
    case KEY_G: feed(); break;
    case KEY_T: travel(); break;
    case KEY_SPACE: paused = !paused; break;
    case KEY_H: case KEY_HELP: showHelp = !showHelp; helpUntil = 0; break;
    }
}

/* ---------- opstarten ---------- */
static void *xcalloc(size_t a, size_t b) { void *p = calloc(a, b); if (!p) { fprintf(stderr, "geen geheugen\n"); exit(1); } return p; }
static void setup(uint32_t s)
{
    z0 = ZREL * fminf(SW, SH) / R0; zoom = z0;
    Lx = SW / (z0 * ZOUT) + 4 * R0; Ly = SH / (z0 * ZOUT) + 4 * R0;   /* verste beeld + 2 stralen aan elke kant */
    n = (int)lroundf(Lx * Ly * DENS);
    cols = (int)(Lx / R0); rows = (int)(Ly / R0); if (cols < 3) cols = 3; if (rows < 3) rows = 3;
    cw = Lx / cols; chh = Ly / rows;
    X = xcalloc(n, sizeof *X); Y = xcalloc(n, sizeof *Y); VX = xcalloc(n, sizeof *VX); VY = xcalloc(n, sizeof *VY);
    AFF = xcalloc(n, sizeof *AFF); TYP = xcalloc(n, 1);
    NXT = xcalloc(n, sizeof *NXT); CEL = xcalloc(n, sizeof *CEL); STAMP = xcalloc(n, sizeof *STAMP); QUEUE = xcalloc(n, sizeof *QUEUE);
    HEAD = xcalloc((size_t)cols * rows, sizeof *HEAD);
    entropy = s; rng = newSeed();
    genSeed(newSeed()); spawn(); clearTrails(); fontInit();
}
static uint32_t randomSeed(void)
{
    uint32_t s = 0; const int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) { if (read(fd, &s, sizeof s) != (ssize_t)sizeof s) s = 0; close(fd); }
    return s ? s : (uint32_t)time(NULL);
}

/* zonder scherm: snelheid meten en de functies doorlopen */
static int bench(int steps)
{
    double t0 = mono();
    for (int s = 0; s < steps; s++) tick();
    const double dt = mono() - t0;
    findForms();
    int largest = 0; for (int f = 0; f < nForms; f++) if (forms[f].b - forms[f].a > largest) largest = forms[f].b - forms[f].a;
    printf("deeltjes %d, raster %dx%d, wereld %.0fx%.0f\n", n, cols, rows, Lx, Ly);
    printf("%d stappen in %.2f s = %.0f stappen/s (nodig: %d)\n", steps, dt, steps / dt, SPS);
    printf("vormen in beeld: %d, grootste %d deeltjes\n", nForms, largest);
    int ok = 1;
    pickNearest(); printf("volgen: %s (%d deeltjes)\n", folN ? "ok" : "MISLUKT", folN); ok &= folN > 0;
    for (int s = 0; s < 300 && folN; s++) tick();
    printf("na 5 s nog gevolgd: %s (%d)\n", folN ? "ja" : "nee (opgelost)", folN);
    if (!folN) { pickNearest(); }
    if (folN) {
        right = 1; float bx0, by0, bx1, by1; centroid(fol, folN, NULL, &bx0, &by0);
        for (int s = 0; s < 60 && folN; s++) tick();
        right = 0;
        if (folN) { centroid(fol, folN, NULL, &bx1, &by1); printf("slepen naar rechts: %+.0f eenheden in 1 s\n", wd(bx1 - bx0, Lx)); ok &= wd(bx1 - bx0, Lx) > 0; }
    }
    if (folN) { feed(); printf("voeren: %s\n", toastBuf); ok &= strstr(toastBuf, "+20") != NULL; }
    if (folN) {
        const int before = folN; travel();
        printf("reizen: %s, %d gastsoorten, vorm %d deeltjes\n", toastBuf, gk, before); ok &= gk > 0 && voyages == 2;
        for (int s = 0; s < 300 && folN; s++) tick();
        printf("na 5 s in de nieuwe wereld nog gevolgd: %s (%d)\n", folN ? "ja" : "nee (opgelost)", folN);
    }
    for (int i = 0; i < n; i++) if (!isfinite(X[i]) || !isfinite(VX[i])) { ok = 0; printf("FOUT: ongeldige waarde bij deeltje %d\n", i); break; }
    printf("functietest: %s\n", ok ? "OK" : "MISLUKT");
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    uint32_t s = 0; int benchSteps = 0, shotSteps = 0; const char *shotFile = NULL;
    for (int a = 1; a < argc; a++) {
        if (!strcmp(argv[a], "--seed") && a + 1 < argc) s = (uint32_t)strtoul(argv[++a], NULL, 0);
        else if (!strcmp(argv[a], "--bench") && a + 1 < argc) benchSteps = atoi(argv[++a]);
        else if (!strcmp(argv[a], "--shot") && a + 2 < argc) { shotSteps = atoi(argv[++a]); shotFile = argv[++a]; }
        else { fprintf(stderr, "gebruik: %s [--seed N] [--bench STAPPEN] [--shot STAPPEN BESTAND]\n", argv[0]); return 2; }
    }
    setup(s ? s : randomSeed());
    if (benchSteps) return bench(benchSteps);
    if (shotFile) {   /* één beeld: halverwege de vorm in het midden volgen */
        showHelp = 0;
        for (int i = 0; i < shotSteps; i++) { if (i == shotSteps / 2) pickNearest(); tick(); nowSec = i / (double)SPS; }
        toastUntil = 0; render();
        FILE *f = fopen(shotFile, "wb"); if (!f) { perror(shotFile); return 1; }
        fwrite(out, 2, SW * SH, f); fclose(f);
        printf("beeld na %d stappen naar %s (vorm %d deeltjes)\n", shotSteps, shotFile, folN);
        return 0;
    }

    if (openFb()) return 1;
    openKeyboard();
    backlightInit(); wakeScreen();
    signal(SIGINT, onSig); signal(SIGTERM, onSig); signal(SIGHUP, onSig);
    const double frame = 1.0 / SPS;
    double last = mono(), accum = 0, t0 = last;
    helpUntil = 7.0;
    while (!quit) {
        const double t = mono(); nowSec = t - t0;
        accum += t - last; last = t;
        if (accum > 4 * frame) accum = 4 * frame;   /* nooit meer dan 4 stappen inhalen */
        while (accum >= frame) { if (!paused) tick(); accum -= frame; }
        if (kbd >= 0) {
            struct input_event ev;
            while (read(kbd, &ev, sizeof ev) == (ssize_t)sizeof ev) if (ev.type == EV_KEY) key(ev.code, ev.value);
        }
        render(); present();
        const double rest = frame - (mono() - t);
        if (rest > 0) { struct timespec ts = {0, (long)(rest * 1e9)}; nanosleep(&ts, NULL); }
    }
    memset(out, 0, sizeof out); present();   /* zwart achterlaten; het startscherm tekent zichzelf opnieuw */
    if (kbd >= 0) { ioctl(kbd, EVIOCGRAB, 0); close(kbd); }
    munmap(fbmem, fblen); close(fbfd);
    return 0;
}
