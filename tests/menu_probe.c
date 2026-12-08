/* Program pomocniczy testu ui_menu.py: okno_menu() i okno_text_menu()
   silnika formularzy w terminalu.

   usage: menu_probe m <opcja0> <Yp> <Xp> <Xm> <tytul|-> <ramka> <opcja>...
          menu_probe t <wpis> <monit> <size> <tekst|-> <bez_potwierdzania> [opcja...]

   m - menu z opcji; wynik w wierszu 20 (zwrot), w wierszu 21 opcje po
       powrocie (okno_menu nie powinno ich zmieniac).
   t - pole tekstowe w wierszu 2 od kolumny 0 (tekst "-" = NULL), opcje
       menu pomocy (wpis 3); wynik w wierszu 20: zwrot, tekst, monit.
   Monit, tekst i opcje sa w buforach na stercie (dokladnie na dlugosc),
   zeby ASan wykryl zapis poza nimi; opcja "@" to napis staly. Potem
   KONIEC i wyjscie po klawiszu. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "wewy1.h"          /* bez_potwierdzania, X_maxBlank, Y_maxBlank */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)
#define ATTR_O (TERM_BLACK | TERM_WHITE_BG)
#define MAXOPC 12
/* opcja "@" - napis staly (tylko do odczytu): menu nie moze w nim pisac */
static const char* const STALA = "Bardzo dluga opcja stala";

static char* kopia(const char* s, size_t min)
{
    size_t n = strlen(s) + 1;
    char* k = malloc(n > min ? n : min);
    if (k != NULL) memcpy(k, s, n);
    return k;
}

int main(int argc, char* argv[])
{
    char* opcje[MAXOPC + 1];
    char *monit = NULL, *tekst = NULL, linia[200];
    void* help[1];
    int n = 0, i, ret, size = 0, pierwsza;
    size_t len;

    if (argc < 3) return 2;
    pierwsza = argv[1][0] == 'm' ? 8 : 7;
    if (argc < pierwsza) return 2;
    for (i = pierwsza; i < argc && n < MAXOPC; i++)
        opcje[n++] = strcmp(argv[i], "@") == 0 ? (char*)STALA : kopia(argv[i], 0);
    opcje[n] = NULL;

    set_services();
    scheduler_init();
    InitConsole();
    wewy_abort_off();
    attryb = ATTR;
    X_maxBlank = 79;
    Y_maxBlank = 18;
    x_akt0 = 0;
    y_akt0 = 2;
    x_maxOkna = 79;
    y_maxOkna = 18;
    term_type(0, 0, "WPIS", 0, ATTR);
    if (argv[1][0] == 'm')
    {
        ret = okno_menu(opcje, n, atoi(argv[2]), ATTR, ATTR_O, atoi(argv[3]), atoi(argv[4]),
                        atoi(argv[5]), strcmp(argv[6], "-") == 0 ? NULL : argv[6],
                        (char)atoi(argv[7]));
        snprintf(linia, sizeof(linia), "R=%d", ret);
    }
    else
    {
        bez_potwierdzania = (char)atoi(argv[6]);
        size = atoi(argv[4]);
        monit = kopia(argv[3], 0);
        if (strcmp(argv[5], "-") != 0) tekst = kopia(argv[5], (size_t)size + 1);
        help[0] = opcje;
        ret = okno_text_menu((signed char)atoi(argv[2]), 2, 0, size, ATTR_O, ATTR_O, ATTR,
                             tekst, monit, NULL, (char**)help, n, 0);
        snprintf(linia, sizeof(linia), "R=%d S=[%s] M=[%s]", ret,
                 tekst != NULL ? tekst : "(null)", monit);
    }
    term_type(20, 0, linia, 0, ATTR);
    linia[0] = EOS;
    for (i = 0, len = 0; i < n && len < sizeof(linia); i++)
        len += (size_t)snprintf(linia + len, sizeof(linia) - len, "%s|", opcje[i]);
    if (argv[1][0] == 'm') term_type(21, 0, linia, 0, ATTR);
    term_type(0, 10, "KONIEC", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    for (i = 0; i < n; i++)
        if (opcje[i] != (char*)STALA) free(opcje[i]);
    free(monit);
    free(tekst);
    return 0;
}
