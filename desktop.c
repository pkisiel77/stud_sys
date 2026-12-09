/* desktop.c - pulpit: domyslny ekran startowy systemu (opis: desktop.h) */
#include "blank/moje.h"
#include "core.h"
#include "loc.h"
#include "scheduler.h"
#include "sys_rep.h"
#include "dek_budz.h"
#include "sensor_sim.h"
#include "desktop.h"
#include "sparkline.h"
#include "powiadom.h"
#include "rtlog.h"
#include "konta.h"
#include "ui_wpis.h"
#include "tv.h"
#include "tv_menu.h"
#include "zad_dialog.h"

#define DESK_MAX_WIDTH 100  /* szerzej nie rozciagamy kafelkow */
#define DESK_TILE_H    5    /* ramka + 3 wiersze tresci */
#define DESK_DLG_H     6    /* dialog aplikacji: ramka, odstep, przyciski, cien, opis, ramka */
#define DESK_BTN_W     18
/* wysokosc tresci: 2 wiersze kafelkow (z cieniem), odstep, panel z cieniem */
#define DESK_CONTENT_H (2 * (DESK_TILE_H + 1) + 1 + DESK_DLG_H + 1)

/* Kolory (tv.h): kafelki to niebieskie okna, aplikacje - czerwony panel
   wyrozniony z szarymi przyciskami. */
static const unsigned int DESK_TILE  = TV_WIN_PLAIN;
static const unsigned int DESK_ALARM = TV_ALARM;
static const unsigned int DESK_CHART = TV_WIN_CHART;
static const unsigned int DESK_NOTE  = TV_NOTE;

/* Okna pulpitu: kafelki 1-4 i panel aplikacji 5 (numer = Alt+nr). */
#define DESK_OKIEN     5
#define DESK_PANEL     4    /* indeks panelu aplikacji */
static int desk_okno = DESK_PANEL;          /* aktywne okno */
static int desk_ukryte[DESK_OKIEN];         /* zamkniete kafelki (Alt+F3) */
/* Enter na aktywnym kafelku: klawisz akcji kafelka */
static const int desk_okno_klawisz[DESK_PANEL] = {'n', 'h', 's', 'w'};

#define DESK_BANNER_SEC 8   /* jak dlugo baner zdarzenia zaslania pasek */
static int desk_banner = 0; /* != 0: pokazuj najnowsze zdarzenie na pasku */

int desktop_active = 0;
static time_t desk_start = 0;  /* poczatek pracy - do licznika czasu pracy */

/* ---------------- dane do kafelkow ---------------------------------- */

struct desk_info {
    int budz_count;             /* aktywne budziki */
    struct agenda *budz_next;   /* najblizszy budzik (NULL - brak) */
    float budz_left;            /* sekundy do najblizszego budzika */
    struct agenda *sensor;      /* dzialajacy czujnik IoT (NULL - brak) */
    struct sys_status_summary rt;
    int records;                /* zajete rekordy agendy */
};

static float desk_left(const struct agenda *A, time_t now)
{
    float left = A->delay - (float)(now - sek_akt);
    return left < 0.0f ? 0.0f : left;
}

static void desk_collect(struct desk_info *d, time_t now)
{
    int i;
    memset(d, 0, sizeof(*d));
    d->records = sys_status_snapshot(NULL, 0, &d->rt);
    for (i = 0; i < AG_SIZE; i++) {
        struct agenda *A = SysA[i];
        if (A == NULL || A->S == NULL) continue;
        if (A->number_of_calls == 0 && !agenda_oczekuje(A)) continue; /* wylaczone */
        if (A->S->decyzje == dec_budz) {
            float left = desk_left(A, now);
            d->budz_count++;
            if (d->budz_next == NULL || left < d->budz_left) {
                d->budz_next = A;
                d->budz_left = left;
            }
        } else if (A->S->decyzje == dec_sensor_sim && d->sensor == NULL) {
            d->sensor = A;
        }
    }
}

static void desk_hms(long total, char *buf, size_t n)
{
    if (total < 0) total = 0;
    snprintf(buf, n, "%02ld:%02ld:%02ld", total / 3600L, (total % 3600L) / 60L, total % 60L);
}

/* ---------------- rysowanie ----------------------------------------- */

