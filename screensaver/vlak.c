/*
 * Tekenen in het platte vlak, voor Primordium en Navis. Elk deeltje is een stip die licht geeft; het licht van
 * verschillende soorten telt op, binnen een soort niet, en wat er stond vervaagt per stap. Dat gaat in drie keer:
 * de stippen komen elk in het kleurkanaal van hun soort, dan wordt daaruit en uit het vorige beeld het nieuwe
 * gemaakt, en dat gaat naar het scherm. Het spoor heeft 16 bits per kleur, dus er blijven geen grijze restjes staan.
 */
#include "gemeen.h"
#include "vlak.h"

static const char VS_STIP[] =
  "layout(location=0) in vec2 aC;layout(location=1) in vec3 aP;\n"   /* hoek; x, y en soort */
  "uniform vec2 uMaat;uniform float uR;out vec2 vP;flat out vec4 vA,vB;\n"
  "void main(){vP=aC*(uR+1.);vec2 p=aP.xy+vP;gl_Position=vec4(p.x/uMaat.x*2.-1.,1.-p.y/uMaat.y*2.,0.,1.);\n"
  "  int s=int(aP.z+.5);vA=vec4(s==0,s==1,s==2,s==3);vB=vec4(s==4,s==5,s==6,s==7);}\n";
static const char FS_STIP[] =
  "in vec2 vP;flat in vec4 vA,vB;uniform float uR;layout(location=0) out vec4 a;layout(location=1) out vec4 b;\n"
  "void main(){float c=clamp(uR+.5-length(vP),0.,1.);if(c<=0.)discard;a=vA*c;b=vB*c;}\n";
static const char VS_VOL[] =
  "out vec2 vUv;void main(){vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);vUv=p*.5+.5;gl_Position=vec4(p,0.,1.);}\n";
static const char FS_SPOOR[] =
  "in vec2 vUv;uniform sampler2D uOud,uA,uB;uniform vec3 uKl[6],uBg;uniform float uFade,uAf,uSc;uniform vec2 uOp;out vec4 o;\n"
  "void main(){vec2 q=(vUv-.5-uOp)/uSc+.5;\n"
  "  vec3 c=any(lessThan(q,vec2(0.)))||any(greaterThan(q,vec2(1.)))?uBg:texture(uOud,q).rgb;\n"
  "  c=max(mix(c,uBg,uFade)-uAf,uBg);\n"
  "  vec4 a=texture(uA,vUv),b=texture(uB,vUv);\n"
  "  c+=a.r*uKl[0]+a.g*uKl[1]+a.b*uKl[2]+a.a*uKl[3]+b.r*uKl[4]+b.g*uKl[5];o=vec4(min(c,1.),1.);}\n";
static const char FS_TOON[] =
  "in vec2 vUv;uniform sampler2D uT;uniform float uLicht;out vec4 o;void main(){o=vec4(texture(uT,vUv).rgb*uLicht,1.);}\n";

static GLuint pStip, pSpoor, pToon, vao, vaoQ, ib;
static struct { GLuint spoor[2], fs[2], masker[2], fm; int nu; } V[MAXBEELD];
static const float BG[3] = { 5 / 255.0f, 6 / 255.0f, 10 / 255.0f };   /* #05060a */
#define MAXSTIP 4096

