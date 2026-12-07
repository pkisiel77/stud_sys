/* tv_menu.c - rozwijane menu w pasku menu (opis: tv_menu.h) */
#include "tv.h"
#include "tv_menu.h"
#include <ctype.h>
#include <time.h>

/* Alt+litera: kody skaningowe jak w DOS (GET_char() zamienia Esc+litera
   na SPEC + kod). */
static const char alt_rzad1[] = "qwertyuiop";   /* 16..25 */
static const char alt_rzad2[] = "asdfghjkl";    /* 30..38 */
static const char alt_rzad3[] = "zxcvbnm";      /* 44..50 */

int tvm_alt_litera(int kod)
{
    if (kod >= 16 && kod <= 25) return alt_rzad1[kod - 16];
    if (kod >= 30 && kod <= 38) return alt_rzad2[kod - 30];
    if (kod >= 44 && kod <= 50) return alt_rzad3[kod - 44];
    return 0;
}

/* Klawisz tekstu: pierwszy znak po '~' (male litery); 0 - brak. */
static int klawisz_tekstu(const char *s)
{
    const char *t = s != NULL ? strchr(s, '~') : NULL;
    if (t == NULL || t[1] == '\0' || t[1] == '~') return 0;
    return tolower((unsigned char)t[1]);
}

int tvm_menu_litery(const struct tvm_menu *m, int nm, int c)
{
    int i;
    if (c == 0) return -1;
    c = tolower((unsigned char)c);
    for (i = 0; i < nm; i++)
        if (klawisz_tekstu(m[i].tytul) == c) return i;
    return -1;
}

static int pierwsza(const struct tvm_menu *mm)
{
    int i;
    for (i = 0; i < mm->n; i++)
        if (mm->poz[i].kod != TVM_SEPARATOR) return i;
    return 0;
}

static int ostatnia(const struct tvm_menu *mm)
{
    int i;
    for (i = mm->n - 1; i >= 0; i--)
        if (mm->poz[i].kod != TVM_SEPARATOR) return i;
    return 0;
}

void tvm_otworz(const struct tvm_menu *m, int nm, struct tvm_stan *s, int nr)
{
    if (nm <= 0) { s->menu = s->poz = 0; return; }
    s->menu = ((nr % nm) + nm) % nm;
    s->poz = pierwsza(&m[s->menu]);
}

/* Nastepna pozycja w kierunku d (+1/-1), z pominieciem separatorow. */
static void przesun(const struct tvm_menu *mm, struct tvm_stan *s, int d)
{
    int i, p = s->poz;
    if (mm->n <= 0) return;
    for (i = 0; i < mm->n; i++) {
        p = (p + d + mm->n) % mm->n;
        if (mm->poz[p].kod != TVM_SEPARATOR) { s->poz = p; return; }
    }
}

int tvm_klawisz(const struct tvm_menu *m, int nm, struct tvm_stan *s, int spec, int ch)
{
    const struct tvm_menu *mm;
    int i;
    if (nm <= 0) return TVM_ANULUJ;
    mm = &m[s->menu];
    if (spec) {
        switch (ch) {
        case LEFT: tvm_otworz(m, nm, s, s->menu - 1); return TVM_DALEJ;
        case FFR:  tvm_otworz(m, nm, s, s->menu + 1); return TVM_DALEJ;
        case UP:   przesun(mm, s, -1); return TVM_DALEJ;
        case DOWN: przesun(mm, s, +1); return TVM_DALEJ;
        case Home: s->poz = pierwsza(mm); return TVM_DALEJ;
        case End:  s->poz = ostatnia(mm); return TVM_DALEJ;
        case TVM_F10: return TVM_ANULUJ;
        default:
            i = tvm_menu_litery(m, nm, tvm_alt_litera(ch));
            if (i >= 0) tvm_otworz(m, nm, s, i);
            return TVM_DALEJ;
        }
    }
    if (ch == Esc) return TVM_ANULUJ;
    if (ch == CR || ch == NLCR) {
        if (mm->n <= 0 || mm->poz[s->poz].kod == TVM_SEPARATOR) return TVM_DALEJ;
        return mm->poz[s->poz].kod;
    }
    ch = tolower((unsigned char)ch);
    for (i = 0; i < mm->n; i++)
        if (mm->poz[i].kod != TVM_SEPARATOR && klawisz_tekstu(mm->poz[i].tekst) == ch) {
            s->poz = i;
            return mm->poz[i].kod;
        }
    return TVM_DALEJ;
}