/* Kafelek: nieaktywne okno z tytulem, 3 wiersze tresci (line_attr != 0
   nadpisuje kolor wiersza, np. alarm). */
static void desk_tile(int nr, int y, int x, int w, const char *title, char lines[3][160],
                      const unsigned int line_attr[3])
{
    int i, inner = w - 4;
    if (desk_ukryte[nr]) return;
    tv_okno(y, x, y + DESK_TILE_H - 1, x + w - 1, title, nr + 1, desk_okno == nr, DESK_TILE);
    for (i = 0; i < 3; i++)
        term_printf(y + 1 + i, x + 2, line_attr[i] ? line_attr[i] : DESK_TILE,
                    "%-*.*s", inner, inner, lines[i]);
}

static void desk_top_bar(time_t now)
{
    static const char *dni[7] = {L_DESK_DAYS};
    char right[128];
    struct tm *t = localtime(&now);
    snprintf(right, sizeof(right), L_DESK_BAR_RIGHT, konto_operator(),
             dni[t->tm_wday], t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
             t->tm_hour, t->tm_min, t->tm_sec);
    tv_pasek_menu(L_DESK_TITLE, right);
    if (powiadom_nieprzeczytane() > 0) {
        char nowe[24];
        snprintf(nowe, sizeof(nowe), L_DESK_NEW, powiadom_nieprzeczytane());
        term_printf(0, MX_MAX - (int)strlen(right) - (int)strlen(nowe) - 1,
                    TV_BAR_ALARM, "%s", nowe);
    }
}

/* Najnowsze zdarzenie, gdy baner ma byc widoczny; inaczej NULL. */
static const struct pow_zdarzenie *desk_banner_event(time_t now)
{
    const struct pow_zdarzenie *z = powiadom_zdarzenie(0);
    if (!desk_banner || z == NULL || now - z->czas >= DESK_BANNER_SEC) return NULL;
    return z;
}

/* Status line: baner najnowszego zdarzenia albo klawisze. */
static void desk_bottom_bar(time_t now, int n)
{
    const struct pow_zdarzenie *z = desk_banner_event(now);
    char line[160], apps[32];
    if (z == NULL) {
        const char *items[] = {L_DESK_ST_ESC, L_DESK_ST_HELP, L_DESK_ST_MENU, L_DESK_ST_WINDOW, apps,
                               L_DESK_ST_TAB, L_DESK_ST_ENTER, L_DESK_ST_NEW,
                               L_DESK_ST_EVENTS, L_DESK_ST_LOGOUT};
        snprintf(apps, sizeof(apps), L_DESK_ST_APPS, n);
        tv_status(items, (int)(sizeof(items) / sizeof(items[0])));
        return;
    }
    {
        struct tm *t = localtime(&z->czas);
        snprintf(line, sizeof(line), " [!] %02d:%02d:%02d  %s%s", t->tm_hour, t->tm_min,
                 t->tm_sec, z->tekst, L_DESK_BANNER_MORE);
    }
    term_printf(MY_MAX, 0, z->rodzaj == POW_ALARM ? DESK_ALARM : DESK_NOTE,
                "%-*.*s", MX_MAX, MX_MAX, line);
}

/* Wykres ostatnich pomiarow czujnika w wierszu kafelka; probki poza
   progami alarmu na czerwono. Skala obejmuje progi i zakres pomiarow. */
static void desk_sensor_chart(int y, int x, int w, const struct agenda *A)
{
    float v[HIST_MAX], lo, hi;
    char line[HIST_MAX + 1];
    const struct sensor_sim *S = (const struct sensor_sim *)A->data;
    int i, n;

    term_printf(y, x, DESK_TILE, "%*s", w, "");
    if (w > HIST_MAX) w = HIST_MAX;
    n = sensor_sim_history(A, v, w);
    if (n == 0) {
        term_printf(y, x, DESK_TILE, "%-*.*s", w, w, L_DESK_IOT_WAIT);
        return;
    }
    lo = S->thr_min < A->rt.val_min ? S->thr_min : A->rt.val_min;
    hi = S->thr_max > A->rt.val_max ? S->thr_max : A->rt.val_max;
    sparkline(v, n, lo, hi, line);
    for (i = 0; i < n; i++) {
        char c[2] = {line[i], 0};
        int out = v[i] > S->thr_max || v[i] < S->thr_min;
        term_printf(y, x + i, out ? DESK_ALARM : DESK_CHART, "%s", c);
    }
}

