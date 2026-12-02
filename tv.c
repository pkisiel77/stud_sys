/* tv.c - wyglad w stylu Turbo Vision (opis: tv.h) */
#include "tv.h"
#include "loc.h"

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
    int i, x = 1;
    for (i = 0; i < n; i++) {
        int dl = tv_dl(pozycje[i]);
        if (x + dl > w) break;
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
    for (y = y0; y <= y1; y++) term_znak(y, 0, TZ_SHADE, MX_MAX, TV_DESK);
}

void tv_pasek_menu(const char *lewy, const char *prawy)
{
    term_printf(0, 0, TV_MENU, "%*s", MX_MAX, "");
    term_znak(0, 1, TZ_MENU, 1, TV_MENU);
    int dl = prawy != NULL ? (int)strlen(prawy) : 0;
    if (dl > MX_MAX - 4) dl = 0;
    if (lewy != NULL) tv_tekst(0, 3, lewy, TV_MENU, TV_MENU_KEY, MX_MAX - 4 - dl - 1);
    if (dl > 0) term_printf(0, MX_MAX - dl, TV_MENU, "%s", prawy);
}

void tv_status(const char *const pozycje[], int n)
{
    int i, x = 1, ile = tv_status_ile(pozycje, n, MX_MAX);
    term_printf(MY_MAX, 0, TV_MENU, "%*s", MX_MAX, "");
    for (i = 0; i < ile; i++) {
        x += tv_tekst(MY_MAX, x, pozycje[i], TV_MENU, TV_MENU_KEY, 0);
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

/* Tytul " tekst " na srodku gornej ramki; ikony != 0: nie zaslania [■]
   ani numeru okna. */
static void tv_tytul(int yp, int xp, int xm, const char *tytul, unsigned int at, int ikony)
{
    int w = xm - xp + 1 - (ikony ? 12 : 2), dl, x;
    if (tytul == NULL || *tytul == '\0' || w <= 2) return;
    dl = (int)strlen(tytul);
    if (dl > w - 2) dl = w - 2;
    x = xp + (xm - xp + 1 - (dl + 2)) / 2;
    term_printf(yp, x, at, " %.*s ", dl, tytul);
}

static void tv_zamknij(int yp, int xp, unsigned int ramka, unsigned int ikona)
{
    term_type(yp, xp + 2, "[", 1, ramka);
    term_znak(yp, xp + 3, TZ_BLOCK, 1, ikona);
    term_type(yp, xp + 4, "]", 1, ramka);
}

void tv_okno(int yp, int xp, int ym, int xm, const char *tytul, int nr,
             int aktywne, unsigned int wnetrze)
{
    unsigned int fr = aktywne ? TV_WIN_FRAME : TV_WIN_PASSIVE;
    tv_wypelnij(yp + 1, xp + 1, ym - 1, xm - 1, wnetrze);
    if (aktywne) ramka_graficzna(yp, xp, ym, xm, fr);
    else ramka_pojedyncza(yp, xp, ym, xm, fr);
    if (aktywne && xm - xp >= 10) tv_zamknij(yp, xp, fr, TV_WIN_ICON);
    tv_tytul(yp, xp, xm, tytul, fr, aktywne || nr > 0);
    if (nr > 0 && nr < 10 && xm - xp >= 12) {
        char c[2] = {(char)('0' + nr), 0};
        term_type(yp, xm - 3, c, 1, fr);
    }
    term_cien(yp, xp, ym, xm);
}

void tv_dialog(int yp, int xp, int ym, int xm, const char *tytul)
{
    tv_wypelnij(yp + 1, xp + 1, ym - 1, xm - 1, TV_DLG);
    ramka_graficzna(yp, xp, ym, xm, TV_DLG_FRAME);
    if (xm - xp >= 10) tv_zamknij(yp, xp, TV_DLG_FRAME, TV_DLG_ICON);
    tv_tytul(yp, xp, xm, tytul, TV_DLG_FRAME, 1);
    term_cien(yp, xp, ym, xm);
}

void tv_przycisk(int y, int x, int w, const char *etykieta, int fokus, int domyslny)
{
    unsigned int at = fokus ? TV_BTN_SEL : (domyslny ? TV_BTN_DEF : TV_BTN);
    int dl = tv_dl(etykieta), pad;
    if (dl > w) dl = w;
    pad = (w - dl) / 2;
    term_printf(y, x, at, "%*s", w, "");
    tv_tekst(y, x + pad, etykieta, at, TV_BTN_KEY, w - pad);
    if (fokus && w >= 4) {
        term_type(y, x, term_unicode() ? "\xc2\xbb" : ">", 0, at);
        term_type(y, x + w - 1, term_unicode() ? "\xc2\xab" : "<", 0, at);
    }
    /* cien przycisku: polowki blokow w kolorze czarnym na tle dialogu */
    term_znak(y, x + w, TZ_LOWHALF, 1, TV_BTN_SHADOW);
    term_znak(y + 1, x + 1, TZ_UPHALF, w, TV_BTN_SHADOW);
}

void tv_pole(int y, int x, int w, const char *tekst, int aktywne)
{
    const unsigned int at = TV_INPUT;
    int dl = (int)strlen(tekst);
    if (w < 3) return;
    term_printf(y, x, at, " %-*.*s", w - 1, w - 2, tekst);
    if (aktywne && dl < w - 2) term_type(y, x + 1 + dl, "_", 1, at);
}
