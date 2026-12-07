/* Program pomocniczy testu ui_klawisz.py: kody z GET_char() w terminalu.
   Kazdy klawisz dopisuje do wiersza 4 kod ("27", "97") albo pare
   "0:kod" dla klawisza dwubajtowego (SPEC + kod skaningowy jak w DOS).
   Klawisz q konczy program. */
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"

#include <stdio.h>
#include <string.h>

#define ATTR (TERM_WHITE | TERM_BLACK_BG)

int main(void)
{
    char linia[200] = "";
    int ch;

    set_services();
    scheduler_init();
    InitConsole();
    term_type(1, 0, "KLAWISZE", 0, ATTR);
    term_flush();
    for (;;)
    {
        char kod[16];
        ch = GET_char();
        if (ch == -1) continue;
        if (ch == 'q') break;
        if (ch == 0)
        {
            int sc;
            while ((sc = GET_char()) == -1)
                ;
            snprintf(kod, sizeof(kod), "0:%d ", sc);
        }
        else
            snprintf(kod, sizeof(kod), "%d ", ch);
        if (strlen(linia) + strlen(kod) < sizeof(linia))
            strcat(linia, kod);
        term_type(4, 0, linia, 0, ATTR);
        term_flush();
    }
    CloseConsole();
    return 0;
}