static void desk_tiles(int y, int x0, int width, const struct desk_info *d, time_t now)
{
    char l[3][160];  /* z zapasem: nazwa budzika ma do 77 znakow */
    unsigned int a[3];
    char buf[24];
    int tw = (width - 2) / 2;           /* dwa kafelki w wierszu, odstep 2 */
    int x1 = x0 + tw + 2;

    /* Budziki */
    memset(a, 0, sizeof(a));
    snprintf(l[0], sizeof(l[0]), L_DESK_BUDZ_COUNT, d->budz_count);
    if (d->budz_next != NULL) {
        struct budzik *B = (struct budzik *)d->budz_next->data;
        desk_hms((long)(d->budz_left + 0.5f), buf, sizeof(buf));
        snprintf(l[1], sizeof(l[1]), L_DESK_BUDZ_NEXT, B->godz, B->min, B->nazwa);
        snprintf(l[2], sizeof(l[2]), L_DESK_BUDZ_LEFT, buf);
    } else {
        snprintf(l[1], sizeof(l[1]), "%s", L_DESK_BUDZ_NONE);
        snprintf(l[2], sizeof(l[2]), "%s", L_DESK_BUDZ_HINT);
    }
    desk_tile(0, y, x0, tw, L_DESK_TILE_BUDZ, l, a);

    /* Harmonogram RT */
    memset(a, 0, sizeof(a));
    snprintf(l[0], sizeof(l[0]), L_DESK_RT_ACTIVE, d->rt.active, d->records);
    snprintf(l[1], sizeof(l[1]), L_DESK_RT_QUEUE, d->rt.queued);
    snprintf(l[2], sizeof(l[2]), L_DESK_RT_ALARMS, d->rt.alarms);
    if (d->rt.alarms > 0) a[2] = DESK_ALARM;
    desk_tile(1, y, x1, width - tw - 2, L_DESK_TILE_RT, l, a);

    y += DESK_TILE_H + 1;

    /* Czujnik IoT */
    memset(a, 0, sizeof(a));
    if (d->sensor != NULL) {
        const struct rt_data *r = &d->sensor->rt;
        const struct sensor_sim *S = (const struct sensor_sim *)d->sensor->data;
        snprintf(l[0], sizeof(l[0]), L_DESK_IOT_VALUE, r->value,
                 r->alarm == RT_ALARM_OK ? L_DESK_IOT_OK : L_DESK_IOT_ALARM);
        if (r->alarm != RT_ALARM_OK) a[0] = DESK_ALARM;
        l[1][0] = '\0';
        snprintf(l[2], sizeof(l[2]), L_DESK_IOT_RANGE, r->val_min, r->val_max,
                 S->thr_min, S->thr_max);
    } else {
        snprintf(l[0], sizeof(l[0]), "%s", L_DESK_IOT_OFF);
        snprintf(l[1], sizeof(l[1]), "%s", L_DESK_IOT_HINT);
        l[2][0] = '\0';
    }
    desk_tile(2, y, x0, tw, L_DESK_TILE_IOT, l, a);
    if (d->sensor != NULL && !desk_ukryte[2]) desk_sensor_chart(y + 2, x0 + 2, tw - 4, d->sensor);

    /* System */
    memset(a, 0, sizeof(a));
    desk_hms((long)(now - desk_start), buf, sizeof(buf));
    snprintf(l[0], sizeof(l[0]), L_DESK_SYS_USER, konto_operator(),
             konto_nazwa_roli(konto_rola()));
    snprintf(l[1], sizeof(l[1]), L_DESK_SYS_UPTIME, buf);
    snprintf(l[2], sizeof(l[2]), L_DESK_SYS_NODE, (int)NODE_NO, Liczba_opcji, lwmall);
    desk_tile(3, y, x1, width - tw - 2, L_DESK_TILE_SYS, l, a);
}