int vlak_klaarzetten(void)
{
  static const float hoek[] = { -1, -1, 1, -1, -1, 1, 1, 1 }; GLuint qb;
  if (!(pStip = prog(VS_STIP, FS_STIP)) || !(pSpoor = prog(VS_VOL, FS_SPOOR)) || !(pToon = prog(VS_VOL, FS_TOON))) return 0;
  glGenVertexArrays(1, &vao); glBindVertexArray(vao);
  glGenBuffers(1, &qb); glBindBuffer(GL_ARRAY_BUFFER, qb); glBufferData(GL_ARRAY_BUFFER, sizeof hoek, hoek, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
  glGenBuffers(1, &ib); glBindBuffer(GL_ARRAY_BUFFER, ib); glBufferData(GL_ARRAY_BUFFER, MAXSTIP * 12, NULL, GL_STREAM_DRAW);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, NULL); glVertexAttribDivisor(1, 1);
  glGenVertexArrays(1, &vaoQ); return 1;
}
void vlak_ruimOp(int i)
{
  if (!V[i].fm) return;
  glDeleteTextures(2, V[i].spoor); glDeleteTextures(2, V[i].masker); glDeleteFramebuffers(2, V[i].fs); glDeleteFramebuffers(1, &V[i].fm); memset(&V[i], 0, sizeof V[i]);
}
static void toon(GLuint van, GLuint naar, int w, int h, double licht)
{
  glBindFramebuffer(GL_FRAMEBUFFER, naar); glViewport(0, 0, w, h); glDisable(GL_BLEND); glUseProgram(pToon); glBindVertexArray(vaoQ);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, van); glUniform1i(U(pToon, "uT"), 0); glUniform1f(U(pToon, "uLicht"), (float)licht); glDrawArrays(GL_TRIANGLES, 0, 3);
}
void vlak_maat(int i)
{
  const int w = beeld[i].W, h = beeld[i].H; const GLenum twee[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 }; GLuint sp[2], fs[2], mk[2], fm;
  for (int k = 0; k < 2; k++) {
    doek(&sp[k], GL_RGBA16, w, h); glGenFramebuffers(1, &fs[k]); glBindFramebuffer(GL_FRAMEBUFFER, fs[k]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sp[k], 0); glClearColor(BG[0], BG[1], BG[2], 1); glClear(GL_COLOR_BUFFER_BIT);
  }
  doek(&mk[0], GL_RGBA8, w, h); doek(&mk[1], GL_RGBA8, w, h); glGenFramebuffers(1, &fm); glBindFramebuffer(GL_FRAMEBUFFER, fm);
  for (int k = 0; k < 2; k++) glFramebufferTexture2D(GL_FRAMEBUFFER, twee[k], GL_TEXTURE_2D, mk[k], 0);
  glDrawBuffers(2, twee);
  if (V[i].fm) toon(V[i].spoor[V[i].nu], fs[0], w, h, 1);   /* bij een andere scherpte gaan de sporen mee */
  vlak_ruimOp(i);
  for (int k = 0; k < 2; k++) { V[i].spoor[k] = sp[k]; V[i].fs[k] = fs[k]; V[i].masker[k] = mk[k]; }
  V[i].fm = fm; V[i].nu = 0; glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
void vlak_teken(int i, const float *stip, int m, double straal, const float *kleur, int s, double fade, double vlakaf, double ox, double oy, double sc, GLuint naar, double licht)
{
  const Beeld *b = &beeld[i]; const float R = (float)fmax(straal, 0.8);
  if (s > 0) {
    /* 1. de stippen, elk in het kanaal van hun soort; waar ze elkaar raken telt de sterkste */
    glBindBuffer(GL_ARRAY_BUFFER, ib); glBufferData(GL_ARRAY_BUFFER, MAXSTIP * 12, NULL, GL_STREAM_DRAW); if (m > MAXSTIP) m = MAXSTIP;
    if (m) glBufferSubData(GL_ARRAY_BUFFER, 0, m * 12, stip);
    glBindFramebuffer(GL_FRAMEBUFFER, V[i].fm); glViewport(0, 0, b->W, b->H); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); glBlendEquation(GL_MAX); glUseProgram(pStip); glUniform2f(U(pStip, "uMaat"), (float)b->W, (float)b->H); glUniform1f(U(pStip, "uR"), R);
    glBindVertexArray(vao); if (m) glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, m);
    glBlendEquation(GL_FUNC_ADD); glDisable(GL_BLEND);
    /* 2. het vorige beeld, verschoven en vervaagd, met de stippen erbij */
    const int van = V[i].nu, op = 1 - van; const GLuint t[3] = { V[i].spoor[van], V[i].masker[0], V[i].masker[1] }; static const char *const nm[3] = { "uOud", "uA", "uB" };
    glBindFramebuffer(GL_FRAMEBUFFER, V[i].fs[op]); glUseProgram(pSpoor); glBindVertexArray(vaoQ);
    for (int k = 0; k < 3; k++) { glActiveTexture(GL_TEXTURE0 + (GLenum)k); glBindTexture(GL_TEXTURE_2D, t[k]); glUniform1i(U(pSpoor, nm[k]), k); }
    glUniform3fv(U(pSpoor, "uKl"), K, kleur); glUniform3f(U(pSpoor, "uBg"), BG[0], BG[1], BG[2]);
    glUniform1f(U(pSpoor, "uFade"), (float)(1 - pow(1 - fade, s))); glUniform1f(U(pSpoor, "uAf"), (float)(vlakaf * s)); glUniform1f(U(pSpoor, "uSc"), (float)sc);
    glUniform2f(U(pSpoor, "uOp"), (float)(ox / b->W), (float)(-oy / b->H)); glDrawArrays(GL_TRIANGLES, 0, 3); V[i].nu = op;
  }
  /* 3. naar het scherm */
  toon(V[i].spoor[V[i].nu], naar, b->pw, b->ph, licht);
}
