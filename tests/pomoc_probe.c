/* Program pomocniczy testu ui_pomoc.py: pasek pomocy silnika formularzy
   ze strzalkami (kody 24-27) wypisany tak jak w pasek_pomocy():
   term_printf() z czescia lewa, potem term_type() od m_wherex().
   Wiersz 3: pasek, wiersz 5: "X=<m_wherex po pasku>", wiersz 6: druga
   czesc paska (do porownania z koncem wiersza 3). Klawisz konczy. */
#include "blank/moje.h"
#include "konfig.h"
#include "loc.h"
#include "scheduler.h"

#include <stdio.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)

int main(void)
{
    char linia[32];

    set_services();
    scheduler_init();
    InitConsole();
    term_printf(3, 0, ATTR, L_WEWY_HELP_3, 24, 25, 26, 27);
    term_type(3, m_wherex(), L_WEWY_HELP_EXIT_REPORT_3, 0, ATTR);
    snprintf(linia, sizeof(linia), "X=%d", m_wherex());
    term_type(5, 0, linia, 0, ATTR);
    term_type(6, 0, L_WEWY_HELP_EXIT_REPORT_3, 0, ATTR);
    term_type(1, 0, "PASEK", 0, ATTR);
    term_flush();
    czekaj_na_klawisz();
    CloseConsole();
    return 0;
}
