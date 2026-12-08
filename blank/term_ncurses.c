/*--------------------------------------
  Plik: term_ncurses.c
  Opis: ncurses terminal implementation
        Replaces Windows console with cross-platform ncurses
  
  Wersja: 1.0.0
  Data:  10.02.2026

  Kontakt: ncurses port
--------------------------------------*/

#include <ctype.h>
#include <string.h>
#include "term_ncurses.h"
#include <langinfo.h>
#include <locale.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

/* Scheduler jest kooperacyjny: podczas oczekiwania na klawisz trzeba
   regularnie odliczac agende i uruchamiac gotowe uslugi (check_services). */
#include "../scheduler.h"

extern int MY_MAX, MYR_MAX, MX_MAX, MXR_MAX;

/* Global variables */
int xg_akt = 0, yg_akt = 0;
char alarmclock = 0;
unsigned int cursor = 0x0A0C, nocursor = 0x2000;

int x_akt = 0, y_akt = 0;
int x_akt0 = 0, y_akt0 = 0;
int x_maxOkna = 79, y_maxOkna = 24;
int x_min = 0, y_min = 0;
int x_max = 79, y_max = 24;

static int is_cursor = 1;
static int current_color_pair = 0;
static int terminal_initialized = 0;
static int cleanup_registered = 0;
static volatile sig_atomic_t stop_requested = 0;
static int available_color_pairs = 1;
static int utf8_terminal = 0;               /* term_unicode() */
static attr_t shadow_attrs = A_DIM;         /* cien: ciemnoszary na czarnym */
static short shadow_pair = 8;               /* bialy na czarnym (+ A_DIM) */

/* Color pair definitions - map Windows colors to ncurses */
#define COLOR_PAIR_COUNT 64

