/* tv.c - wyglad w stylu Turbo Vision (opis: tv.h) */
#include "tv.h"
#include "loc.h"
#include <ctype.h>

int tv_dl(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if (*s != '~') n++;
    return n;
}

int tv_tekst(int y, int x, const char *s, unsigned int at, unsigned int at_klawisz, int max)
{
    int n = 0, klawisz = 0;
    char c[2] = {0, 0};
    if (max <= 0) max = 1 << 30;
    for (; *s && n < max; s++) {
        if (*s == '~') { klawisz = !klawisz; continue; }
        c[0] = *s;
        term_type(y, x + n, c, 1, klawisz ? at_klawisz : at);
        n++;
    }
    return n;
}

int tv_status_ile(const char *const pozycje[], int n, int w)
{
    int i, x = 0;
    for (i = 0; i < n; i++) {
        int dl = tv_dl(pozycje[i]);
        if (x + dl + 2 > w) break;
        x += dl + 2;
    }
    return i;
}

void tv_srodek(int y, int x, int w, unsigned int at, const char *tekst)
{
    int len = (int)strlen(tekst), pad;
    if (w <= 0) return;
    if (len > w) len = w;
    pad = (w - len) / 2;
    term_printf(y, x, at, "%*s%-*.*s", pad, "", w - pad, len, tekst);
}

void tv_pulpit(int y0, int y1)
{
    int y;
    for (y = y0; y <= y1; y++) term_printf(y, 0, TV_DESK, "%*s", MX_MAX, "");
}

void tv_pasek_menu(const char *lewy, const char *prawy)
{
    int dl = prawy != NULL ? (int)strlen(prawy) : 0;
    term_printf(0, 0, TV_BAR, "%*s", MX_MAX, "");
    if (dl > MX_MAX - 4) dl = 0;
    if (lewy != NULL) tv_tekst(0, 1, lewy, TV_BAR, TV_BAR, MX_MAX - 2 - dl - 1);
    if (dl > 0) term_printf(0, MX_MAX - dl, TV_BAR, "%s", prawy);
}

void tv_menu(const char *const pozycje[], int n, int aktywna)
{
    int i, x = 1;
    term_printf(1, 0, TV_MENU, "%*s", MX_MAX, "");
    for (i = 0; i < n; i++) {
        int dl = tv_dl(pozycje[i]);
        unsigned int at = i == aktywna ? TV_MENU_SEL : TV_MENU;
        if (x + dl + 2 > MX_MAX) break;
        term_type(1, x, " ", 1, at);
        tv_tekst(1, x + 1, pozycje[i], at, i == aktywna ? TV_MENU_SEL : TV_MENU_KEY, 0);
        term_type(1, x + 1 + dl, " ", 1, at);
        x += dl + 4;
    }
}

void tv_status(const char *const pozycje[], int n)
{
    int i, x = 0, ile = tv_status_ile(pozycje, n, MX_MAX);
    term_printf(MY_MAX, 0, TV_FBAR, "%*s", MX_MAX, "");
    for (i = 0; i < ile; i++) {
        x += tv_tekst(MY_MAX, x, pozycje[i], TV_FLABEL, TV_FKEY, 0);
        term_type(MY_MAX, x, "  ", 2, TV_FLABEL);
        x += 2;
    }
}

void tv_status_aplikacji(void)
{
    const char *items[] = {L_TV_ST_ESC, L_TV_ST_ENTER, L_TV_ST_MOVE};
    tv_status(items, 3);
}

void tv_tlo(const char *tytul)
{
    tv_pasek_menu(tytul, NULL);
    tv_pulpit(1, MY_MAX - 1);
    tv_status_aplikacji();
}

/* Wnetrze prostokata (bez ramki). */
static void tv_wypelnij(int yp, int xp, int ym, int xm, unsigned int at)
{
    int y;
    if (xm < xp) return;
    for (y = yp; y <= ym; y++) term_printf(y, xp, at, "%*s", xm - xp + 1, "");
}

/* Tytul "[ TEKST ]" (wielkie litery) od kolumny xp+3; konczy sie najdalej
   w kolumnie xm-prawy (miejsce na numer okna i ikone zamkniecia). */
