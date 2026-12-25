/*
 * Primordia: Primordium, Abyssus en Navis als één schermbeveiliging voor Windows.
 *
 * Eén zelfstandig .scr-bestand, zonder browser en zonder externe bibliotheken: het gebruikt alleen wat Windows zelf al
 * heeft, en OpenGL 3.3 van de grafische kaart. Dezelfde krachtwet, zaden en kleuren als op de site.
 *
 * Bouwen:   ./bouw.sh            (Linux met mingw-w64; geeft Primordia.scr)
 * Draaien:  Primordia.scr /s     schermvullend
 *           Primordia.scr /p <venster>   het voorbeeldje in het venster van Windows
 *           Primordia.scr /c     instellingen
 *
 * primordium.c, abyssus.c en navis.c zijn de werelden; vlak.c tekent de twee platte; regels.c heeft de regels en de
 * kleuren. In dit bestand staat alles eromheen: vensters, instellingen, tempo en kwaliteit.
 */
#include "gemeen.h"
#include <commctrl.h>
#include "keuzes.h"
#define VERSIE L"2.0"

static const Wereld *const werelden[] = { &wPrimordium, &wAbyssus, &wNavis };
#define NWERELD 3
static const Wereld *wereld;
Beeld beeld[MAXBEELD];
int nBeeld, voorbeeld;

/* ---------- OpenGL ---------- */
#define F(t, n) t n;
GLLIJST(F)
#undef F
GLuint prog(const char *vs, const char *fs)
{
  const char *src[2] = { "#version 330 core\n", NULL }; GLuint p = glCreateProgram(), s; GLint ok = 0;
  s = glCreateShader(GL_VERTEX_SHADER); src[1] = vs; glShaderSource(s, 2, src, NULL); glCompileShader(s); glAttachShader(p, s);
  s = glCreateShader(GL_FRAGMENT_SHADER); src[1] = fs; glShaderSource(s, 2, src, NULL); glCompileShader(s); glAttachShader(p, s);
  glLinkProgram(p); glGetProgramiv(p, GL_LINK_STATUS, &ok);
  return ok ? p : 0;
}
GLint U(GLuint p, const char *nm)
{
  static struct { GLuint p; const char *nm; GLint l; } c[64]; static int n;
  for (int i = 0; i < n; i++) if (c[i].nm == nm && c[i].p == p) return c[i].l;
  const GLint l = glGetUniformLocation(p, nm); if (n < 64) { c[n].p = p; c[n].nm = nm; c[n++].l = l; }
  return l;
}
void doek(GLuint *t, int soort, int w, int h)
{
  glGenTextures(1, t); glBindTexture(GL_TEXTURE_2D, *t); glTexImage2D(GL_TEXTURE_2D, 0, soort, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
}

/* ---------- instellingen: per wereld bewaard in het register, onder HKCU\Software\Primordia ---------- */
static const WCHAR *const PRESETS[NPRESET] = { L"Wild (willekeurig)", L"Cellen", L"Achtervolging", L"Slangen", L"Gas" };
static const WCHAR *const PALETTEN[NPALET] = { L"Wisselend", L"Spectrum", L"Vuur", L"IJs", L"Snoep", L"Mono" };
static void tak(WCHAR *p, const WCHAR *w) { lstrcpyW(p, L"Software\\Primordia"); if (w) { lstrcatW(p, L"\\"); lstrcatW(p, w); } }
static int lees(const WCHAR *w, const WCHAR *naam, int anders, int max)
{
  WCHAR p[80]; DWORD v = 0, z = sizeof v; tak(p, w);
  return RegGetValueW(HKEY_CURRENT_USER, p, naam, RRF_RT_REG_DWORD, NULL, &v, &z) != ERROR_SUCCESS || v > (DWORD)max ? anders : (int)v;
}
static void schrijf(const WCHAR *w, const WCHAR *naam, int v) { WCHAR p[80]; const DWORD d = (DWORD)v; tak(p, w); RegSetKeyValueW(HKEY_CURRENT_USER, p, naam, REG_DWORD, &d, sizeof d); }
static int leesWereld(void) { return lees(NULL, L"Wereld", 0, NWERELD - 1); }
static Keuze leesKeuze(int w)
{
  const Keuze s = werelden[w]->standaard; const WCHAR *n = werelden[w]->naam;
  return (Keuze){ lees(n, L"Preset", s.preset, NPRESET - 1), lees(n, L"Palet", s.palet, NPALET - 1), lees(n, L"Evolve", s.evolve, 1), lees(n, L"Zoom", s.zoom, 100) };
}
static void schrijfKeuze(int w, const Keuze *k)
{
  const WCHAR *n = werelden[w]->naam; schrijf(n, L"Preset", k->preset); schrijf(n, L"Palet", k->palet); schrijf(n, L"Evolve", k->evolve); schrijf(n, L"Zoom", k->zoom);
}

/* ---------- vensters ---------- */
static HINSTANCE prog_h; static HWND ouder, hulp; static HDC hulpdc; static HGLRC rc;
static PFNWGLSWAPINTERVALEXTPROC wissel;
static int klaar, opnieuw, gl, muisOK; static POINT muis; static double t0, wanneer;
static double nu(void)   /* seconden */
{
  static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t); return (double)t.QuadPart / (double)f.QuadPart;
}
/* Een verslagje van de laatste keer, in de tijdelijke map. Het staat onder Instellingen, bij Info, zodat ook van een
 * afstand te zien is wat er op een computer gebeurt. */
