#ifndef STUD_SYS_POWIADOM_H
#define STUD_SYS_POWIADOM_H
/* Powiadomienia: dziennik ostatnich zdarzen systemu (budzik zadzwonil,
 * alarm czujnika, akcje z pulpitu) z licznikiem nieprzeczytanych.
 * Moduly zglaszaja zdarzenia przez powiadom(); pulpit pokazuje najnowsze
 * na pasku zadan i liste pod klawiszem Z. Bez zaleznosci od terminala -
 * testowane w tests/test_powiadom.c. */
#include <time.h>

#define POW_MAX   16   /* pamietane zdarzenia (starsze wypadaja) */
#define POW_TEXT  72

enum pow_rodzaj { POW_INFO = 0, POW_ALARM = 1 };

struct pow_zdarzenie {
    time_t czas;
    int rodzaj;            /* POW_INFO / POW_ALARM */
    char tekst[POW_TEXT];
};

/* Dodaje zdarzenie (tekst jak printf, obcinany do POW_TEXT - 1). */
void powiadom(int rodzaj, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;

int powiadom_liczba(void);         /* zapamietane zdarzenia */
int powiadom_nieprzeczytane(void); /* od ostatniego powiadom_przeczytane() */
unsigned powiadom_numer(void);     /* rosnie z kazdym zdarzeniem */
void powiadom_przeczytane(void);
/* i-te zdarzenie od najnowszego (0 = najnowsze); NULL poza zakresem. */
const struct pow_zdarzenie *powiadom_zdarzenie(int i);
void powiadom_wyczysc(void);

#endif
