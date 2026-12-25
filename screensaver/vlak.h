/* Tekenen in het platte vlak, voor Primordium en Navis. */
#ifndef KAAL
int vlak_klaarzetten(void);
void vlak_maat(int i);
void vlak_ruimOp(int i);
/* stip: x en y in tekenpunten vanaf linksboven, en de soort. De sporen vervagen s stappen lang met fade (en vlak eraf), en schuiven
 * eerst ox, oy tekenpunten op, uitvergroot met sc vanuit het midden. Met s = 0 komt het vorige beeld opnieuw op het scherm. */
void vlak_teken(int i, const float *stip, int m, double straal, const float *kleur, int s, double fade, double vlakaf, double ox, double oy, double sc, GLuint naar, double licht);
#endif
