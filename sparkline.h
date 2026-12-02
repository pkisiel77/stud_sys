#ifndef STUD_SYS_SPARKLINE_H
#define STUD_SYS_SPARKLINE_H
/* Historia pomiarow (bufor kolowy) i wykres jednowierszowy ze znakow ASCII.
 * Bez zaleznosci od terminala - testowane w tests/test_sparkline.c. */

#define HIST_MAX 64

struct hist {
    float v[HIST_MAX];
    int head;   /* indeks nastepnego zapisu */
    int count;  /* liczba zapamietanych probek (<= HIST_MAX) */
};

void hist_clear(struct hist *h);
void hist_push(struct hist *h, float value);
/* Kopiuje do out najnowsze probki (najwyzej max), od najstarszej.
   Zwraca liczbe skopiowanych. */
int hist_last(const struct hist *h, float *out, int max);

/* Wykres n probek: kazda probka to jeden znak z " .:-=+*#" wg polozenia
   w przedziale [lo, hi] (poza przedzialem - skrajny znak). out musi miec
   miejsce na n + 1 znakow. Zwraca n. */
int sparkline(const float *v, int n, float lo, float hi, char *out);

#endif