int tvm_x(const struct tvm_menu *m, int nr)
{
    int i, x = 1;
    for (i = 0; i < nr; i++) x += tv_dl(m[i].tytul) + 4;
    return x;
}

#define TVM_MAX 16

void tvm_pasek(const struct tvm_menu *m, int nm, int aktywne)
{
    const char *t[TVM_MAX];
    int i;
    if (nm > TVM_MAX) nm = TVM_MAX;
    for (i = 0; i < nm; i++) t[i] = m[i].tytul;
    tv_menu(t, nm, aktywne);
}

/* Lista rozwinieta pod tytulem menu s->menu. */
static void rysuj_liste(const struct tvm_menu *m, const struct tvm_stan *s)
{
    const struct tvm_menu *mm = &m[s->menu];
    int i, dl_t = 0, dl_s = 0, w, xp, xm, yp = TV_Y0, ym;
    for (i = 0; i < mm->n; i++) {
        int t = tv_dl(mm->poz[i].tekst != NULL ? mm->poz[i].tekst : "");
        int k = mm->poz[i].skrot != NULL ? (int)strlen(mm->poz[i].skrot) : 0;
        if (t > dl_t) dl_t = t;
        if (k > dl_s) dl_s = k;
    }
    w = dl_t + (dl_s > 0 ? dl_s + 3 : 0) + 4;    /* ramka + odstepy */
    xp = tvm_x(m, s->menu) - 1;
    if (xp + w + 1 > MX_MAX - 1) xp = MX_MAX - 1 - w - 1;
    if (xp < 0) xp = 0;
    xm = xp + w - 1;
    ym = yp + mm->n + 1;
    for (i = yp + 1; i < ym; i++) term_printf(i, xp + 1, TV_MENU, "%*s", w - 2, "");
    ramka_pojedyncza(yp, xp, ym, xm, TV_MENU);
    for (i = 0; i < mm->n; i++) {
        const struct tvm_pozycja *p = &mm->poz[i];
        int y = yp + 1 + i, sel = i == s->poz;
        unsigned int at = sel ? TV_MENU_SEL : TV_MENU;
        if (p->kod == TVM_SEPARATOR) {
            term_znak(y, xp + 1, TZ_HLINE, w - 2, TV_MENU);
            continue;
        }
        term_printf(y, xp + 1, at, "%*s", w - 2, "");
        tv_tekst(y, xp + 2, p->tekst, at, sel ? TV_MENU_SEL : TV_MENU_KEY, dl_t);
        if (p->skrot != NULL)
            term_printf(y, xm - 1 - (int)strlen(p->skrot), at, "%s", p->skrot);
    }
    term_cien(yp, xp, ym, xm);
}

static void rysuj(const struct tvm_menu *m, int nm, const struct tvm_stan *s, void (*tlo)(void))
{
    if (tlo != NULL) tlo();
    tvm_pasek(m, nm, s->menu);
    rysuj_liste(m, s);
    term_flush();
}

int tvm_uruchom(const struct tvm_menu *m, int nm, int nr, void (*tlo)(void))
{
    struct tvm_stan s;
    time_t ostatnio = time(NULL);
    int ch, r;
    if (nm <= 0) return TVM_ANULUJ;
    tvm_otworz(m, nm, &s, nr);
    rysuj(m, nm, &s, tlo);
    for (;;) {
        ch = GET_char();
        if (ch < 0) {
            if (time(NULL) != ostatnio) {   /* zegar i kafelki pod menu */
                ostatnio = time(NULL);
                rysuj(m, nm, &s, tlo);
            }
            continue;
        }
        if (ch == SPEC) r = tvm_klawisz(m, nm, &s, 1, GET_char());
        else r = tvm_klawisz(m, nm, &s, 0, ch);
        if (r != TVM_DALEJ) return r;
        rysuj(m, nm, &s, tlo);
    }
}