static WCHAR kaart[200] = L"geen OpenGL", schermen[200], oorzaak[60] = L"nog bezig of afgebroken";
static int nTekeningen, nMelding, nHerbouw, tekenduur, stand;
static int verslagPad(WCHAR *p) { if (!GetTempPathW(MAX_PATH, p)) return 0; lstrcatW(p, L"Primordia.txt"); return 1; }
static void verslag(void)
{
  WCHAR p[MAX_PATH + 20], t[1000]; DWORD n; if (voorbeeld || !verslagPad(p)) return;
  n = (DWORD)wsprintfW(t, L"\xFEFF%s: %s, %s%s, zoom %d\r\n%s\r\nschermen: %s\r\nscherpte %d%% (%d ms), %d beelden in %d s\r\nmeldingen over het scherm: %d, vensters vernieuwd: %d\r\ngestopt door: %s",
    wereld->naam, PRESETS[keuze.preset], PALETTEN[keuze.palet], keuze.evolve ? L", Evolve" : L"", keuze.zoom, kaart, schermen, stand, tekenduur, nTekeningen, (int)(nu() - t0), nMelding, nHerbouw, oorzaak);
  const HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return;
  WriteFile(f, t, n * 2, &n, NULL); CloseHandle(f);
}
static void leesVerslag(WCHAR *t, int max)
{
  WCHAR p[MAX_PATH + 20]; DWORD n; *t = 0; if (!verslagPad(p)) return;
  const HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) return;
  if (ReadFile(f, t, (DWORD)(max - 1) * 2, &n, NULL)) t[n / 2] = 0;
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
  hulp = CreateWindowExW(0, L"PrimordiaHulp", L"", WS_POPUP, 0, 0, 1, 1, NULL, NULL, prog_h, NULL);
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
  return wereld->klaarzetten();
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
    b->achter = in = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"Primordia", L"Primordia", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN, x, y, w, h, NULL, NULL, prog_h, NULL);
    if (!in) return;
    x = y = 0; if (h > 1) h--;
  }
  b->venster = CreateWindowExW(0, L"Primordia", L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, x, y, w, h, in, NULL, prog_h, NULL);
  if (!b->venster) { if (b->achter) DestroyWindow(b->achter); return; }
  b->dc = GetDC(b->venster); b->pw = w; b->ph = h; b->schaal = voorbeeld ? w / 640.0 : schaalVan(b->venster); nBeeld++;   /* het voorbeeldje is een verkleind scherm */
  UpdateWindow(in); UpdateWindow(b->venster);
}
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

