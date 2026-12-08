/* Program pomocniczy testu ui_czytaj.py: linia wpisu silnika formularzy
   (czytaj_we / czytaj_has) w terminalu.

   usage: czytaj_probe <we|has> <tekst> <lz0> <liczba_znakow> [EDIT HELP INSERT]

   Pole zaczyna sie w wierszu 3, kolumna 5 (czytaj_we wypisuje przed nim
   monit "M>"). Po powrocie wiersz 6: wynik, tekst (Esc jako '~'),
   x_akt, y_akt, x_kursor, HELP; potem KONIEC i wyjscie po klawiszu. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "wewy1.h"          /* EDIT, HELP, INSERT, x_kursor */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)

int main(int argc, char* argv[])
{
    char text[64], linia[160];
    char* p;
    int has, ret, lz0, len;

    if (argc < 5) return 2;
    has = strcmp(argv[1], "has") == 0;
    snprintf(text, sizeof(text), "%s", argv[2]);
    lz0 = atoi(argv[3]);
    len = atoi(argv[4]);

    set_services();
    scheduler_init();
    InitConsole();
    wewy_abort_off();
    if (argc >= 8)
    {
        EDIT = (char)atoi(argv[5]);
        HELP = (shint)atoi(argv[6]);
        INSERT = (shint)atoi(argv[7]);
    }
    attryb = ATTR;
    x_akt0 = 0;
    y_akt0 = 0;
    x_maxOkna = 39;
    y_maxOkna = 20;
    y_akt = 3;
    x_akt = 5;
    term_type(1, 0, "WPIS", 0, ATTR);
    if (has)
    {
        term_type(3, 0, "M>", 0, ATTR);
        m_gotoxy(5, 3);
        ret = czytaj_has(text, lz0, len);
    }
    else
    {
        m_gotoxy(3, 3);
        ret = czytaj_we("M>", text, lz0, len);
    }
    for (p = text; *p != EOS; p++)
        if (*p == Esc) *p = '~';
    snprintf(linia, sizeof(linia), "R=%d T=[%s] X=%d Y=%d K=%d H=%d",
             ret, text, x_akt, y_akt, x_kursor, HELP);
    term_type(6, 0, linia, 0, ATTR);
    term_type(1, 0, "KONIEC", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    return 0;
}