/* Dialog aplikacji: przycisk na kazda aplikacje, pod nimi opis wybranej. */
static void desk_icons(int y, int x0, int width, const struct desktop_app apps[],
                       int n, int sel)
{
    int i, gap, x, w = DESK_BTN_W, inner = width - 4;
    char label[48];
    if (n <= 0) return;
    tv_panel(y, x0, y + DESK_DLG_H - 1, x0 + width - 1,
             konto_rola() == ROLA_ADMIN ? L_DESK_APPS_ADMIN : L_DESK_APPS,
             DESK_PANEL + 1, desk_okno == DESK_PANEL);
    gap = (inner - n * (w + 1)) / (n + 1);
    if (gap < 1) { gap = 1; w = (inner - (n + 1)) / n - 1; }
    for (i = 0, x = x0 + 2 + gap; i < n; i++, x += w + 1 + gap) {
        /* za dluga etykieta: obcieta, numer zostaje */
        snprintf(label, sizeof(label), "~%d~ %.*s", i + 1, w - 4 > 0 ? w - 4 : 0, apps[i].label);
        tv_przycisk(y + 2, x, w, label, i == sel && desk_okno == DESK_PANEL, 0, TV_ACC);
    }
    if (sel >= 0 && sel < n) {
        char opis[200];
        snprintf(opis, sizeof(opis), L_DESK_SELECTED, apps[sel].descr);
        term_printf(y + 4, x0 + 2, TV_ACC, "%-*.*s", inner, inner, opis);
    }
}

/* ---------------- menu (tv_menu.h) ---------------------------------- */

/* Kody pozycji menu: klawisze akcji pulpitu (jak nacisniete) albo okna
   pomocy. */
#define DESK_KOD_HELP  0x1001
#define DESK_KOD_ABOUT 0x1002
#define DESK_KOD_NEXT  0x1003
#define DESK_KOD_PREV  0x1004
#define DESK_KOD_CLOSE 0x1005
#define DESK_KOD_ALL   0x1006
#define DESK_KOD_OKNO  0x1010   /* + indeks okna */
#define DESK_MENU_N    5
#define DESK_APPS_MAX  9

static const struct tvm_pozycja desk_m_system[] = {
    {L_DESK_MI_NEW, "N", 'n'},
    {L_DESK_MI_TASK, "J", 'j'},
    {L_DESK_MI_SENSOR, "S", 's'},
    {NULL, NULL, TVM_SEPARATOR},
    {L_DESK_MI_LOGOUT, "W", 'w'},
    {L_DESK_MI_QUIT, "Esc", Esc},
};
static const struct tvm_pozycja desk_m_view[] = {
    {L_DESK_MI_EVENTS, "Z", 'z'},
    {L_DESK_MI_RTLOG, "H", 'h'},
    {NULL, NULL, TVM_SEPARATOR},
    {L_DESK_MI_REFRESH, "R", 'r'},
};
static const struct tvm_pozycja desk_m_window[] = {
    {L_DESK_MI_NEXT, "F6", DESK_KOD_NEXT},
    {L_DESK_MI_PREV, "Shift-F6", DESK_KOD_PREV},
    {L_DESK_MI_CLOSE, "Alt-F3", DESK_KOD_CLOSE},
    {L_DESK_MI_ALL, NULL, DESK_KOD_ALL},
    {NULL, NULL, TVM_SEPARATOR},
    {L_DESK_WIN_1, "Alt-1", DESK_KOD_OKNO + 0},
    {L_DESK_WIN_2, "Alt-2", DESK_KOD_OKNO + 1},
    {L_DESK_WIN_3, "Alt-3", DESK_KOD_OKNO + 2},
    {L_DESK_WIN_4, "Alt-4", DESK_KOD_OKNO + 3},
    {L_DESK_WIN_5, "Alt-5", DESK_KOD_OKNO + 4},
};
static const struct tvm_pozycja desk_m_help[] = {
    {L_DESK_MI_KEYS, "F1", DESK_KOD_HELP},
    {L_DESK_MI_ABOUT, NULL, DESK_KOD_ABOUT},
};
static struct tvm_pozycja desk_m_apps[DESK_APPS_MAX];
static char desk_m_apps_txt[DESK_APPS_MAX][48];
static struct tvm_menu desk_menu[DESK_MENU_N];
static int desk_nm = 0;     /* 0 - menu jeszcze nie zbudowane */

#define DESK_N(t) ((int)(sizeof(t) / sizeof(t[0])))

