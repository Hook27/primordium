/* Regels en kleuren van Primordium, Abyssus en Navis: overal dezelfde. */
#include "gemeen.h"
Keuze keuze;
uint32_t kans = 1;

void genSeed(float *mat, uint32_t zaad)
{
  uint32_t r = zaad ? zaad : 1;
  for (int i = 0; i < K * K; i++) mat[i] = (float)(mulberry32(&r) * 2 - 1);
}
void regels(float *mat)
{
  if (keuze.preset <= WILD || keuze.preset >= NPRESET) { genSeed(mat, rand32()); return; }
  for (int i = 0; i < K; i++) for (int j = 0; j < K; j++) {
    const int zelf = i == j, volgende = j == (i + 1) % K, vorige = i == (j + 1) % K; double v;
    if (keuze.preset == CELLEN) v = zelf ? 1 : -0.35;
    else if (keuze.preset == GAS) v = zelf ? -0.1 : -(0.3 + toeval() * 0.6);
    else if (keuze.preset == ACHTERVOLGING) v = volgende ? 1 : zelf ? -0.15 : -0.25;
    else v = zelf ? 0.55 : volgende ? 0.45 : vorige ? -0.45 : -0.1;
    mat[i * K + j] = (float)v;
  }
}
void muteer(float *mat, double hoeveel, double (*rnd)(void))
{
  for (int i = 0; i < K * K; i++) mat[i] = (float)klem(mat[i] + (rnd() * 2 - 1) * hoeveel, -1, 1);
}
static void hsl2rgb(double h, double s, double l, int heel, float *o)
{
  if (heel) { h = floor(h); s = floor(s); l = floor(l); }
  s /= 100; l /= 100; const double a = s * (l < 1 - l ? l : 1 - l), m[3] = { 0, 8, 4 };
  for (int i = 0; i < 3; i++) {
    const double k = fmod(m[i] + h / 30, 12); double t = k - 3 < 9 - k ? k - 3 : 9 - k; t = l - a * klem(t, -1, 1);
    o[i] = (float)(heel ? floor(t * 255 + .5) / 255 : t);
  }
}
void palet(int p, int heel, float *kleur)
{
  for (int i = 0; i < K; i++) {
    const double h = (double)i / K; float *o = kleur + 3 * i;
    if (p == VUUR) hsl2rgb(h * 72, 100, 50 + h * 16, heel, o);
    else if (p == IJS) hsl2rgb(170 + h * 130, 90, 62, heel, o);
    else if (p == SNOEP) hsl2rgb(h * 330, 82, 73, heel, o);
    else if (p == MONO) hsl2rgb(155 + h * 45, 22, 38 + h * 48, heel, o);
    else hsl2rgb(h * 360, 95, 60, heel, o);
  }
}
void volgendPalet(int heel, float *kleur)
{
  static int nu = WISSELEND;
  if (keuze.palet != WISSELEND) nu = keuze.palet;
  else nu = nu == WISSELEND ? SPECTRUM : SPECTRUM + (nu - SPECTRUM + 1 + (int)(toeval() * 4)) % 5;   /* nooit twee keer hetzelfde */
  palet(nu, heel, kleur);
}
