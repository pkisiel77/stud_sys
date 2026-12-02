/* login.c - ekran logowania przed pulpitem (opis: login.h) */
#include "blank/moje.h"
#include "core.h"
#include "loc.h"
#include "konta.h"
#include "login.h"

static const unsigned int LOG_BG    = TERM_WHITE | TERM_BLUE_BG;
static const unsigned int LOG_BAR   = TERM_BLACK | TERM_CYAN_BG;
static const unsigned int LOG_BOX   = TERM_BLACK | TERM_WHITE_BG;
static const unsigned int LOG_HEAD  = TERM_WHITE | MTERM_HILIGHT | TERM_BLUE_BG;
static const unsigned int LOG_FIELD = TERM_WHITE | TERM_BLUE_BG;
static const unsigned int LOG_SEL   = TERM_BLACK | TERM_YELLOW_BG;
static const unsigned int LOG_ERR   = TERM_WHITE | MTERM_HILIGHT | TERM_RED_BG;

#define LOG_W 52        /* szerokosc okna logowania */
#define LOG_H 11
#define LOG_FIELD_W (KONTO_LOGIN + 1)

int login_active = 0;

struct login_stan {
    char login[KONTO_LOGIN];
    char haslo[KONTO_HASLO];
    int pole;           /* 0 - operator, 1 - haslo */
    int proby;          /* nieudane proby */
    int blad;           /* != 0: pokaz komunikat o blednym hasle */
    int swieze;         /* pierwszy znak w polu zastepuje stara wartosc */
};

static void log_center(int y, int x, int w, unsigned int at, const char *text)
{
    int len = (int)strlen(text), pad;
    if (len > w) len = w;
    pad = (w - len) / 2;
    term_printf(y, x, at, "%*s%-*.*s", pad, "", w - pad, len, text);
}

/* Pole wpisu: tekst (albo gwiazdki) z kursorem '_' gdy aktywne. */
static void log_field(int y, int x, const char *label, const char *val, int ukryj, int akt)
{
    char buf[LOG_FIELD_W + 1];
    int i, n = (int)strlen(val);
    for (i = 0; i < n && i < LOG_FIELD_W - 1; i++) buf[i] = ukryj ? '*' : val[i];
    if (akt && i < LOG_FIELD_W) buf[i++] = '_';
    buf[i] = '\0';
    term_printf(y, x, LOG_BOX, "%-10s", label);
    term_printf(y, x + 10, akt ? LOG_SEL : LOG_FIELD, " %-*s", LOG_FIELD_W, buf);
}

static void log_draw(const struct login_stan *s, time_t now)
{
    static const char *dni[7] = {L_DESK_DAYS};
    struct tm *t = localtime(&now);
    char right[48], msg[64];
    int w = LOG_W, x, y, inner, y0;

    if (w > MX_MAX - 1) w = MX_MAX - 1;
    inner = w - 4;
    x = (MX_MAX + 1 - w) / 2;
    y0 = (MY_MAX + 1 - LOG_H) / 2;
    if (y0 < 2) y0 = 2;

    snprintf(right, sizeof(right), "%s %02d.%02d.%04d  %02d:%02d:%02d ",
             dni[t->tm_wday], t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
             t->tm_hour, t->tm_min, t->tm_sec);
    term_printf(0, 0, LOG_BAR, "%-*.*s", MX_MAX + 1, MX_MAX + 1, L_LOGIN_BAR);
    term_printf(0, MX_MAX + 1 - (int)strlen(right), LOG_BAR, "%s", right);

    for (y = y0; y < y0 + LOG_H; y++) term_printf(y, x, LOG_BOX, "%*s", w, "");
    ramka_graficzna(y0, x, y0 + LOG_H - 1, x + w - 1, LOG_BOX);
    term_printf(y0, x + 2, LOG_HEAD, "%s", L_LOGIN_TITLE);
    log_center(y0 + 2, x + 2, inner, LOG_BOX, L_LOGIN_WELCOME);
    log_field(y0 + 4, x + 4, L_LOGIN_USER, s->login, 0, s->pole == 0);
    log_field(y0 + 5, x + 4, L_LOGIN_PASS, s->haslo, 1, s->pole == 1);
    if (s->blad) {
        snprintf(msg, sizeof(msg), L_LOGIN_BAD, s->proby, LOGIN_PROBY);
        log_center(y0 + 7, x + 2, inner, LOG_ERR, msg);
    } else {
        log_center(y0 + 7, x + 2, inner, LOG_BOX, "");
    }
    log_center(y0 + 8, x + 2, inner, LOG_BOX, L_LOGIN_DEMO);
    term_printf(MY_MAX, 0, LOG_BAR, "%-*.*s", MX_MAX + 1, MX_MAX + 1, L_LOGIN_HELP);
}

