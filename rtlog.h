#ifndef STUD_SYS_RTLOG_H
#define STUD_SYS_RTLOG_H
/* Dziennik harmonogramu RT: pierscieniowy bufor zdarzen planisty
 * (dodanie zlecenia do agendy, aktywacja w kolejce, usuniecie, pelna
 * kolejka). Kolejne aktywacje tego samego zlecenia skladaja sie w jeden
 * wpis z licznikiem, wiec czujnik co sekunde nie zapycha dziennika.
 * Wola go scheduler.c; pulpit pokazuje go pod klawiszem H. Bez zaleznosci
 * od terminala i agendy - testowany w tests/test_rtlog.c. */
#include <time.h>

#define RTLOG_MAX   64   /* pamietane wpisy (starsze wypadaja) */
#define RTLOG_NAME  24

enum rtlog_rodzaj {
    RTLOG_DODANO = 0,  /* zlecenie wpisane do agendy */
    RTLOG_KOLEJKA,     /* zlecenie gotowe - trafilo do kolejki */
    RTLOG_USUNIETO,    /* zlecenie usuniete z agendy */
    RTLOG_PELNA        /* brak miejsca w agendzie/kolejce */
};

struct rtlog_wpis {
    time_t czas;           /* ostatnie wystapienie */
    int rodzaj;            /* enum rtlog_rodzaj */
    int prior;             /* priorytet zlecenia */
    unsigned ile;          /* liczba zlozonych wystapien (>= 1) */
    char nazwa[RTLOG_NAME];
};

void rtlog_dodaj(int rodzaj, const char *nazwa, int prior, time_t czas);
int rtlog_liczba(void);
/* i-ty wpis od najnowszego (0 = najnowszy); NULL poza zakresem. */
const struct rtlog_wpis *rtlog_wpis(int i);
/* Wszystkie zdarzenia danego rodzaju od startu (z wypadlymi z bufora). */
unsigned long rtlog_suma(int rodzaj);
void rtlog_wyczysc(void);

#endif
