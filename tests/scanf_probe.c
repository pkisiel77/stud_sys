/* Program pomocniczy testu ui_scanf.py: mscanf() / bscanf() silnika
   formularzy w terminalu.

   usage: scanf_probe <m|b> <format> [tekst bscanf] [BLAD]

   Zmienne dobierane do specyfikacji formatu (do 4): %s char[40] "",
   %d int 7, %f/%g float 1.5, %e double 2.5, %c char '-'. Okno: wiersze
   2-18, kolumny 0-59, start (2,0). Wynik w wierszu 20: zwrot i wartosci
   (oraz tekst bscanf), potem KONIEC i wyjscie po klawiszu. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "wewy1.h"          /* BLAD, attryb */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)
#define MAXD 4

union dana
{
    char s[40];
    int d;
    float f;
    double e;
    char c;
};

int main(int argc, char* argv[])
{
    union dana d[MAXD];
    char spec[MAXD], text[64] = "", linia[200];
    const char* p;
    int n = 0, i, ret;
    size_t len;

    if (argc < 3) return 2;
    for (p = argv[2]; *p != EOS && n < MAXD; p++)
    {
        if (*p != '%') continue;
        spec[n] = p[1];
        memset(&d[n], 0, sizeof(d[n]));
        switch (p[1])
        {
        case 'd': d[n].d = 7; break;
        case 'f': case 'g': d[n].f = 1.5f; break;
        case 'e': d[n].e = 2.5; break;
        case 'c': d[n].c = '-'; break;
        default: break;
        }
        n++;
    }
    if (argc >= 4) snprintf(text, sizeof(text), "%s", argv[3]);

    set_services();
    scheduler_init();
    InitConsole();
    wewy_abort_off();
    if (argc >= 5) BLAD = (char)atoi(argv[4]);
    attryb = ATTR;
    x_akt0 = 0;
    y_akt0 = 2;
    x_maxOkna = 59;
    y_maxOkna = 18;
    y_akt = 2;
    x_akt = 0;
    term_type(0, 0, "WPIS", 0, ATTR);
    m_gotoxy(0, 2);
    if (argv[1][0] == 'b')
        ret = bscanf(text, ATTR, argv[2], &d[0], &d[1], &d[2], &d[3]);
    else
        ret = mscanf(argv[2], &d[0], &d[1], &d[2], &d[3]);

    len = (size_t)snprintf(linia, sizeof(linia), "R=%d", ret);
    for (i = 0; i < n && len < sizeof(linia); i++)
    {
        switch (spec[i])
        {
        case 'd': len += snprintf(linia + len, sizeof(linia) - len, " d=%d", d[i].d); break;
        case 'f': case 'g': len += snprintf(linia + len, sizeof(linia) - len, " f=%g", d[i].f); break;
        case 'e': len += snprintf(linia + len, sizeof(linia) - len, " e=%g", d[i].e); break;
        case 'c': len += snprintf(linia + len, sizeof(linia) - len, " c=%c", d[i].c); break;
        default: len += snprintf(linia + len, sizeof(linia) - len, " s=[%s]", d[i].s); break;
        }
    }
    if (argv[1][0] == 'b' && len < sizeof(linia))
        snprintf(linia + len, sizeof(linia) - len, " T=[%s]", text);
    term_type(20, 0, linia, 0, ATTR);
    term_type(0, 0, "KONIEC", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    return 0;
}
