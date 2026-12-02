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

#define DESK_MAX_WIDTH 100  /* szerzej nie rozciagamy kafelkow */
#define DESK_TILE_H    5    /* ramka + 3 wiersze tresci */
#define DESK_ICON_H    5
#define DESK_ICON_W    18
/* wysokosc tresci: 2 wiersze kafelkow, odstep, naglowek, ikony, opis */
#define DESK_CONTENT_H (2 * (DESK_TILE_H + 1) + 1 + 1 + DESK_ICON_H + 2)

static const unsigned int DESK_BG    = TERM_WHITE | TERM_BLUE_BG;
static const unsigned int DESK_BAR   = TERM_BLACK | TERM_CYAN_BG;
static const unsigned int DESK_TILE  = TERM_BLACK | TERM_WHITE_BG;
static const unsigned int DESK_HEAD  = TERM_WHITE | MTERM_HILIGHT | TERM_BLUE_BG;
static const unsigned int DESK_ALARM = TERM_WHITE | MTERM_HILIGHT | TERM_RED_BG;
static const unsigned int DESK_ICON  = TERM_WHITE | TERM_CYAN_BG;
static const unsigned int DESK_SEL   = TERM_BLACK | TERM_YELLOW_BG;
static const unsigned int DESK_CHART = TERM_BLUE | TERM_WHITE_BG;
static const unsigned int DESK_NOTE  = TERM_BLACK | TERM_YELLOW_BG;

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
        if (A == NULL || A->S == NULL || A->number_of_calls == 0) continue;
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

static void desk_box(int yp, int xp, int ym, int xm, unsigned int fill)
{
    int y;
    for (y = yp; y <= ym; y++)
        term_printf(y, xp, fill, "%*s", xm - xp + 1, "");
    ramka_graficzna(yp, xp, ym, xm, fill);
}

/* Kafelek: ramka, tytul w ramce, 3 wiersze tresci (line_attr != 0 nadpisuje
   kolor wiersza, np. alarm). */
static void desk_tile(int y, int x, int w, const char *title, char lines[3][160],
                      const unsigned int line_attr[3])
{
    int i, inner = w - 4;
    desk_box(y, x, y + DESK_TILE_H - 1, x + w - 1, DESK_TILE);
    term_printf(y, x + 2, DESK_HEAD, " %.*s ", inner - 2, title);
    for (i = 0; i < 3; i++)
        term_printf(y + 1 + i, x + 2, line_attr[i] ? line_attr[i] : DESK_TILE,
                    "%-*.*s", inner, inner, lines[i]);
}

static void desk_top_bar(time_t now)
{
    static const char *dni[7] = {L_DESK_DAYS};
    char right[48];
    struct tm *t = localtime(&now);
    snprintf(right, sizeof(right), "%s %02d.%02d.%04d  %02d:%02d:%02d ",
             dni[t->tm_wday], t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
             t->tm_hour, t->tm_min, t->tm_sec);
    term_printf(0, 0, DESK_BAR, "%-*.*s", MX_MAX + 1, MX_MAX + 1, L_DESK_TITLE);
    term_printf(0, MX_MAX + 1 - (int)strlen(right), DESK_BAR, "%s", right);
    if (powiadom_nieprzeczytane() > 0) {
        char nowe[24];
        snprintf(nowe, sizeof(nowe), L_DESK_NEW, powiadom_nieprzeczytane());
        term_printf(0, MX_MAX + 1 - (int)strlen(right) - (int)strlen(nowe) - 1,
                    DESK_ALARM, "%s", nowe);
    }
}

/* Najnowsze zdarzenie, gdy baner ma byc widoczny; inaczej NULL. */
static const struct pow_zdarzenie *desk_banner_event(time_t now)
{
    const struct pow_zdarzenie *z = powiadom_zdarzenie(0);
    if (!desk_banner || z == NULL || now - z->czas >= DESK_BANNER_SEC) return NULL;
    return z;
}

/* Dolny pasek: baner najnowszego zdarzenia albo podpowiedz klawiszy. */
static void desk_bottom_bar(time_t now, int n)
{
    const struct pow_zdarzenie *z = desk_banner_event(now);
    char line[160];
    if (z == NULL) {
        snprintf(line, sizeof(line), L_DESK_HELP, n);
        term_printf(MY_MAX, 0, DESK_BAR, "%-*.*s", MX_MAX + 1, MX_MAX + 1, line);
        return;
    }
    {
        struct tm *t = localtime(&z->czas);
        snprintf(line, sizeof(line), " [!] %02d:%02d:%02d  %s%s", t->tm_hour, t->tm_min,
                 t->tm_sec, z->tekst, L_DESK_BANNER_MORE);
    }
    term_printf(MY_MAX, 0, z->rodzaj == POW_ALARM ? DESK_ALARM : DESK_NOTE,
                "%-*.*s", MX_MAX + 1, MX_MAX + 1, line);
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
    desk_tile(y, x0, tw, L_DESK_TILE_BUDZ, l, a);

    /* Harmonogram RT */
    memset(a, 0, sizeof(a));
    snprintf(l[0], sizeof(l[0]), L_DESK_RT_ACTIVE, d->rt.active, d->records);
    snprintf(l[1], sizeof(l[1]), L_DESK_RT_QUEUE, d->rt.queued);
    snprintf(l[2], sizeof(l[2]), L_DESK_RT_ALARMS, d->rt.alarms);
    if (d->rt.alarms > 0) a[2] = DESK_ALARM;
    desk_tile(y, x1, width - tw - 2, L_DESK_TILE_RT, l, a);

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
    desk_tile(y, x0, tw, L_DESK_TILE_IOT, l, a);
    if (d->sensor != NULL) desk_sensor_chart(y + 2, x0 + 2, tw - 4, d->sensor);

    /* System */
    memset(a, 0, sizeof(a));
    desk_hms((long)(now - desk_start), buf, sizeof(buf));
    snprintf(l[0], sizeof(l[0]), L_DESK_SYS_USER, konto_operator(),
             konto_nazwa_roli(konto_rola()));
    snprintf(l[1], sizeof(l[1]), L_DESK_SYS_UPTIME, buf);
    snprintf(l[2], sizeof(l[2]), L_DESK_SYS_NODE, (int)NODE_NO, Liczba_opcji, lwmall);
    desk_tile(y, x1, width - tw - 2, L_DESK_TILE_SYS, l, a);
}

