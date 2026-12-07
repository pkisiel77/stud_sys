/* zad_dialog.c - builder zadan: dialog "Nowe zadanie" (opis: zad_dialog.h) */
#include <locale.h>
#include <time.h>
#include "blank/moje.h"
#include "loc.h"
#include "powiadom.h"
#include "tv.h"
#include "tv_menu.h"
#include "zad_dialog.h"

/* Wartosci pol wyboru - jak w pliku JSON (docs/zadania_json.md). */
static const char *const zd_typy[] = {"budzik", "czujnik", NULL};
static const char *const zd_przebiegi[] = {"sinus", "prostokat", "pila", "szum", NULL};
static const char zd_przebieg_kod[] = "sqwn";
static const char *const zd_tryby[] = {"staly", "seria", "jednorazowe", NULL};
static const char zd_tryb_kod[] = "pst";

static const char *const zd_etykiety[ZD_POL] = {L_ZD_LABELS};

/* Najwieksza dlugosc tekstu pola. */
static int zd_max(int pole)
{
    switch (pole) {
    case ZD_NAZWA: return ZAD_NAZWA - 1;
    case ZD_GODZ:  return 5;
    default:       return 12;
    }
}

static const char *const *zd_opcje(int pole)
{
    switch (pole) {
    case ZD_TYP:      return zd_typy;
    case ZD_PRZEBIEG: return zd_przebiegi;
    case ZD_TRYB:     return zd_tryby;
    default:          return NULL;
    }
}

static int zd_ile_opcji(const char *const *o)
{
    int n = 0;
    while (o[n] != NULL) n++;
    return n;
}

void zd_domyslne(struct zd_stan *s, int godz, int min)
{
    memset(s, 0, sizeof(*s));
    snprintf(s->tekst[ZD_GODZ], sizeof(s->tekst[0]), "%02d:%02d", godz, min);
    snprintf(s->tekst[ZD_CO_ILE], sizeof(s->tekst[0]), "2");
    snprintf(s->tekst[ZD_WYPRZ], sizeof(s->tekst[0]), "15");
    snprintf(s->tekst[ZD_AMPL], sizeof(s->tekst[0]), "10");
    snprintf(s->tekst[ZD_CZEST], sizeof(s->tekst[0]), "0.1");
    snprintf(s->tekst[ZD_OFFSET], sizeof(s->tekst[0]), "20");
    snprintf(s->tekst[ZD_PMIN], sizeof(s->tekst[0]), "12");
    snprintf(s->tekst[ZD_PMAX], sizeof(s->tekst[0]), "28");
    snprintf(s->tekst[ZD_INTERWAL], sizeof(s->tekst[0]), "1");
    snprintf(s->tekst[ZD_WYWOLAN], sizeof(s->tekst[0]), "10");
    snprintf(s->tekst[ZD_PRIOR], sizeof(s->tekst[0]), "100");
    snprintf(s->tekst[ZD_OPOZN], sizeof(s->tekst[0]), "0");
    s->fokus = ZD_NAZWA;
    s->swieze = 1;
}

int zd_widoczne(const struct zd_stan *s, int pole)
{
    int czujnik = s->wybor[ZD_TYP] == 1;
    if (pole == ZD_TYP || pole == ZD_NAZWA) return 1;
    if (pole >= ZD_GODZ && pole <= ZD_WYPRZ) return !czujnik;
    if (pole == ZD_WYWOLAN) return czujnik && zd_tryb_kod[s->wybor[ZD_TRYB]] == 's';
    return czujnik && pole < ZD_POL;
}

/* Nastepny (d = +1) / poprzedni (d = -1) element fokusu: widoczne pola
   i dwa przyciski. */
static void zd_przesun(struct zd_stan *s, int d)
{
    int n = ZD_POL + 2, f = s->fokus, i;
    for (i = 0; i < n; i++) {
        f = (f + d + n) % n;
        if (f >= ZD_POL || zd_widoczne(s, f)) break;
    }
    s->fokus = f;
    s->swieze = 1;
}