static void terminal_signal_handler(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static void update_terminal_size(void)
{
    int rows, columns;

    getmaxyx(stdscr, rows, columns);
    if (rows < 1) rows = 1;
    if (columns < 1) columns = 1;

    y_max = rows - 1;
    x_max = columns - 1;
    x_maxOkna = x_max;
    y_maxOkna = y_max;

    MX_MAX = columns;
    MXR_MAX = x_max;
    MY_MAX = y_max;
    MYR_MAX = (y_max > 0) ? y_max - 1 : 0;
}

short ncurses_color_from_dos(int color)
{
    static const short colors[8] = {
        COLOR_BLACK, COLOR_BLUE, COLOR_GREEN, COLOR_CYAN,
        COLOR_RED, COLOR_MAGENTA, COLOR_YELLOW, COLOR_WHITE
    };

    if (color < 0 || color >= 8) return COLOR_BLACK;
    return colors[color];
}

void init_ncurses_colors(void)
{
    if (!has_colors())
    {
        available_color_pairs = 1;
        return;
    }

    start_color();
    available_color_pairs = COLOR_PAIRS;

    /* Initialize color pairs for foreground/background combinations */
    /* Color pairs: 1-8 for black bg, 9-16 for blue bg, etc. */
    int pair_idx = 1;
    for (int bg = 0; bg < 8; bg++)
    {
        for (int fg = 0; fg < 8; fg++)
        {
            if (pair_idx < COLOR_PAIRS)
            {
                init_pair((short)pair_idx++, ncurses_color_from_dos(fg),
                          ncurses_color_from_dos(bg));
            }
        }
    }
    /* Terminal z 64 parami (np. TERM=xterm) nie ma pary 64 (bialy na bialym,
       potrzebny do jasnych ramek szarych dialogow): zajmuje ona miejsce
       pary 1 (czarny na czarnym - niewidoczny tekst, nieuzywany). */
    if (COLOR_PAIRS <= COLOR_PAIR_COUNT)
        init_pair(1, COLOR_WHITE, COLOR_WHITE);
    /* Cien: jasny czarny (kolor 8) na czarnym, gdy terminal ma 16 kolorow;
       inaczej przyciemniony bialy na czarnym (para 8). */
    if (COLORS >= 16 && COLOR_PAIRS > COLOR_PAIR_COUNT + 1)
    {
        init_pair((short)(COLOR_PAIR_COUNT + 1), 8, COLOR_BLACK);
        shadow_pair = (short)(COLOR_PAIR_COUNT + 1);
        shadow_attrs = A_NORMAL;
    }
}

int map_attr_to_color_pair(unsigned int attr)
{
    /* Extract foreground and background colors from Windows-style attribute */
    int fg = attr & 0x0007; /* Bits 0-2: foreground */
    int bg = (attr >> 8) & 0x0007; /* Bits 8-10: background */
    int hilight = (attr & 0x0008) ? A_BOLD : 0; /* Bit 3: intensity/hilight */
    int blink = (attr & 0x0080) ? A_BLINK : 0; /* Bit 7: blink */
    int inverse = (attr & 0x0040) ? A_REVERSE : 0; /* Bit 6: inverse */

    /* Calculate color pair index */
    int pair_idx = bg * 8 + fg + 1;

    if (pair_idx == COLOR_PAIR_COUNT && available_color_pairs <= COLOR_PAIR_COUNT)
        pair_idx = 1; /* bialy na bialym - patrz init_ncurses_colors() */
    if (pair_idx >= available_color_pairs || pair_idx > COLOR_PAIR_COUNT)
    {
        pair_idx = 0;
    }

    return COLOR_PAIR(pair_idx) | hilight | blink | inverse;
}

void InitConsole(void)
{
    if (terminal_initialized) return;

    setlocale(LC_ALL, "");
    /* liczby zawsze z kropka (#132): atof() w formularzach i printf("%g")
       nie zaleza od LANG (np. pl_PL ma przecinek); UTF-8 zostaje z LC_CTYPE */
    setlocale(LC_NUMERIC, "C");
    {
        const char *cs = nl_langinfo(CODESET);
        utf8_terminal = cs != NULL && (strcmp(cs, "UTF-8") == 0 || strcmp(cs, "utf8") == 0);
    }
    initscr(); /* Initialize ncurses */
    terminal_initialized = 1;
    cbreak(); /* Disable line buffering */
    noecho(); /* Don't echo input characters */
    keypad(stdscr, TRUE); /* Enable function keys */

    /* Zamiast nodelay(TRUE) ustaw mały timeout:
       getch() będzie czekał max N ms, potem zwróci ERR. */
    timeout(50);

#ifdef NCURSES_VERSION
    set_escdelay(25);
#endif

    curs_set(1); /* Show cursor by default */

    init_ncurses_colors();

    update_terminal_size();

    signal(SIGINT, terminal_signal_handler);
    signal(SIGTERM, terminal_signal_handler);
    if (!cleanup_registered)
    {
        atexit(CloseConsole);
        cleanup_registered = 1;
    }

    refresh();
}

void CloseConsole(void)
{
    if (!terminal_initialized) return;
    timeout(-1);
    curs_set(1);
    echo();
    nocbreak();
    endwin();
    terminal_initialized = 0;
}

int Endgraph(void)
{
    return 0;
}

void setcursor(unsigned int shape)
{
    if (shape == nocursor)
    {
        is_cursor = 0;
        curs_set(0);
    }
    else
    {
        is_cursor = 1;
        curs_set(1);
    }
}

int otworz_graf_blank(int Xw_min, int Yw_min, int Xw_max, int Yw_max, int Yz_max, unsigned int Attr)
{
    (void)Xw_min; (void)Yw_min; (void)Xw_max;
    (void)Yw_max; (void)Yz_max; (void)Attr;
    return 0;
}

void term_clear(int co)
{
    if (co == 1)
    {
        /* TERM_CLS_SCR */
        clear();
        refresh();
    }
}

void term_color(int attr)
{
    current_color_pair = map_attr_to_color_pair(attr);
    attrset(current_color_pair);
}

void term_fill(int attr)
{
    term_color(attr);
    clear();
    refresh();
}

/* Jeden znak semigraficzny w biezacym kolorze. */
static void znak_xy(int y, int x, const wchar_t *u, chtype acs);

/* Tekst z term_type(). Bajty 24-27 to strzalki z DOS (gora, dol, prawo,
   lewo) - wypisywane jako jedna komorka (Unicode albo ACS), zeby pozycja
   kursora (xg_akt) zgadzala sie z tym, co widac; ncurses pokazalby je
   jako ^X ^Y ^Z ^[ po 2 komorki. Jak "%.*s": najwyzej len bajtow,
   koniec na EOS (lenth w term_type bywa wieksze niz tekst). */
static void wypisz_tekst(int y, int x, const char *text, int len)
{
    int i = 0, start;

    while (i < len && text[i] != EOS)
    {
        start = i;
        while (i < len && text[i] != EOS && (text[i] < 24 || text[i] > 27)) i++;
        if (i > start) mvaddnstr(y, x + start, text + start, i - start);
        if (i == len || text[i] == EOS) break;
        switch (text[i])
        {
        case 24: znak_xy(y, x + i, L"\u2191", ACS_UARROW); break;
        case 25: znak_xy(y, x + i, L"\u2193", ACS_DARROW); break;
        case 26: znak_xy(y, x + i, L"\u2192", ACS_RARROW); break;
        default: znak_xy(y, x + i, L"\u2190", ACS_LARROW); break;
        }
        i++;
    }
}

int term_type(int y, int x, char* text, int lenth, unsigned int attr)
{
    int actual_len;

    if (text == NULL) return 0;

    /* Boundary checks */
    if (x < 0) x = 0;
    if (x > x_max) x = x_max;
    if (y < 0) y = 0;
    if (y > y_max) y = y_max;

    xg_akt = x;
    yg_akt = y;

    /* Set color */
    term_color(attr);

    /* Calculate actual length */
    if (lenth == 0)
    {
        actual_len = strlen(text);
    }
    else
    {
        actual_len = lenth;
    }
    if (actual_len < 0) actual_len = 0;
    if (actual_len > x_max - x + 1) actual_len = x_max - x + 1;

    /* Move cursor and print text */
    wypisz_tekst(y, x, text, actual_len);

    xg_akt += actual_len;
    return actual_len;
}

int term_printf(int y, int x, unsigned int attr, char* format, ...)
{
    va_list args;
    char buffer[256];
    int len;

    /* Boundary checks */
    if (x < 0) x = 0;
    if (x > x_max) x = x_max;
    if (y < 0) y = 0;
    if (y > y_max) y = y_max;

    xg_akt = x;
    yg_akt = y;

    /* Format string */
    va_start(args, format);
    len = vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    if (len < 0) return len;
    if (len >= (int)sizeof(buffer)) len = (int)sizeof(buffer) - 1;

    /* Print formatted text */
    term_type(y, x, buffer, len, attr);

    return len;
}

int m_wherex(void)
{
    return xg_akt;
}

int m_wherey(void)
{
    return yg_akt;
}

void m_gotoxy(int x, int y)
{
    if (x < x_akt0) x = x_akt0;
    if (x > x_maxOkna) x = x_maxOkna;
    if (y < y_akt0) y = y_akt0;
    if (y > y_maxOkna) y = y_maxOkna;

    x_akt = x;
    y_akt = y;
    xg_akt = x;
    yg_akt = y;

    move(y, x);
}

int term_stop(void)
{
    return stop_requested != 0;
}

/* Ile ms GET_char() czeka na dalsze bajty surowej sekwencji po ESC. */
#define ESC_SEKW_MS 100

int GET_char(void)
{
    static int pending_scan_code = -1;
    int ch;
    int mapped = -1;

    if (stop_requested) return 27;

    check_services();
    refresh();
    if (stop_requested) return 27;

    /* Emulate DOS two-byte keys: first SPEC(0), then scan code. */
    if (pending_scan_code >= 0)
    {
        ch = pending_scan_code;
        pending_scan_code = -1;
        return ch;
    }

    ch = getch();
    if (ch == ERR)
    {
        return -1;
    }

    if (ch == KEY_RESIZE)
    {
        update_terminal_size();
        clearok(stdscr, TRUE);
        touchwin(stdscr);
        refresh();
        return -1;
    }

    /* Fallback for raw ESC sequences sent by some terminals. Gdy keypad()
       nie zlozyl sekwencji w ESCDELAY (wolny terminal, ssh, telnet,
       obciazenie), reszta "ESC [ A" przychodzi osobno: czekamy na nia
       ESC_SEKW_MS, a nie timeout(0) - inaczej strzalka dawala samo Esc
       i znaki "[A" (issue #84). */
    if (ch == 27)
    {
        int ch2;
        int ch3;

        timeout(ESC_SEKW_MS);
        ch2 = getch();
        /* Alt+litera (Esc i litera naraz): SPEC + kod skaningowy jak
           w DOS. "Esc O" to poczatek sekwencji klawiszy (SS3). */
        if (ch2 >= '0' && ch2 <= '9')
        {
            /* Alt+1..9 = 120..128, Alt+0 = 129 (DOS) */
            timeout(50);
            pending_scan_code = ch2 == '0' ? 129 : 120 + (ch2 - '1');
            return 0;
        }
        if (ch2 != ERR && ch2 != 'O' && ch2 < 128 && isalpha(ch2))
        {
            static const char *rzedy[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
            static const int poczatek[3] = {16, 30, 44};
            int r;
            timeout(50);
            for (r = 0; r < 3; r++)
            {
                const char *p = strchr(rzedy[r], tolower(ch2));
                if (p != NULL)
                {
                    pending_scan_code = poczatek[r] + (int)(p - rzedy[r]);
                    return 0;
                }
            }
            ungetch(ch2);
            return 27;
        }
        if (ch2 != '[' && ch2 != 'O')
        {
            if (ch2 != ERR) ungetch(ch2);
            timeout(50);
            return 27;
        }

        ch3 = getch();
        timeout(50);
        switch (ch3)
        {
        case 'A': mapped = 72; break; /* UP */
        case 'B': mapped = 80; break; /* DOWN */
        case 'C': mapped = 77; break; /* RIGHT */
        case 'D': mapped = 75; break; /* LEFT */
        case 'Z': if (ch2 == '[') mapped = 15; break; /* Shift+Tab */
        default: break;
        }
        if (mapped >= 0)
        {
            pending_scan_code = mapped;
            return 0;
        }
        if (ch3 != ERR) ungetch(ch3);
        ungetch(ch2);
        return 27;
    }

    switch (ch)
    {
    case KEY_DOWN:  mapped = 80; break;
    case KEY_UP:    mapped = 72; break;
    case KEY_LEFT:  mapped = 75; break;
    case KEY_RIGHT: mapped = 77; break;
    case KEY_PPAGE: mapped = 73; break;
    case KEY_NPAGE: mapped = 81; break;
    case KEY_HOME:  mapped = 71; break;
    case KEY_END:   mapped = 79; break;
    case KEY_IC:    mapped = 82; break;
    case KEY_DC:    mapped = 83; break;
    case KEY_F(1):  mapped = 59; break;
    case KEY_F(2):  mapped = 60; break;
    case KEY_F(3):  mapped = 61; break;
    case KEY_F(4):  mapped = 62; break;
    case KEY_F(5):  mapped = 63; break;
    case KEY_F(6):  mapped = 64; break;
    case KEY_F(7):  mapped = 65; break;
    case KEY_F(8):  mapped = 66; break;
    case KEY_F(9):  mapped = 67; break;
    case KEY_F(10): mapped = 68; break;
    case KEY_F(11): mapped = 69; break;
    case KEY_F(12): mapped = 70; break;
    case KEY_F(18): mapped = 89; break;  /* Shift+F6 */
    case KEY_F(51): mapped = 106; break; /* Alt+F3 (xterm: kf49.. = Alt) */
    case KEY_BTAB:  mapped = 15; break;  /* Shift+Tab */
    case '\n':
    case '\r':      return 13;
    case KEY_BACKSPACE:
    case 127:
    case '\b':      return 8;
    case '\t':      return 9;
    default:        return ch;
    }

    pending_scan_code = mapped;
    return 0;
}

int Get_char(void)
{
    return GET_char();
}

int Get_Char(void)
{
    return GET_char();
}

/* Czeka na nacisniecie klawisza ("... <Ent>"). GET_char() wraca z -1 po 50 ms
   bez klawisza, wiec samo GET_char() nie czeka; tu powtarzamy je az do
   klawisza (scheduler dziala w tle przez check_services()). Klawisz specjalny
   (0 + kod skaningowy) zjadamy w calosci, zwracamy wtedy 0. */
int czekaj_na_klawisz(void)
{
    int ch;
    while ((ch = GET_char()) == -1)
        ;
    if (ch == 0) GET_char();
    return ch;
}

void term_cur(int y, int x)
{
    if (is_cursor == 0) return;
    if (x < 0) x = 0;
    if (x > x_max) x = x_max;
    if (y < 0) y = 0;
    if (y > y_max) y = y_max;
    move(y, x);
}

void clear_cur(char z)
{
    (void)z;
}

int term_save_image(int y0, int x0, char* bufor, int dlug)
{
    int i;
    cchar_t *cells = (cchar_t *)bufor;
    static const wchar_t spacja[2] = {L' ', 0};

    if (dlug == 0) return (int)sizeof(cchar_t);
    if (bufor == NULL || dlug < 0) return (int)sizeof(cchar_t);

    for (i = 0; i < dlug; i++)
    {
        int x = x0 + i;
        if (y0 >= 0 && y0 <= y_max && x >= 0 && x <= x_max)
            mvin_wch(y0, x, &cells[i]);
        else
            setcchar(&cells[i], spacja, A_NORMAL, 0, NULL);
    }
    return (int)sizeof(cchar_t);
}

void term_restore_image(int y0, int x0, char* bufor, int dlug)
{
    int i;
    cchar_t *cells = (cchar_t *)bufor;

    if (bufor == NULL || dlug <= 0 || y0 < 0 || y0 > y_max) return;
    for (i = 0; i < dlug; i++)
    {
        int x = x0 + i;
        if (x >= 0 && x <= x_max) mvadd_wch(y0, x, &cells[i]);
    }
}

void backspace(char* c)
{
    (void)c;
    if (xg_akt <= 0 || yg_akt < 0 || yg_akt > y_max) return;
    xg_akt--;
    mvaddch(yg_akt, xg_akt, ' ');
    move(yg_akt, xg_akt);
}

void term_flush(void)
{
    refresh();
}

int term_unicode(void)
{
    return utf8_terminal;
}

/* Jeden znak semigraficzny w biezacym kolorze. */
static void znak_xy(int y, int x, const wchar_t *u, chtype acs)
{
    if (y < 0 || y > y_max || x < 0 || x > x_max) return;
    if (utf8_terminal) mvaddwstr(y, x, u);
    else mvaddch(y, x, acs);
}

void term_znak(int y, int x, int znak, int ile, unsigned int attr)
{
    const wchar_t *u;
    chtype acs;
    int i;
    switch (znak)
    {
    case TZ_SHADE:      u = L"\u2591"; acs = ACS_CKBOARD; break;
    case TZ_BLOCK:      u = L"\u25a0"; acs = ACS_BLOCK;   break;
    case TZ_LOWHALF:    u = L"\u2584"; acs = ' ';         break;
    case TZ_UPHALF:     u = L"\u2580"; acs = ' ';         break;
    case TZ_HLINE:      u = L"\u2500"; acs = ACS_HLINE;   break;
    case TZ_VLINE:      u = L"\u2502"; acs = ACS_VLINE;   break;
    case TZ_ARROW_UP:   u = L"\u2191"; acs = ACS_UARROW;  break;
    case TZ_ARROW_DOWN: u = L"\u2193"; acs = ACS_DARROW;  break;
    case TZ_MENU:       u = L"\u2261"; acs = '=';         break;
    default:            u = L" ";      acs = ' ';         break;
    }
    term_color(attr);
    for (i = 0; i < ile; i++) znak_xy(y, x + i, u, acs);
}

static void ramka(int yp, int xp, int ym, int xm, unsigned int attr, int podwojna)
{
    static const wchar_t *d[6] = {L"\u2554", L"\u2557", L"\u255a", L"\u255d", L"\u2550", L"\u2551"};
    static const wchar_t *p[6] = {L"\u250c", L"\u2510", L"\u2514", L"\u2518", L"\u2500", L"\u2502"};
    const wchar_t **u = podwojna ? d : p;
    int x, y;

    if (xp < 0) xp = 0;
    if (yp < 0) yp = 0;
    if (xm > x_max) xm = x_max;
    if (ym > y_max) ym = y_max;
    if (xp >= xm || yp >= ym) return;

    term_color(attr);
    znak_xy(yp, xp, u[0], ACS_ULCORNER);
    znak_xy(yp, xm, u[1], ACS_URCORNER);
    znak_xy(ym, xp, u[2], ACS_LLCORNER);
    znak_xy(ym, xm, u[3], ACS_LRCORNER);
    for (x = xp + 1; x < xm; x++)
    {
        znak_xy(yp, x, u[4], ACS_HLINE);
        znak_xy(ym, x, u[4], ACS_HLINE);
    }
    for (y = yp + 1; y < ym; y++)
    {
        znak_xy(y, xp, u[5], ACS_VLINE);
        znak_xy(y, xm, u[5], ACS_VLINE);
    }
}

void ramka_graficzna(int yp, int xp, int ym, int xm, unsigned int attr)
{
    ramka(yp, xp, ym, xm, attr, 1);
}

void ramka_pojedyncza(int yp, int xp, int ym, int xm, unsigned int attr)
{
    ramka(yp, xp, ym, xm, attr, 0);
}

static void cien_komorka(int y, int x)
{
    cchar_t c;
    wchar_t wch[CCHARW_MAX + 1];
    attr_t a;
    short pair;
    if (y < 0 || y > y_max || x < 0 || x > x_max) return;
    if (mvin_wch(y, x, &c) == ERR) return;
    if (getcchar(&c, wch, &a, &pair, NULL) == ERR) return;
    setcchar(&c, wch, (a & A_ALTCHARSET) | shadow_attrs, shadow_pair, NULL);
    mvadd_wch(y, x, &c);
}

void term_cien(int yp, int xp, int ym, int xm)
{
    int x, y;
    for (y = yp + 1; y <= ym + 1; y++)
        for (x = xm + 1; x <= xm + 2; x++) cien_komorka(y, x);
    for (x = xp + 2; x <= xm; x++) cien_komorka(ym + 1, x);
}

void ustaw_okno_graficzne(void)
{
    touchwin(stdscr);
}

void bar(int x0, int y0, int x1, int y1)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > x_max) x1 = x_max;
    if (y1 > y_max) y1 = y_max;
    if (x0 > x1 || y0 > y1) return;

    /* Fill a rectangular area */
    for (int y = y0; y <= y1 && y <= y_max; y++)
    {
        for (int x = x0; x <= x1 && x <= x_max; x++)
        {
            mvaddch(y, x, ' ');
        }
    }
}