static void tv_tytul(int yp, int xp, int xm, const char *tytul, unsigned int at, int prawy)
{
    char buf[128];
    int i, w = (xm - prawy) - (xp + 3) + 1 - 4;     /* bez "[ " i " ]" */
    if (tytul == NULL || *tytul == '\0' || w < 1) return;
    while (*tytul == ' ') tytul++;
    for (i = 0; tytul[i] && i < (int)sizeof(buf) - 1 && i < w; i++)
        buf[i] = (unsigned char)tytul[i] < 0x80 ? (char)toupper((unsigned char)tytul[i]) : tytul[i];
    if (tytul[i] != '\0' && tytul[i] != ' ') {     /* obciety: do ostatniego slowa */
        int j = i;
        while (j > 0 && buf[j - 1] != ' ') j--;
        if (j > 0) i = j;
    }
    while (i > 0 && buf[i - 1] == ' ') i--;
    buf[i] = '\0';
    term_printf(yp, xp + 3, at, "[ %s ]", buf);
}

/* Ramka okna; zamknij != 0: ikona [■] (aktywne okno), nr > 0: numer. Oba
   w prawej czesci gornej ramki: "[■]=1=" (tytul ich nie zaslania). */
static void tv_ramka(int yp, int xp, int ym, int xm, const char *tytul, int nr, int zamknij,
                     unsigned int ramka, unsigned int at_tytul, unsigned int wnetrze,
                     unsigned int ikona)
{
    tv_wypelnij(yp + 1, xp + 1, ym - 1, xm - 1, wnetrze);
    ramka_graficzna(yp, xp, ym, xm, ramka);
    tv_tytul(yp, xp, xm, tytul, at_tytul, zamknij ? 10 : (nr > 0 ? 5 : 2));
    if (nr > 0 && nr < 10 && xm - xp >= 12) {
        char c[2] = {(char)('0' + nr), 0};
        term_type(yp, xm - 3, c, 1, ramka);
    }
    if (zamknij && xm - xp >= 16) {
        term_type(yp, xm - 8, "[", 1, ramka);
        term_znak(yp, xm - 7, TZ_BLOCK, 1, ikona);
        term_type(yp, xm - 6, "]", 1, ramka);
    }
    term_cien(yp, xp, ym, xm);
}

void tv_okno(int yp, int xp, int ym, int xm, const char *tytul, int nr,
             int aktywne, unsigned int wnetrze)
{
    tv_ramka(yp, xp, ym, xm, tytul, nr, aktywne, aktywne ? TV_WIN_FRAME : TV_WIN_PASSIVE,
             TV_WIN_TITLE, wnetrze, TV_WIN_ICON);
}

void tv_dialog(int yp, int xp, int ym, int xm, const char *tytul)
{
    tv_ramka(yp, xp, ym, xm, tytul, 0, 0, TV_DLG_FRAME, TV_WIN_TITLE, TV_DLG, TV_WIN_ICON);
}

void tv_panel(int yp, int xp, int ym, int xm, const char *tytul, int nr, int aktywne)
{
    tv_ramka(yp, xp, ym, xm, tytul, nr, aktywne, aktywne ? TV_ACC_FRAME : TV_ACC_PASSIVE,
             TV_ACC_FRAME, TV_ACC, TV_ACC_ICON);
}

void tv_przycisk(int y, int x, int w, const char *etykieta, int fokus, int domyslny,
                 unsigned int tlo)
{
    unsigned int at = fokus ? TV_BTN_SEL : (domyslny ? TV_BTN_DEF : TV_BTN);
    unsigned int cien = TERM_BLACK | (tlo & 0x0700);
    int dl = tv_dl(etykieta), pad;
    if (dl > w) dl = w;
    pad = (w - dl) / 2;
    term_printf(y, x, at, "%*s", w, "");
    tv_tekst(y, x + pad, etykieta, at, fokus ? TV_BTN_SEL_KEY : TV_BTN_KEY, w - pad);
    if (fokus && pad >= 3)
        term_type(y, x + 1, term_unicode() ? "\xe2\x96\xb6" : ">", 0, TV_BTN_SEL_KEY);
    /* czarny cien: polowki blokow na tle okna */
    term_znak(y, x + w, TZ_LOWHALF, 1, cien);
    term_znak(y + 1, x + 1, TZ_UPHALF, w, cien);
}

void tv_pole(int y, int x, int w, const char *tekst, int aktywne)
{
    const unsigned int at = TV_INPUT;
    int dl = (int)strlen(tekst);
    if (w < 3) return;
    term_printf(y, x, at, " %-*.*s", w - 1, w - 2, tekst);
    if (aktywne && dl < w - 2) term_type(y, x + 1 + dl, "_", 1, at);
}
