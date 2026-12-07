/* Program pomocniczy testu ui_mscanf.py: mscanf() z %s w terminalu.
   Bufor jest najpierw wypelniony znakiem '#', wiec brak EOS albo ucieta
   kopia widac w wyniku (wiersz 4). Potem KONIEC i wyjscie po klawiszu. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"

#include <stdio.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)

int main(void)
{
    char tekst[40], linia[64];
    int n = -1;

    set_services();
    scheduler_init();
    InitConsole();
    memset(tekst, '#', sizeof(tekst) - 1);
    tekst[sizeof(tekst) - 1] = EOS;
    term_type(1, 0, "PYTANIE", 0, ATTR);
    y_akt = y_akt0 = 2;
    x_akt = x_akt0 = 0;
    term_flush();
    mscanf("N i tekst: %d%s", &n, tekst);
    snprintf(linia, sizeof(linia), "N=%d S=[%s]", n, tekst);
    term_type(4, 0, linia, 0, ATTR);
    term_type(1, 0, "KONIEC ", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    return 0;
}