void sound(unsigned frequency)
{
    /* Use beep() for system bell */
    (void)frequency;
    beep();
}

void nosound(void)
{
    /* Stop sound - ncurses doesn't have continuous sound */
}

void delay(unsigned milliseconds)
{
    usleep(milliseconds * 1000);
}

void Cls(void)
{
    clear();
    refresh();
}

/* MessageBox replacement using ncurses */
int MessageBox(void* hwnd, const char* message, const char* title, unsigned int type)
{
    WINDOW *saved_screen;
    int msg_len = strlen(message);
    int title_len = strlen(title);
    int width = (msg_len > title_len ? msg_len : title_len) + 4;
    int height = 7;

    (void)hwnd;
    (void)type;

    saved_screen = dupwin(stdscr);

    if (width < 40) width = 40;
    if (width > x_max - 2) width = x_max - 2;
    if (width < 4 || y_max < height + 2)
    {
        if (saved_screen != NULL) delwin(saved_screen);
        return 0;
    }

    int y_start = (y_max - height) / 2;
    int x_start = (x_max - width) / 2;

    /* Draw box */
    ramka_graficzna(y_start, x_start, y_start + height, x_start + width, 0x70);

    /* Draw title */
    attron(A_BOLD);
    mvprintw(y_start, x_start + (width - title_len) / 2, "%s", title);
    attroff(A_BOLD);

    /* Draw message */
    mvprintw(y_start + 2, x_start + 2, "%s", message);

    /* Draw OK button */
    mvprintw(y_start + height - 2, x_start + width / 2 - 3, "[ OK ]");

    term_flush();

    /* Wait for key press */
    int ch;
    do
    {
        ch = GET_char();
    }
    while (ch != '\n' && ch != '\r' && ch != 27 && ch != ' ');

    if (saved_screen != NULL)
    {
        overwrite(saved_screen, stdscr);
        delwin(saved_screen);
    }
    touchwin(stdscr);
    refresh();

    return 0;
}