/* Tekst wysrodkowany w polu o szerokosci w (reszta pola wypelniona). */
static void desk_center(int y, int x, int w, unsigned int at, const char *text)
{
    int len = (int)strlen(text), pad;
    if (len > w) len = w;
    pad = (w - len) / 2;
    term_printf(y, x, at, "%*s%-*.*s", pad, "", w - pad, len, text);
}

/* Ikony aplikacji w jednym wierszu, pod nimi opis wybranej. */
static void desk_icons(int y, int x0, int width, const struct desktop_app apps[],
                       int n, int sel)
{
    int i, gap, x, w = DESK_ICON_W;
    char key[16];
    if (n <= 0) return;
    gap = (width - n * w) / (n + 1);
    if (gap < 1) { gap = 1; w = (width - (n + 1)) / n; }
    term_printf(y, x0, DESK_BG, "%-*.*s", width, width,
                konto_rola() == ROLA_ADMIN ? L_DESK_APPS_ADMIN : L_DESK_APPS);
    y++;
    for (i = 0, x = x0 + gap; i < n; i++, x += w + gap) {
        unsigned int at = i == sel ? DESK_SEL : DESK_ICON;
        int inner = w - 2;
        desk_box(y, x, y + DESK_ICON_H - 1, x + w - 1, at);
        snprintf(key, sizeof(key), "[%d]", i + 1);
        term_printf(y, x + 1, at, "%s", key);
        desk_center(y + 1, x + 1, inner, at, apps[i].glyph);
        desk_center(y + 3, x + 1, inner, at | (i == sel ? MTERM_HILIGHT : 0), apps[i].label);
    }
    y += DESK_ICON_H + 1;
    term_printf(y, x0, DESK_BG, "%-*.*s", width, width, "");
    if (sel >= 0 && sel < n)
        term_printf(y, x0, DESK_BG | MTERM_HILIGHT, L_DESK_SELECTED, apps[sel].descr);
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
    /* tresc (kafelki, odstep, ikony z opisem) wysrodkowana w pionie */
    y = 1 + (MY_MAX - 1 - DESK_CONTENT_H) / 2;
    if (y < 2) y = 2;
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
    if (n > MY_MAX - 6) n = MY_MAX - 6;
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
    yp = 2;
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
    if (n > MY_MAX - 7) n = MY_MAX - 7;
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
    yp = 2;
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

/* Szybkie akcje: klawisz obsluzony -> 1, wylogowanie -> DESKTOP_LOGOUT. */
static int desk_action(int key, const struct desktop_app apps[], int n, int sel)
{
    switch (key) {
    case 'n': case 'N':
        desk_apps_cur = apps; desk_n_cur = n; desk_sel_cur = sel;
        budz_nowy_na_tle(desk_tlo);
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
            term_fill(DESK_BG);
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
        if (desk_banner_event(now) != NULL) {
            /* klawisz chowa baner; Esc tylko go chowa, nie konczy pracy */
            desk_banner = 0;
            force = 1;
            if (key == Esc) continue;
        }
        if (key == Esc) break;
        if (key == CR || key == NLCR) { result = sel; break; }
        if (key >= '1' && key < '1' + n) { result = key - '1'; break; }
        if (key == TAB) { sel = (sel + 1) % n; force = 1; continue; }
        {
            int a = desk_action(key, apps, n, sel);
            if (a == DESKTOP_LOGOUT) { result = DESKTOP_LOGOUT; break; }
            if (a) { force = 1; continue; }
        }
        if (key != SPEC) continue;
        switch (GET_char()) {
        case LEFT:
        case UP:   sel = (sel + n - 1) % n; break;
        case FFR:
        case DOWN: sel = (sel + 1) % n; break;
        case Home: sel = 0; break;
        case End:  sel = n - 1; break;
        default:   continue;
        }
        desk_render(apps, n, sel, now);
    }
    desktop_active = 0;
    term_fill(DESK_BG); /* aplikacje rysuja okna na czystym tle */
    setcursor(cursor);
    return result;
}
