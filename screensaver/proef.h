/*
 * Alleen in de testbouw (EXTRA=-DPROEF ./bouw.sh). Werelden: 0 Primordium, 1 Abyssus, 2 Navis.
 *   Primordia.scr /t wereld zaad soep stappen breed hoog a b c bestand     één beeld van een vast moment (RGBA, onderste rij eerst)
 *   Primordia.scr /f wereld toeval breed hoog seconden tussenpoos naam      de regie, op een klok van 60 beelden per seconde
 * KEUZE=wereld,preset,palet,evolve,zoom in de omgeving gaat voor de bewaarde instellingen; TWEE=1 doet twee schermen na.
 */
#include <stdio.h>
static void (*const zet[])(int, uint32_t, uint32_t, const double *) = { proefPrimordium, proefAbyssus, proefNavis };
static void proefkeuze(void)
{
  int w; Keuze k; const char *t = getenv("KEUZE");
  if (t && sscanf(t, "%d,%d,%d,%d,%d", &w, &k.preset, &k.palet, &k.evolve, &k.zoom) == 5) { wereld = werelden[w]; keuze = k; }
}
static GLuint proefdoek(int w, int h, double schaal)
{
  WNDCLASSW k = { .style = CS_OWNDC, .lpfnWndProc = DefWindowProcW, .hInstance = prog_h, .lpszClassName = L"PrimordiaHulp" }; RegisterClassW(&k);
  if (!glStart()) return 0;
  GLuint t, f; beeld[0].pw = w; beeld[0].ph = h; beeld[0].schaal = schaal; nBeeld = 1; doek(&t, GL_RGBA8, w, h);
  glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0); return f;
}
static int bewaarbeeld(GLuint f, int w, int h, const char *naam)
{
  unsigned char *p = malloc((size_t)w * h * 4); glBindFramebuffer(GL_FRAMEBUFFER, f); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p);
  FILE *u = fopen(naam, "wb"); if (!u) return 4;
  fwrite(p, 4, (size_t)w * h, u); fclose(u); free(p); return glGetError() ? 5 : 0;
}
static int proef(const char *regel)
{
  unsigned z, r; int wl, n, w, h; double p[3]; char naam[200];
  if (sscanf(regel, " /t %d %u %u %d %d %d %lf %lf %lf %199s", &wl, &z, &r, &n, &w, &h, p, p + 1, p + 2, naam) != 10) return 2;
  wereld = werelden[wl]; keuze = wereld->standaard; const GLuint f = proefdoek(w, h, 1); if (!f) return 3;
  zet[wl](-1, z, r, p); maat(0);
  for (int i = 0; i < n; i++) { wereld->stap(); zet[wl](i, z, r, p); if (wl != 1) wereld->teken(0, f, 1, 1); }
  zet[wl](-2, z, r, p); if (wl == 1) wereld->teken(0, f, 1, 1);
  return bewaarbeeld(f, w, h, naam);
}
static int film(const char *regel)
{
  unsigned z; int wl, w, h, sec, nr = 0; double stap; char naam[200], uit[240];
  if (sscanf(regel, " /f %d %u %d %d %d %lf %199s", &wl, &z, &w, &h, &sec, &stap, naam) != 7) return 2;
  wereld = werelden[wl]; keuze = wereld->standaard; proefkeuze(); const char *sc = getenv("SCHAAL"); const GLuint f = proefdoek(w, h, sc ? atof(sc) : 1); if (!f) return 3;
  kans = z; wereld->begin(); wereld->kijk(0); maat(0); double volgende = stap;
  for (int i = 1; i <= sec * 60; i++) {
    wereld->stap(); wereld->kijk(1 / 60.0); const int nu_ = i / 60.0 + 1e-9 >= volgende; if (wl == 1 && !nu_) continue;
    wereld->teken(0, f, 1, 1); if (!nu_) continue;
    volgende += stap; snprintf(uit, sizeof uit, "%s_%03d.raw", naam, nr++); if (bewaarbeeld(f, w, h, uit)) return 4;
  }
  return 0;
}
