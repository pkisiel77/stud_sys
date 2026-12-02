/* powiadom.c - dziennik zdarzen systemu (opis: powiadom.h) */
#include "powiadom.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static struct pow_zdarzenie pow_buf[POW_MAX];
static int pow_head = 0;          /* indeks nastepnego zapisu */
static int pow_count = 0;
static int pow_unread = 0;
static unsigned pow_seq = 0;

void powiadom(int rodzaj, const char *fmt, ...)
{
    struct pow_zdarzenie *z = &pow_buf[pow_head];
    va_list ap;
    z->czas = time(NULL);
    z->rodzaj = rodzaj;
    va_start(ap, fmt);
    vsnprintf(z->tekst, sizeof(z->tekst), fmt, ap);
    va_end(ap);
    pow_head = (pow_head + 1) % POW_MAX;
    if (pow_count < POW_MAX) pow_count++;
    if (pow_unread < POW_MAX) pow_unread++;
    pow_seq++;
}

int powiadom_liczba(void) { return pow_count; }
int powiadom_nieprzeczytane(void) { return pow_unread; }
unsigned powiadom_numer(void) { return pow_seq; }
void powiadom_przeczytane(void) { pow_unread = 0; }

const struct pow_zdarzenie *powiadom_zdarzenie(int i)
{
    if (i < 0 || i >= pow_count) return NULL;
    return &pow_buf[(pow_head - 1 - i + 2 * POW_MAX) % POW_MAX];
}

void powiadom_wyczysc(void)
{
    memset(pow_buf, 0, sizeof(pow_buf));
    pow_head = pow_count = pow_unread = 0;
}