/* Menu Aplikacje zalezy od listy aplikacji (rola operatora). */
static void desk_menu_buduj(const struct desktop_app apps[], int n)
{
    int i;
    if (n > DESK_APPS_MAX) n = DESK_APPS_MAX;
    for (i = 0; i < n; i++) {
        snprintf(desk_m_apps_txt[i], sizeof(desk_m_apps_txt[i]), "~%d~ %s", i + 1, apps[i].label);
        desk_m_apps[i].tekst = desk_m_apps_txt[i];
        desk_m_apps[i].skrot = NULL;
        desk_m_apps[i].kod = '1' + i;
    }
    desk_menu[0] = (struct tvm_menu){L_DESK_M_SYSTEM, desk_m_system, DESK_N(desk_m_system)};
    desk_menu[1] = (struct tvm_menu){L_DESK_M_APPS, desk_m_apps, n};
    desk_menu[2] = (struct tvm_menu){L_DESK_M_VIEW, desk_m_view, DESK_N(desk_m_view)};
    desk_menu[3] = (struct tvm_menu){L_DESK_M_WINDOW, desk_m_window, DESK_N(desk_m_window)};
    desk_menu[4] = (struct tvm_menu){L_DESK_M_HELP, desk_m_help, DESK_N(desk_m_help)};
    desk_nm = DESK_MENU_N;
}

/* Rysuje caly pulpit (bez term_flush). */
static void desk_draw(const struct desktop_app apps[], int n, int sel, time_t now)
{
    struct desk_info d;
    int width = MX_MAX + 1 - 4, x0 = 2, y;
    if (width > DESK_MAX_WIDTH) width = DESK_MAX_WIDTH;
    x0 = (MX_MAX + 1 - width) / 2;

    desk_collect(&d, now);
    desk_top_bar(now);
    if (desk_nm > 0) tvm_pasek(desk_menu, desk_nm, -1);
    tv_pulpit(TV_Y0, MY_MAX - 1);
    /* tresc (kafelki, odstep, ikony z opisem) wysrodkowana w pionie */
    y = TV_Y0 + (MY_MAX - TV_Y0 - DESK_CONTENT_H) / 2;
    if (y < TV_Y0 + 1) y = TV_Y0 + 1;
    desk_tiles(y, x0, width, &d, now);
    y += 2 * (DESK_TILE_H + 1) + 1;
    desk_icons(y, x0, width, apps, n, sel);
    desk_bottom_bar(now, n);
}

static void desk_render(const struct desktop_app apps[], int n, int sel, time_t now)
{
    desk_draw(apps, n, sel, now);
    term_flush();
}

/* Stan pulpitu dla desk_tlo() - tla formularza budzika otwartego z pulpitu. */
static const struct desktop_app *desk_apps_cur;
static int desk_n_cur, desk_sel_cur;

static void desk_tlo(void)
{
    desk_draw(desk_apps_cur, desk_n_cur, desk_sel_cur, time(NULL));
}

/* Okno dziennika zdarzen nad pulpitem (odswiezanym pod spodem). */
static void desk_events_draw(int wymus)
{
    static time_t ostatnio = 0;
    char rows[POW_MAX][POW_TEXT + 16];
    char *w[POW_MAX + 1];
    time_t now = time(NULL);
    int i, n, width, xp, yp;

    if (!wymus && now == ostatnio) return;
    ostatnio = now;
    desk_draw(desk_apps_cur, desk_n_cur, desk_sel_cur, now);
    n = powiadom_liczba();
    if (n > MY_MAX - 7) n = MY_MAX - 7;
    for (i = 0; i < n; i++) {
        const struct pow_zdarzenie *z = powiadom_zdarzenie(i);
        struct tm *t = localtime(&z->czas);
        snprintf(rows[i], sizeof(rows[i]), "%s %02d:%02d:%02d  %s",
                 z->rodzaj == POW_ALARM ? "!" : " ",
                 t->tm_hour, t->tm_min, t->tm_sec, z->tekst);
        w[i] = rows[i];
    }
    if (n == 0) { snprintf(rows[0], sizeof(rows[0]), "%s", L_DESK_EVENTS_NONE); w[0] = rows[0]; n = 1; }
    w[n] = "<Esc>";
    width = MX_MAX - 7;
    if (width > POW_TEXT + 14) width = POW_TEXT + 14;
    xp = (MX_MAX + 1 - width) / 2;
    yp = TV_Y0 + 1;
    ui_rysuj_okno(yp, xp, yp + n + 2, xp + width, L_DESK_EVENTS, w, n + 1, -1, 2);
    term_flush();
}