int zd_klawisz(struct zd_stan *s, int spec, int ch)
{
    int f = s->fokus;
    const char *const *opcje = f < ZD_POL ? zd_opcje(f) : NULL;
    if (spec) {
        switch (ch) {
        case DOWN: zd_przesun(s, +1); return 0;
        case UP: case TVM_SHIFT_TAB: zd_przesun(s, -1); return 0;
        case TVM_ALT_F3: return ZD_ANULUJ;
        case LEFT: case FFR:
            if (opcje != NULL) {
                int n = zd_ile_opcji(opcje);
                s->wybor[f] = (s->wybor[f] + (ch == FFR ? 1 : n - 1)) % n;
            } else if (f >= ZD_POL) {
                s->fokus = f == ZD_ZAPISZ ? ZD_ANULUJ : ZD_ZAPISZ;
            }
            return 0;
        default: return 0;
        }
    }
    if (ch == Esc) return ZD_ANULUJ;
    if (ch == TAB) { zd_przesun(s, +1); return 0; }
    if (ch == CR || ch == NLCR) {
        if (f == ZD_ZAPISZ || f == ZD_ANULUJ) return f;
        zd_przesun(s, +1);
        return 0;
    }
    if (f >= ZD_POL) return 0;
    if (opcje != NULL) {
        if (ch == ' ') s->wybor[f] = (s->wybor[f] + 1) % zd_ile_opcji(opcje);
        return 0;
    }
    if (ch == BS) {
        size_t n = strlen(s->tekst[f]);
        if (n > 0) s->tekst[f][n - 1] = '\0';
        s->swieze = 0;
    } else if (ch >= ' ' && ch < 127) {
        size_t n;
        if (s->swieze) s->tekst[f][0] = '\0';
        s->swieze = 0;
        n = strlen(s->tekst[f]);
        if ((int)n < zd_max(f)) { s->tekst[f][n] = (char)ch; s->tekst[f][n + 1] = '\0'; }
    }
    return 0;
}

/* Liczba z pola (przecinek albo kropka dziesietna). */
static int zd_liczba(struct zd_stan *s, int pole, double *out)
{
    char buf[ZAD_NAZWA], stare[64], *k, *end;
    const char *lc = setlocale(LC_NUMERIC, NULL);
    snprintf(buf, sizeof(buf), "%s", s->tekst[pole]);
    for (k = buf; *k; k++) if (*k == ',') *k = '.';
    snprintf(stare, sizeof(stare), "%s", lc != NULL ? lc : "C");
    setlocale(LC_NUMERIC, "C");
    *out = strtod(buf, &end);
    setlocale(LC_NUMERIC, stare);
    while (*end == ' ') end++;
    if (end == buf || *end != '\0') {
        snprintf(s->blad, sizeof(s->blad), L_ZD_ERR_NUM, zd_etykiety[pole]);
        s->fokus = pole;
        return 0;
    }
    return 1;
}

static int zd_calkowita(struct zd_stan *s, int pole, int *out)
{
    double v;
    if (!zd_liczba(s, pole, &v)) return 0;
    if (v < -2e9 || v > 2e9 || v != (double)(long)v) {
        snprintf(s->blad, sizeof(s->blad), L_ZD_ERR_INT, zd_etykiety[pole]);
        s->fokus = pole;
        return 0;
    }
    *out = (int)v;
    return 1;
}

static int zd_float(struct zd_stan *s, int pole, float *out)
{
    double v;
    if (!zd_liczba(s, pole, &v)) return 0;
    *out = (float)v;
    return 1;
}

int zd_do_def(struct zd_stan *s, struct zadanie_def *z)
{
    memset(z, 0, sizeof(*z));
    s->blad[0] = '\0';
    snprintf(z->nazwa, sizeof(z->nazwa), "%s", s->tekst[ZD_NAZWA]);
    if (s->wybor[ZD_TYP] == 0) {
        int g = -1, m = -1;
        char reszta;
        z->typ = ZAD_BUDZIK;
        if (sscanf(s->tekst[ZD_GODZ], "%d:%d%c", &g, &m, &reszta) != 2) {
            g = 99;                             /* walidacja zglosi zla godzine */
            m = 99;
        }
        z->p.budzik.godz = g;
        z->p.budzik.min = m;
        return zd_calkowita(s, ZD_CO_ILE, &z->p.budzik.co_ile) &&
               zd_calkowita(s, ZD_WYPRZ, &z->p.budzik.wyprzedz);
    }
    z->typ = ZAD_CZUJNIK;
    z->p.czujnik.przebieg = zd_przebieg_kod[s->wybor[ZD_PRZEBIEG]];
    z->h.tryb = zd_tryb_kod[s->wybor[ZD_TRYB]];
    z->h.wywolan = z->h.tryb == 't' ? 1 : -1;
    return zd_float(s, ZD_AMPL, &z->p.czujnik.amplituda) &&
           zd_float(s, ZD_CZEST, &z->p.czujnik.czestotliwosc) &&
           zd_float(s, ZD_OFFSET, &z->p.czujnik.offset) &&
           zd_float(s, ZD_PMIN, &z->p.czujnik.prog_min) &&
           zd_float(s, ZD_PMAX, &z->p.czujnik.prog_max) &&
           zd_calkowita(s, ZD_INTERWAL, &z->h.interwal) &&
           (z->h.tryb != 's' || zd_calkowita(s, ZD_WYWOLAN, &z->h.wywolan)) &&
           zd_calkowita(s, ZD_PRIOR, &z->h.priorytet) &&
           zd_calkowita(s, ZD_OPOZN, &z->h.opoznienie);
}