/* ---------- scherpte: kan het tekenen het niet bijhouden, dan met minder beeldpunten ---------- */
static const double QL[] = { 1, 0.8, 0.65, 0.5, 0.4 };
#define NQL 5
static int niveau;
static double effDPR(const Beeld *b, int l)
{
  const double d = fmin(b->schaal, 2); return fmax(d * QL[l], fmin(d, 0.6));   /* nooit grover dan 0,6 beeldpunt per css-pixel */
}
static void maat(int i)
{
  Beeld *b = &beeld[i]; b->DPR = effDPR(b, niveau);
  b->W = (int)fmax(1, floor(b->pw / b->schaal * b->DPR + .5)); b->H = (int)fmax(1, floor(b->ph / b->schaal * b->DPR + .5)); wereld->maat(i);
}
static void gelijkLopen(int aan)   /* wachten op het scherm; bij meer schermen alleen op het eerste */
{
  if (wissel) for (int i = 0; i < nBeeld; i++) if (beeld[i].aan && wglMakeCurrent(beeld[i].dc, rc)) wissel(aan && !i);
}
static int koppel(void)   /* de vensters aan OpenGL */
{
  for (int i = 0; i < nBeeld; i++) {
    Beeld *b = &beeld[i]; if (!formaat(b->dc) || !wglMakeCurrent(b->dc, rc)) { if (i) continue; return 0; }   /* een tweede scherm dat niet meedoet, blijft zwart */
    b->aan = 1; maat(i);
  }
  gelijkLopen(1); return nBeeld > 0;
}
/* De regels van Abyssus voor het verlagen, maar na elke stap tien minuten rust, zodat het beeld niet steeds even hapert. */
static struct { double ft, cpu, skip, f0, nietHoger, nietLager; int frames, good, van; } kw = { .skip = 2, .van = -1 };
static void zetNiveau(int l)
{
  niveau = l; for (int i = 0; i < nBeeld; i++) if (beeld[i].aan) maat(i);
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
static void tekenAlles(double licht, int s)
{
  for (int i = 0; i < nBeeld; i++) if (beeld[i].aan && wglMakeCurrent(beeld[i].dc, rc)) { wereld->teken(i, 0, licht, s); SwapBuffers(beeld[i].dc); }
  nTekeningen++; stand = (int)(100 * effDPR(&beeld[0], niveau) / effDPR(&beeld[0], 0) + .5);
}
static double tekentijd(void)
{
  double k = 1; for (int i = 0; i < 3; i++) { const double t = nu(); tekenAlles(0, 1); glFinish(); if (nu() - t < k) k = nu() - t; }
  return k;
}
static void proefmeting(void)   /* achter het zwarte begin: meteen een stand kiezen die dit apparaat aankan */
{
  gelijkLopen(0);
  for (const double t = nu(); nu() - t < 0.4;) tekentijd();   /* de grafische kaart eerst op gang laten komen */
  double t; int l; while ((t = tekentijd()) > 0.011 && (l = naastNiveau(1)) >= 0) zetNiveau(l);
  tekenduur = (int)(t * 1000 + .5); nTekeningen = 0; gelijkLopen(1);
}
static int berichten(void)
{
  MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) klaar = 1; TranslateMessage(&m); DispatchMessageW(&m); }
  return !klaar && !(ouder && !IsWindow(ouder));
}
static void draai(void)
{
  double vorig = nu(), acc = 0; const double start = vorig; int voor = 0;
  while (berichten()) {
    if (!ouder && !voor && nu() - t0 > 2) { voor = 1; if (GetForegroundWindow() != beeld[0].achter) SetForegroundWindow(beeld[0].achter); }   /* voor het toetsenbord */
    if (opnieuw && nu() > wanneer) {   /* Windows meldt ook een andere verversing of kleurinstelling: alleen iets doen als de schermen echt anders zijn */
      opnieuw = 0;
      if (zoekSchermen()) {
        Beeld oud[MAXBEELD]; const int n = nBeeld; memcpy(oud, beeld, sizeof oud); muisOK = 0; wglMakeCurrent(hulpdc, rc); nHerbouw++;
        for (int i = 0; i < n; i++) wereld->ruimOp(i);
        nBeeld = 0; maakVensters();   /* eerst de nieuwe, dan pas de oude weg: zo blijft hij op de voorgrond */
        for (int i = 0; i < n; i++) DestroyWindow(oud[i].achter);
        if (!nBeeld) { opnieuw = 1; wanneer = 0; nScherm = 0; Sleep(500); continue; }   /* even geen enkel scherm */
        wereld->begin(); if (!koppel()) break;
        vorig = nu(); verslag();
      }
    }
    const double t = nu(), ft = t - vorig, dt = klem(ft, 0, 0.1); vorig = t;
    acc += dt; int s = (int)floor(acc * SPS + 0.3); if (s > 2) s = 2;   /* 60 stappen per seconde, hoe snel het scherm ook is */
    for (int i = 0; i < s; i++) wereld->stap();
    acc -= (double)s / SPS; if (acc > 2.0 / SPS || acc < -0.5 / SPS) acc = 0;
    wereld->kijk(dt);
    const double cpu = nu() - t, f = klem((t - start) / 2.5, 0, 1); tekenAlles(f * f * (3 - 2 * f), s);
    kwaliteit(t, ft, cpu);
    while (nu() - t < 0.004) Sleep(1);   /* staat het scherm uit, dan wacht niets: niet voor niets hard werken */
  }
}
/* Zonder bruikbare OpenGL (bijvoorbeeld via Extern bureaublad): zwart, met een zinnetje dat steeds ergens anders staat. */
static void zonderGL(void)
{
  double volgende = 0;
  while (berichten()) {
    if (nu() > volgende) {
      volgende = nu() + 8;
      for (int i = 0; i < nBeeld; i++) {
        RECT r = { 0, 0, beeld[i].pw, beeld[i].ph }; SIZE z; HDC d = beeld[i].dc; FillRect(d, &r, (HBRUSH)GetStockObject(BLACK_BRUSH));
        const WCHAR *zin = voorbeeld ? L"geen OpenGL 3.3" : L"Primordia heeft een grafische kaart met OpenGL 3.3 nodig."; const int n = (int)wcslen(zin);
        SetBkMode(d, TRANSPARENT); SetTextColor(d, RGB(110, 110, 140)); GetTextExtentPoint32W(d, zin, n, &z);
        TextOutW(d, (int)(toeval() * klem(r.right - z.cx, 0, 1e5)), (int)(toeval() * klem(r.bottom - z.cy, 0, 1e5)), zin, n);
      }
    }
    Sleep(50);
  }
}