static void desk_events(const struct desktop_app apps[], int n, int sel)
{
    int ch;
    desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;
    desk_banner = 0;
    ch = ui_czekaj_klawisz(desk_events_draw);
    if (ch == SPEC) GET_char();  /* kod klawisza specjalnego */
    powiadom_przeczytane();
}

/* Okno dziennika harmonogramu RT (rtlog.h) nad pulpitem. */
static void desk_rtlog_draw(int wymus)
{
    static const char *rodzaj[4] = {L_DESK_RTLOG_KINDS};
    static time_t ostatnio = 0;
    char rows[RTLOG_MAX + 1][RTLOG_NAME + 64];
    char *w[RTLOG_MAX + 2];
    time_t now = time(NULL);
    int i, n, width, xp, yp;

    if (!wymus && now == ostatnio) return;
    ostatnio = now;
    desk_draw(desk_apps_cur, desk_n_cur, desk_sel_cur, now);
    snprintf(rows[0], sizeof(rows[0]), L_DESK_RTLOG_HEAD, rtlog_suma(RTLOG_DODANO),
             rtlog_suma(RTLOG_KOLEJKA), rtlog_suma(RTLOG_USUNIETO));
    w[0] = rows[0];
    n = rtlog_liczba();
    if (n > MY_MAX - 8) n = MY_MAX - 8;
    if (n < 0) n = 0;
    for (i = 0; i < n; i++) {
        const struct rtlog_wpis *e = rtlog_wpis(i);
        struct tm *t = localtime(&e->czas);
        int k = e->rodzaj >= 0 && e->rodzaj < 4 ? e->rodzaj : 3;
        char ile[16] = "";
        if (e->ile > 1) snprintf(ile, sizeof(ile), " x%u", e->ile);
        snprintf(rows[i + 1], sizeof(rows[i + 1]), "%02d:%02d:%02d  %s  %-*s p%-3d%s",
                 t->tm_hour, t->tm_min, t->tm_sec, rodzaj[k], RTLOG_NAME - 1, e->nazwa,
                 e->prior, ile);
        w[i + 1] = rows[i + 1];
    }
    if (n == 0) {
        snprintf(rows[1], sizeof(rows[1]), "%s", L_DESK_RTLOG_NONE);
        w[1] = rows[1];
        n = 1;
    }
    w[n + 1] = "<Esc>";
    width = 60;
    if (width > MX_MAX - 7) width = MX_MAX - 7;
    xp = (MX_MAX + 1 - width) / 2;
    yp = TV_Y0 + 1;
    ui_rysuj_okno(yp, xp, yp + n + 3, xp + width, L_DESK_RTLOG, w, n + 2, -1, 2);
    term_flush();
}

static void desk_rtlog(const struct desktop_app apps[], int n, int sel)
{
    int ch;
    desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;
    ch = ui_czekaj_klawisz(desk_rtlog_draw);
    if (ch == SPEC) GET_char();
}

/* Okno z tekstem (pomoc, o programie) nad pulpitem odswiezanym pod spodem. */
static const char *desk_tekst_tytul;
static const char *const *desk_tekst_w;
static int desk_tekst_n;

static void desk_tekst_draw(int wymus)
{
    static time_t ostatnio = 0;
    char *w[16];
    time_t now = time(NULL);
    int i, n = desk_tekst_n, width = 0, xp, yp = TV_Y0 + 1;

    if (!wymus && now == ostatnio) return;
    ostatnio = now;
    desk_draw(desk_apps_cur, desk_n_cur, desk_sel_cur, now);
    if (n > 14) n = 14;
    for (i = 0; i < n; i++) {
        w[i] = (char *)desk_tekst_w[i];
        if ((int)strlen(w[i]) > width) width = (int)strlen(w[i]);
    }
    w[n] = "<Esc>";
    width += 5;
    if (width > MX_MAX - 7) width = MX_MAX - 7;
    xp = (MX_MAX + 1 - width) / 2;
    ui_rysuj_okno(yp, xp, yp + n + 2, xp + width, (char *)desk_tekst_tytul, w, n + 1, -1, 2);
    term_flush();
}

