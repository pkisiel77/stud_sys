/* login.c - ekran logowania przed pulpitem (opis: login.h) */
#include "blank/moje.h"
#include "core.h"
#include "loc.h"
#include "konta.h"
#include "login.h"
#include "tv.h"
#include "tv_menu.h"

#define LOG_W 52        /* szerokosc dialogu logowania */
#define LOG_H 14
#define LOG_FIELD_W (KONTO_LOGIN + 3)
#define LOG_BTN_W 12
#define LOG_POLA 4          /* operator, haslo, OK, Anuluj */
#define LOG_POLE_OK 2
#define LOG_POLE_ANULUJ 3

int login_active = 0;

struct login_stan {
    char login[KONTO_LOGIN];
    char haslo[KONTO_HASLO];
    int pole;           /* fokus: 0 operator, 1 haslo, 2 OK, 3 Anuluj (Tab) */
    int proby;          /* nieudane proby */
    int blad;           /* != 0: pokaz komunikat o blednym hasle */
    int swieze;         /* pierwszy znak w polu zastepuje stara wartosc */
};

/* Etykieta i pole wpisu (haslo jako gwiazdki); etykieta aktywnego pola
   jasna, jak w dialogach Turbo Vision. */
static void log_field(int y, int x, const char *label, const char *val, int ukryj, int akt)
{
    char buf[LOG_FIELD_W + 1];
    int i, n = (int)strlen(val);
    for (i = 0; i < n && i < LOG_FIELD_W - 3; i++) buf[i] = ukryj ? '*' : val[i];
    buf[i] = '\0';
    term_printf(y, x, akt ? TV_DLG_KEY : TV_DLG, "%-11s", label);
    tv_pole(y, x + 11, LOG_FIELD_W, buf, akt);
}

/* Prostokat dialogu (wsp. lewego gornego rogu i szerokosc). */
static void log_geometria(int *y0, int *x, int *w)
{
    *w = LOG_W;
    if (*w > MX_MAX - 3) *w = MX_MAX - 3;
    *x = (MX_MAX - *w) / 2;
    *y0 = (MY_MAX + 1 - LOG_H) / 2;
    if (*y0 < TV_Y0 + 1) *y0 = TV_Y0 + 1;
}

static void log_status(void)
{
    const char *items[] = {L_LOGIN_ST_ESC, L_LOGIN_ST_ENTER, L_LOGIN_ST_TAB};
    tv_status(items, 3);
}

static void log_draw(const struct login_stan *s, time_t now)
{
    static const char *dni[7] = {L_DESK_DAYS};
    struct tm *t = localtime(&now);
    char right[48], msg[64];
    int w, x, y0, inner, bx;

    log_geometria(&y0, &x, &w);
    inner = w - 4;
    snprintf(right, sizeof(right), "%s %02d.%02d.%04d  %02d:%02d:%02d ",
             dni[t->tm_wday], t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
             t->tm_hour, t->tm_min, t->tm_sec);
    const char *menu[] = {L_LOGIN_MENU};
    tv_pasek_menu(L_LOGIN_BAR, right);
    tv_menu(menu, 1, 0);
    tv_pulpit(TV_Y0, MY_MAX - 1);
    tv_dialog(y0, x, y0 + LOG_H - 1, x + w - 1, L_LOGIN_TITLE);
    tv_srodek(y0 + 2, x + 2, inner, TV_DLG, L_LOGIN_WELCOME);
    log_field(y0 + 4, x + 4, L_LOGIN_USER, s->login, 0, s->pole == 0);
    log_field(y0 + 6, x + 4, L_LOGIN_PASS, s->haslo, 1, s->pole == 1);
    if (s->blad) {
        snprintf(msg, sizeof(msg), L_LOGIN_BAD, s->proby, LOGIN_PROBY);
        tv_srodek(y0 + 8, x + 2, inner, TV_DLG_ERR, msg);
    }
    tv_srodek(y0 + 9, x + 2, inner, TV_DLG, L_LOGIN_DEMO);
    bx = x + (w - 2 * LOG_BTN_W - 3) / 2;
    tv_przycisk(y0 + 11, bx, LOG_BTN_W, L_LOGIN_BTN_OK, s->pole == LOG_POLE_OK, 1, TV_DLG);
    tv_przycisk(y0 + 11, bx + LOG_BTN_W + 3, LOG_BTN_W, L_LOGIN_BTN_CANCEL,
                s->pole == LOG_POLE_ANULUJ, 0, TV_DLG);
    log_status();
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
            s.pole = (s.pole + 1) % LOG_POLA;
            s.swieze = 1;
        } else if (key == SPEC) {
            int scan = GET_char();
            if (scan == DOWN || scan == FFR) s.pole = (s.pole + 1) % LOG_POLA;
            else if (scan == UP || scan == LEFT || scan == SHIFT_TAB || scan == TVM_SHIFT_TAB)
                s.pole = (s.pole + LOG_POLA - 1) % LOG_POLA;
            else if (scan == TVM_ALT_F3) break;
            else continue;
            s.swieze = 1;
        } else if (key == CR || key == NLCR) {
            if (s.pole == LOG_POLE_ANULUJ) break;
            if (s.pole == 0) {
                s.pole = 1;
                s.swieze = 1;
            } else if ((rola = konto_zaloguj(s.login, s.haslo)) != ROLA_BRAK) {
                break;
            } else {
                s.proby++;
                s.blad = 1;
                s.haslo[0] = '\0';
                s.pole = 1;             /* z przycisku OK: z powrotem do hasla */
                if (s.proby >= LOGIN_PROBY) {
                    log_draw(&s, now);
                    tv_srodek(MY_MAX, 0, MX_MAX, TV_ALARM, L_LOGIN_LOCKED);
                    log_pauza(2);
                    break;
                }
            }
        } else if (key == BS && s.pole < LOG_POLE_OK) {
            log_usun(s.pole == 0 ? s.login : s.haslo);
            s.swieze = 0;
        } else if (key >= ' ' && key < 127 && s.pole < LOG_POLE_OK) {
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
    tv_tlo(L_TV_APP_TITLE);
    setcursor(cursor);
    return rola;
}
