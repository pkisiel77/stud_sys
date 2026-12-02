/* rtlog.c - dziennik harmonogramu RT (opis: rtlog.h) */
#include "rtlog.h"
#include <stdio.h>
#include <string.h>

#define RTLOG_RODZAJE 4

static struct rtlog_wpis rl_buf[RTLOG_MAX];
static int rl_head = 0;       /* indeks nastepnego zapisu */
static int rl_count = 0;
static unsigned long rl_suma[RTLOG_RODZAJE];

void rtlog_dodaj(int rodzaj, const char *nazwa, int prior, time_t czas)
{
    struct rtlog_wpis *w;
    if (nazwa == NULL) nazwa = "?";
    if (rodzaj >= 0 && rodzaj < RTLOG_RODZAJE) rl_suma[rodzaj]++;
    if (rl_count > 0 && rodzaj == RTLOG_KOLEJKA) {
        /* kolejna aktywacja tego samego zlecenia: tylko licznik */
        w = &rl_buf[(rl_head - 1 + RTLOG_MAX) % RTLOG_MAX];
        if (w->rodzaj == rodzaj && strncmp(w->nazwa, nazwa, RTLOG_NAME - 1) == 0) {
            w->ile++;
            w->czas = czas;
            w->prior = prior;
            return;
        }
    }
    w = &rl_buf[rl_head];
    w->czas = czas;
    w->rodzaj = rodzaj;
    w->prior = prior;
    w->ile = 1;
    snprintf(w->nazwa, sizeof(w->nazwa), "%s", nazwa);
    rl_head = (rl_head + 1) % RTLOG_MAX;
    if (rl_count < RTLOG_MAX) rl_count++;
}

int rtlog_liczba(void) { return rl_count; }

const struct rtlog_wpis *rtlog_wpis(int i)
{
    if (i < 0 || i >= rl_count) return NULL;
    return &rl_buf[(rl_head - 1 - i + 2 * RTLOG_MAX) % RTLOG_MAX];
}

unsigned long rtlog_suma(int rodzaj)
{
    return (rodzaj >= 0 && rodzaj < RTLOG_RODZAJE) ? rl_suma[rodzaj] : 0;
}

void rtlog_wyczysc(void)
{
    memset(rl_buf, 0, sizeof(rl_buf));
    memset(rl_suma, 0, sizeof(rl_suma));
    rl_head = rl_count = 0;
}