/* ---------- het instellingenvenster ---------- */
static Keuze werk[NWERELD]; static int gekozen;   /* wat er in het venster staat, tot er op OK geklikt wordt */
static LRESULT vak(HWND d, int id, UINT m, WPARAM a, LPARAM b) { return SendDlgItemMessageW(d, id, m, a, b); }
static void vul(HWND d)
{
  const Keuze *k = &werk[gekozen]; vak(d, ID_PRESET, CB_SETCURSEL, (WPARAM)k->preset, 0); vak(d, ID_PALET, CB_SETCURSEL, (WPARAM)k->palet, 0);
  CheckDlgButton(d, ID_EVOLVE, k->evolve ? BST_CHECKED : BST_UNCHECKED); vak(d, ID_ZOOM, TBM_SETPOS, TRUE, k->zoom);
}
static void neem(HWND d)
{
  Keuze *k = &werk[gekozen]; k->preset = (int)vak(d, ID_PRESET, CB_GETCURSEL, 0, 0); k->palet = (int)vak(d, ID_PALET, CB_GETCURSEL, 0, 0);
  k->evolve = IsDlgButtonChecked(d, ID_EVOLVE) == BST_CHECKED; k->zoom = (int)vak(d, ID_ZOOM, TBM_GETPOS, 0, 0);
}
static INT_PTR CALLBACK keuzevenster(HWND d, UINT m, WPARAM a, LPARAM b)
{
  (void)b;
  if (m == WM_INITDIALOG) {
    gekozen = leesWereld();
    for (int i = 0; i < NWERELD; i++) { werk[i] = leesKeuze(i); vak(d, ID_WERELD, CB_ADDSTRING, 0, (LPARAM)werelden[i]->naam); }
    for (int i = 0; i < NPRESET; i++) vak(d, ID_PRESET, CB_ADDSTRING, 0, (LPARAM)PRESETS[i]);
    for (int i = 0; i < NPALET; i++) vak(d, ID_PALET, CB_ADDSTRING, 0, (LPARAM)PALETTEN[i]);
    vak(d, ID_ZOOM, TBM_SETRANGE, FALSE, MAKELPARAM(0, 100)); vak(d, ID_ZOOM, TBM_SETTICFREQ, 10, 0); vak(d, ID_ZOOM, TBM_SETPAGESIZE, 0, 10);
    vak(d, ID_WERELD, CB_SETCURSEL, (WPARAM)gekozen, 0); vul(d); return TRUE;
  }
  if (m != WM_COMMAND) return FALSE;
  switch (LOWORD(a)) {
    case ID_WERELD: if (HIWORD(a) == CBN_SELCHANGE) { neem(d); gekozen = (int)vak(d, ID_WERELD, CB_GETCURSEL, 0, 0); vul(d); } return TRUE;   /* elke wereld onthoudt zijn eigen keuzes */
    case ID_INFO: {
      WCHAR t[1500], v[1000]; leesVerslag(v, 1000);
      lstrcpyW(t, L"Primordia " VERSIE L"\n\nPrimordium, Abyssus en Navis als schermbeveiliging. Om de vier minuten krijgt een wilde wereld nieuwe regels, en wordt een vaste preset even opgeschud. "
        L"Beweeg de muis, klik, tik op het scherm of druk op een toets om te stoppen.");
      if (*v) { lstrcatW(t, L"\n\nDe laatste keer:\n"); lstrcatW(t, v + (*v == 0xFEFF)); }
      MessageBoxW(d, t, L"Primordia", MB_OK | MB_ICONINFORMATION); return TRUE; }
    case IDOK: neem(d); schrijf(NULL, L"Wereld", gekozen); for (int i = 0; i < NWERELD; i++) schrijfKeuze(i, &werk[i]); EndDialog(d, 1); return TRUE;
    case IDCANCEL: EndDialog(d, 0); return TRUE;
  }
  return FALSE;
}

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
#ifdef PROEF
#include "proef.h"
#endif
int WINAPI WinMain(HINSTANCE h, HINSTANCE hp, LPSTR regel, int toon)
{
  (void)hp; (void)regel; (void)toon; prog_h = h; HWND bij; const WCHAR wat = opdracht(&bij);
  LARGE_INTEGER q; QueryPerformanceCounter(&q); kans = (uint32_t)q.QuadPart ^ (uint32_t)GetTickCount64() * 2654435761u ^ GetCurrentProcessId() << 16;
  const int w = leesWereld(); wereld = werelden[w]; keuze = leesKeuze(w);
#ifdef PROEF
  if ((regel = strstr(GetCommandLineA(), " /t "))) return proef(regel);
  if ((regel = strstr(GetCommandLineA(), " /f "))) return film(regel);
  proefkeuze();
#endif
  if (wat != 's' && wat != 'p') {
    const INITCOMMONCONTROLSEX c = { sizeof c, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES }; InitCommonControlsEx(&c);
    DialogBoxW(h, MAKEINTRESOURCEW(KEUZES), IsWindow(bij) ? bij : NULL, keuzevenster); return 0;
  }
  if (wat == 'p') {
    if (!IsWindow(bij)) return 0;
    ouder = bij; voorbeeld = 1;   /* het voorbeeldje neemt de schaalinstelling van het venster van Windows over */
    HANDLE (WINAPI *van)(HWND) = (HANDLE (WINAPI *)(HWND))(void *)user32("GetWindowDpiAwarenessContext");
    HANDLE (WINAPI *zet)(HANDLE) = (HANDLE (WINAPI *)(HANDLE))(void *)user32("SetThreadDpiAwarenessContext");
    if (van && zet) zet(van(ouder));
  }
  WNDCLASSW k = { .style = CS_OWNDC, .lpfnWndProc = venster, .hInstance = h, .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH), .lpszClassName = L"Primordia" };
  RegisterClassW(&k); k.lpfnWndProc = DefWindowProcW; k.lpszClassName = L"PrimordiaHulp"; RegisterClassW(&k);
  SetUnhandledExceptionFilter(vastgelopen);
  t0 = nu(); if (!voorbeeld) ShowCursor(FALSE);
  zoekSchermen(); maakVensters(); wereld->begin(); wereld->kijk(0);
  gl = nBeeld && glStart() && koppel();
  if (gl) { wsprintfW(kaart, L"%.90hs, OpenGL %.50hs", glGetString(GL_RENDERER), glGetString(GL_VERSION)); proefmeting(); }
  verslag();
  if (gl) { draai(); wglMakeCurrent(NULL, NULL); wglDeleteContext(rc); }
  else zonderGL();
  verslag(); if (!voorbeeld) ShowCursor(TRUE);
  return 0;
}