static void desk_tekst(const char *tytul, const char *const w[], int n)
{
    int ch;
    desk_tekst_tytul = tytul;
    desk_tekst_w = w;
    desk_tekst_n = n;
    ch = ui_czekaj_klawisz(desk_tekst_draw);
    if (ch == SPEC) GET_char();
}

static void desk_help(void)
{
    static const char *const w[] = {L_DESK_HELP_LINES};
    desk_tekst(L_DESK_HELP_TITLE, w, DESK_N(w));
}

static void desk_about(void)
{
    static const char *const w[] = {L_DESK_ABOUT_LINES};
    desk_tekst(L_DESK_ABOUT_TITLE, w, DESK_N(w));
}

/* ---------------- okna pulpitu -------------------------------------- */

/* Nastepne (d = +1) albo poprzednie (d = -1) widoczne okno. */
static void desk_okno_przesun(int d)
{
    int i, o = desk_okno;
    for (i = 0; i < DESK_OKIEN; i++) {
        o = (o + d + DESK_OKIEN) % DESK_OKIEN;
        if (!desk_ukryte[o]) { desk_okno = o; return; }
    }
}

/* Okno nr (0..4) - pokazane, jesli bylo zamkniete, i aktywne. */
static void desk_okno_aktywuj(int nr)
{
    if (nr < 0 || nr >= DESK_OKIEN) return;
    desk_ukryte[nr] = 0;
    desk_okno = nr;
}

/* Alt+F3: zamyka aktywny kafelek (panelu aplikacji sie nie zamyka). */
static void desk_okno_zamknij(void)
{
    if (desk_okno == DESK_PANEL) return;
    desk_ukryte[desk_okno] = 1;
    desk_okno_przesun(+1);
}

/* Klawisze okien; obsluzony -> 1. */
static int desk_okno_klawisz_spec(int kod)
{
    switch (kod) {
    case TVM_F6:       desk_okno_przesun(+1); return 1;
    case TVM_SHIFT_F6: desk_okno_przesun(-1); return 1;
    case TVM_ALT_F3:   desk_okno_zamknij(); return 1;
    default:
        if (tvm_alt_cyfra(kod) >= 1 && tvm_alt_cyfra(kod) <= DESK_OKIEN) {
            desk_okno_aktywuj(tvm_alt_cyfra(kod) - 1);
            return 1;
        }
        return 0;
    }
}

/* Kody menu Okno; obsluzony -> 1. */
static int desk_okno_kod_menu(int kod)
{
    int i;
    switch (kod) {
    case DESK_KOD_NEXT:  desk_okno_przesun(+1); return 1;
    case DESK_KOD_PREV:  desk_okno_przesun(-1); return 1;
    case DESK_KOD_CLOSE: desk_okno_zamknij(); return 1;
    case DESK_KOD_ALL:
        for (i = 0; i < DESK_OKIEN; i++) desk_ukryte[i] = 0;
        return 1;
    default:
        if (kod >= DESK_KOD_OKNO && kod < DESK_KOD_OKNO + DESK_OKIEN) {
            desk_okno_aktywuj(kod - DESK_KOD_OKNO);
            return 1;
        }
        return 0;
    }
}

/* Dialog "Zakonczyc prace?" (Tak/Nie); po przerwaniu (SIGINT/SIGTERM)
   bez pytania. */
static int desk_potwierdz_koniec(void)
{
    static const char *const linie[] = {L_DESK_QUIT_Q};
    static const char *const przyciski[] = {L_BTN_YES, L_BTN_NO};
    if (term_stop()) return 1;
    return tvd_pytanie(L_DESK_QUIT_TITLE, linie, 1, przyciski, 2, 0, desk_tlo) == 0;
}