/* ---------------- rysowanie i petla --------------------------------- */

#define ZD_W        62
#define ZD_ETYKIETA 20

static void zd_rysuj(const struct zd_stan *s)
{
    int i, n = 0, w = ZD_W, h, xp, yp = TV_Y0, y, xf, wf, bx;
    for (i = 0; i < ZD_POL; i++) n += zd_widoczne(s, i);
    h = n + 5;                      /* ramka, pola, odstep, blad, przyciski, ramka */
    if (w > MX_MAX - 4) w = MX_MAX - 4;
    xp = (MX_MAX - w) / 2;
    xf = xp + 3 + ZD_ETYKIETA;
    wf = w - (xf - xp) - 3;
    tv_dialog(yp, xp, yp + h - 1, xp + w - 1, L_ZD_TITLE);
    for (i = 0, y = yp + 1; i < ZD_POL; i++) {
        const char *const *o = zd_opcje(i);
        int akt = s->fokus == i;
        if (!zd_widoczne(s, i)) continue;
        term_printf(y, xp + 3, akt ? TV_DLG_KEY : TV_DLG, "%-*.*s", ZD_ETYKIETA, ZD_ETYKIETA,
                    zd_etykiety[i]);
        if (o != NULL) {
            char buf[48];
            snprintf(buf, sizeof(buf), akt ? "< %s >" : "  %s", o[s->wybor[i]]);
            tv_pole(y, xf, wf, buf, 0);
        } else {
            tv_pole(y, xf, wf, s->tekst[i], akt);
        }
        y++;
    }
    if (s->blad[0] != '\0') tv_srodek(y + 1, xp + 2, w - 4, TV_DLG_ERR, s->blad);
    bx = xp + (w - 2 * 14 - 4) / 2;
    tv_przycisk(y + 2, bx, 14, L_ZD_BTN_SAVE, s->fokus == ZD_ZAPISZ, 1, TV_DLG);
    tv_przycisk(y + 2, bx + 18, 14, L_ZD_BTN_CANCEL, s->fokus == ZD_ANULUJ, 0, TV_DLG);
}

/* Bez "zadania[0]." na poczatku - w dialogu jest tylko jedno zadanie. */
static void zd_komunikat(struct zd_stan *s, const char *t)
{
    const char *p = strncmp(t, "zadania[0].", 11) == 0 ? t + 11 : t;
    snprintf(s->blad, sizeof(s->blad), "%.*s", (int)sizeof(s->blad) - 1, p);
}

static int zd_zapisz(struct zd_stan *s)
{
    struct zadanie_def z;
    struct zad_bledy bl;
    const char *plik = zadania_plik_sesji();
    if (!zd_do_def(s, &z)) return 0;
    if (zadania_dopisz(plik, &z, &bl) < 0) {
        zd_komunikat(s, bl.n > 0 ? bl.tekst[0] : "?");
        return 0;
    }
    zadania_uruchom(&z, 1, NULL);
    {
        /* katalog domowy jako "~" - krocej w dzienniku zdarzen */
        const char *home = getenv("HOME");
        size_t n = home != NULL ? strlen(home) : 0;
        char krotko[300];
        if (n > 1 && strncmp(plik, home, n) == 0 && plik[n] == '/')
            snprintf(krotko, sizeof(krotko), "~%.*s", (int)sizeof(krotko) - 2, plik + n);
        else
            snprintf(krotko, sizeof(krotko), "%.*s", (int)sizeof(krotko) - 1, plik);
        powiadom(POW_INFO, L_POW_ZAD_NOWE, z.nazwa, krotko);
    }
    return 1;
}

int zad_dialog_nowe(void (*tlo)(void))
{
    struct zd_stan s;
    time_t teraz = time(NULL) + 3600, ostatnio = 0;
    struct tm *t = localtime(&teraz);
    int ch, r, odswiez = 1;

    zd_domyslne(&s, t->tm_hour, t->tm_min);
    setcursor(nocursor);
    for (;;) {
        if (odswiez || time(NULL) != ostatnio) {
            ostatnio = time(NULL);
            if (tlo != NULL) tlo();
            zd_rysuj(&s);
            term_flush();
            odswiez = 0;
        }
        ch = GET_char();
        if (term_stop()) return 0;
        if (ch < 0) continue;
        if (ch == SPEC) r = zd_klawisz(&s, 1, GET_char());
        else r = zd_klawisz(&s, 0, ch);
        if (r == ZD_ANULUJ) return 0;
        if (r == ZD_ZAPISZ && zd_zapisz(&s)) return 1;
        odswiez = 1;
    }
}
