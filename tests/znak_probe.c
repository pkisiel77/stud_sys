/* Program pomocniczy testu ui_znak.py: okno_tabl_znak() silnika formularzy
   (pole znakowe 'z' i tablica znakow 'Z') w terminalu.

   usage: znak_probe <wpis> <monit> <opcje> <tablica> <ind_min> <ind_max>
                     <format_tabl|-> <index> <bez_potwierdzania> [objasn...]

   tablica - poczatkowe znaki (dim=1 gdy ind_min<ind_max, inaczej pole
   pojedyncze dim=0); objasn - "X opis" (znak, spacja, opis). Pole w wierszu
   2 od kolumny 0, okno 0-79 x 2-18. Wynik w wierszu 20: zwrot, tablica,
   indeks; potem KONIEC i wyjscie po klawiszu. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "wewy1.h"          /* bez_potwierdzania, X_maxBlank, Y_maxBlank */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)
#define ATTR_D (TERM_BLACK | TERM_WHITE_BG)
#define MAXOBJ 12

int main(int argc, char* argv[])
{
    char tabl[40], monit[80], opcje[40], format_tabl[40], linia[120];
    char* objasn[MAXOBJ + 1];
    int ind_min, ind_max, index, dim, n = 0, ret, i;

    if (argc < 10) return 2;
    snprintf(monit, sizeof(monit), "%s", argv[2]);
    snprintf(opcje, sizeof(opcje), "%s", argv[3]);
    memset(tabl, 0, sizeof(tabl));
    snprintf(tabl, sizeof(tabl), "%s", argv[4]);
    ind_min = atoi(argv[5]);
    ind_max = atoi(argv[6]);
    snprintf(format_tabl, sizeof(format_tabl), "%s", argv[7]);
    index = atoi(argv[8]);
    dim = ind_min < ind_max ? 1 : 0;
    for (i = 10; i < argc && n < MAXOBJ; i++) objasn[n++] = argv[i];
    objasn[n] = NULL;

    set_services();
    scheduler_init();
    InitConsole();
    wewy_abort_off();
    bez_potwierdzania = (char)atoi(argv[9]);
    attryb = ATTR;
    X_maxBlank = 79;
    Y_maxBlank = 18;
    x_akt0 = 0;
    y_akt0 = 2;
    x_maxOkna = 79;
    y_maxOkna = 18;
    term_type(0, 0, "WPIS", 0, ATTR);
    ret = okno_tabl_znak((signed char)atoi(argv[1]), 2, 0, ATTR_D, ATTR, ATTR,
                         &index, tabl, dim, monit, ind_min, ind_max, opcje,
                         strcmp(format_tabl, "-") == 0 ? NULL : format_tabl,
                         n > 0 ? objasn : NULL, n);

    snprintf(linia, sizeof(linia), "R=%d T=[%s] I=%d", ret, tabl, index);
    term_type(20, 0, linia, 0, ATTR);
    term_type(0, 10, "KONIEC", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    return 0;
}