/* Szybkie akcje: klawisz obsluzony -> 1, wylogowanie -> DESKTOP_LOGOUT. */
static int desk_action(int key, const struct desktop_app apps[], int n, int sel)
{
    switch (key) {
    case 'n': case 'N':
        desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;
        budz_nowy_na_tle(desk_tlo);
        setcursor(nocursor);
        return 1;
    case 'j': case 'J':
        desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;
        zad_dialog_nowe(desk_tlo);
        setcursor(nocursor);
        return 1;
    case 's': case 'S':
        if (sensor_sim_stop_demo() == 0) sensor_sim_start_demo();
        return 1;
    case 'z': case 'Z':
        desk_events(apps, n, sel);
        return 1;
    case 'h': case 'H':
        desk_rtlog(apps, n, sel);
        return 1;
    case 'w': case 'W':
        return DESKTOP_LOGOUT;
    case 'r': case 'R':
        return 1;
    default:
        return 0;
    }
}

/* ---------------- petla pulpitu ------------------------------------- */

int desktop_run(const struct desktop_app apps[], int n, int sel)
{
    int key, force = 1, last_w = -1, last_h = -1, result = -1;
    time_t last = 0, now;
    unsigned seq = powiadom_numer();

    if (desk_start == 0) desk_start = time(NULL);
    if (sel < 0 || sel >= n) sel = 0;
    desk_menu_buduj(apps, n);
    desktop_active = 1;
    setcursor(nocursor);
    for (;;) {
        now = time(NULL);
        if (MX_MAX != last_w || MY_MAX != last_h) force = 1;
        if (powiadom_numer() != seq) {
            /* nowe zdarzenie: baner na pasku; pelne przerysowanie, bo okno
               budzika (budz_main) moglo zostac na ekranie */
            seq = powiadom_numer();
            desk_banner = 1;
            force = 1;
        }
        if (force) {
            last_w = MX_MAX;
            last_h = MY_MAX;
        }
        if (force || now != last) {
            desk_render(apps, n, sel, now);
            last = now;
            force = 0;
        }

        key = GET_char();
        if (key < 0) continue;
        desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;  /* tlo menu i dialogow */
        if (desk_banner_event(now) != NULL) {
            /* klawisz chowa baner; Esc tylko go chowa, nie konczy pracy */
            desk_banner = 0;
            force = 1;
            if (key == Esc) continue;
        }
        if (key == SPEC) {
            int kod = GET_char(), nr = -1;
            if (kod == TVM_F10) nr = 0;
            else if (tvm_alt_litera(kod)) nr = tvm_menu_litery(desk_menu, desk_nm, tvm_alt_litera(kod));
            if (kod == TVM_F1) { desk_help(); force = 1; continue; }
            if (desk_okno_klawisz_spec(kod)) { force = 1; continue; }
            if (nr >= 0) {
                key = tvm_uruchom(desk_menu, desk_nm, nr, desk_tlo);
                force = 1;
                if (key == DESK_KOD_HELP) { desk_help(); continue; }
                if (key == DESK_KOD_ABOUT) { desk_about(); continue; }
                if (desk_okno_kod_menu(key)) continue;
                if (key < 0) continue;      /* menu zamkniete bez wyboru */
                /* kod pozycji: dalej jak nacisniety klawisz */
            } else {
                if (desk_okno != DESK_PANEL) continue;  /* strzalki: przyciski panelu */
                switch (kod) {
                case LEFT:
                case UP:   sel = (sel + n - 1) % n; break;
                case FFR:
                case DOWN: sel = (sel + 1) % n; break;
                case Home: sel = 0; break;
                case End:  sel = n - 1; break;
                default:   continue;
                }
                desk_render(apps, n, sel, now);
                continue;
            }
        }
        if (key == Esc) {
            if (desk_potwierdz_koniec()) break;
            force = 1;
            continue;
        }
        if (key == CR || key == NLCR) {
            if (desk_okno == DESK_PANEL) { result = sel; break; }
            key = desk_okno_klawisz[desk_okno];     /* akcja kafelka */
        }
        if (key >= '1' && key < '1' + n) { result = key - '1'; break; }
        if (key == TAB) {
            if (desk_okno == DESK_PANEL) sel = (sel + 1) % n;
            else desk_okno_przesun(+1);
            force = 1;
            continue;
        }
        {
            int a = desk_action(key, apps, n, sel);
            if (a == DESKTOP_LOGOUT) { result = DESKTOP_LOGOUT; break; }
            if (a) { force = 1; continue; }
        }
    }
    desktop_active = 0;
    tv_tlo(L_TV_APP_TITLE); /* aplikacje rysuja okna na pustym pulpicie */
    setcursor(cursor);
    return result;
}