static void log_dopisz(char *buf, int max, int ch)
{
    int n = (int)strlen(buf);
    if (n < max - 1) { buf[n] = (char)ch; buf[n + 1] = '\0'; }
}

static void log_usun(char *buf)
{
    int n = (int)strlen(buf);
    if (n > 0) buf[n - 1] = '\0';
}

/* Krotka przerwa z komunikatem (scheduler pracuje dalej). */
static void log_pauza(int sek)
{
    time_t koniec = time(NULL) + sek;
    term_flush();
    while (time(NULL) < koniec) GET_char();
}

int login_run(void)
{
    struct login_stan s;
    int key, rola = ROLA_BRAK, force = 1, last_w = -1, last_h = -1;
    time_t last = 0, now;

    memset(&s, 0, sizeof(s));
    snprintf(s.login, sizeof(s.login), "%s", "student");
    s.pole = 1;                     /* operator podpowiedziany - od razu haslo */
    login_active = 1;
    setcursor(nocursor);
    for (;;) {
        now = time(NULL);
        if (MX_MAX != last_w || MY_MAX != last_h) force = 1;
        if (force) {
            term_fill(LOG_BG);
            last_w = MX_MAX;
            last_h = MY_MAX;
        }
        if (force || now != last) {
            log_draw(&s, now);
            term_flush();
            last = now;
            force = 0;
        }
        key = GET_char();
        if (key < 0) continue;
        if (key == Esc) break;
        if (key == TAB) {
            s.pole ^= 1;
            s.swieze = 1;
        } else if (key == SPEC) {
            int scan = GET_char();
            if (scan != UP && scan != DOWN && scan != SHIFT_TAB) continue;
            s.pole ^= 1;
            s.swieze = 1;
        } else if (key == CR || key == NLCR) {
            if (s.pole == 0) {
                s.pole = 1;
                s.swieze = 1;
            } else if ((rola = konto_zaloguj(s.login, s.haslo)) != ROLA_BRAK) {
                break;
            } else {
                s.proby++;
                s.blad = 1;
                s.haslo[0] = '\0';
                if (s.proby >= LOGIN_PROBY) {
                    log_draw(&s, now);
                    log_center(MY_MAX, 0, MX_MAX + 1, LOG_ERR, L_LOGIN_LOCKED);
                    log_pauza(2);
                    break;
                }
            }
        } else if (key == BS) {
            log_usun(s.pole == 0 ? s.login : s.haslo);
            s.swieze = 0;
        } else if (key >= ' ' && key < 127) {
            char *buf = s.pole == 0 ? s.login : s.haslo;
            if (s.swieze) buf[0] = '\0';
            s.swieze = 0;
            log_dopisz(buf, s.pole == 0 ? (int)sizeof(s.login) : (int)sizeof(s.haslo), key);
        } else {
            continue;
        }
        force = 1;
    }
    memset(s.haslo, 0, sizeof(s.haslo));
    login_active = 0;
    term_fill(LOG_BG);
    setcursor(cursor);
    return rola;
}
