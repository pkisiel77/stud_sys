#ifndef STUD_SYS_TV_H
#define STUD_SYS_TV_H
/* tv.c - wyglad w stylu Borland Turbo Vision (Turbo C++ / Turbo Pascal):
 *  - pulpit ze wzorem (niebieski raster na szarym),
 *  - szary pasek menu w wierszu 0 i status line w wierszu MY_MAX,
 *    w tekstach "~X~" wyroznia klawisz (czerwony),
 *  - niebieskie okna: podwojna ramka, [■] (zamkniecie), numer, cien,
 *  - szare dialogi z zielonymi przyciskami i polami wpisu.
 * Atrybuty sa w formacie silnika (TERM_* | TERM_*_BG | MTERM_HILIGHT). */

#include "blank/moje.h"

/* ---- paleta ---- */
#define TV_DESK        (TERM_BLUE | TERM_WHITE_BG)
#define TV_MENU        (TERM_BLACK | TERM_WHITE_BG)
#define TV_MENU_KEY    (TERM_RED | TERM_WHITE_BG)
#define TV_MENU_SEL    (TERM_BLACK | TERM_GREEN_BG)
#define TV_MENU_SEL_KEY (TERM_RED | TERM_GREEN_BG)

#define TV_WIN_FRAME   (TERM_WHITE | MTERM_HILIGHT | TERM_BLUE_BG)
#define TV_WIN_PASSIVE (TERM_WHITE | TERM_BLUE_BG)
#define TV_WIN_TEXT    (TERM_YELLOW | MTERM_HILIGHT | TERM_BLUE_BG)
#define TV_WIN_PLAIN   (TERM_WHITE | TERM_BLUE_BG)
#define TV_WIN_ICON    (TERM_GREEN | MTERM_HILIGHT | TERM_BLUE_BG)
#define TV_WIN_SEL     (TERM_BLACK | TERM_CYAN_BG)
#define TV_WIN_CHART   (TERM_CYAN | MTERM_HILIGHT | TERM_BLUE_BG)
#define TV_WIN_ALARM   (TERM_WHITE | MTERM_HILIGHT | TERM_RED_BG)

#define TV_DLG         (TERM_BLACK | TERM_WHITE_BG)
#define TV_DLG_FRAME   (TERM_WHITE | MTERM_HILIGHT | TERM_WHITE_BG)
#define TV_DLG_ICON    (TERM_GREEN | TERM_WHITE_BG)
#define TV_DLG_KEY     (TERM_YELLOW | MTERM_HILIGHT | TERM_WHITE_BG)
#define TV_DLG_ERR     (TERM_RED | TERM_WHITE_BG)

#define TV_INPUT       (TERM_WHITE | MTERM_HILIGHT | TERM_BLUE_BG)
#define TV_INPUT_SEL   (TERM_BLACK | TERM_CYAN_BG)

#define TV_BTN         (TERM_BLACK | TERM_GREEN_BG)
#define TV_BTN_DEF     (TERM_CYAN | MTERM_HILIGHT | TERM_GREEN_BG)
#define TV_BTN_SEL     (TERM_WHITE | MTERM_HILIGHT | TERM_GREEN_BG)
#define TV_BTN_KEY     (TERM_YELLOW | MTERM_HILIGHT | TERM_GREEN_BG)
#define TV_BTN_SHADOW  (TERM_BLACK | TERM_WHITE_BG)

#define TV_ALARM       (TERM_WHITE | MTERM_HILIGHT | TERM_RED_BG)
#define TV_NOTE        (TERM_BLACK | TERM_YELLOW_BG)

/* Widoczna dlugosc tekstu ze znacznikami "~X~" (tyldy sie nie licza). */
int tv_dl(const char *s);

/* Tekst ze znacznikami: zwykly w kolorze at, miedzy tyldami w at_klawisz.
   Najwyzej max kolumn (max <= 0: bez limitu). Zwraca liczbe kolumn. */
int tv_tekst(int y, int x, const char *s, unsigned int at, unsigned int at_klawisz, int max);

/* Ile pierwszych pozycji status line zmiesci sie w szerokosci w
   (kazda pozycja zajmuje tv_dl() + 2 kolumny odstepu). */
int tv_status_ile(const char *const pozycje[], int n, int w);

/* Wzor pulpitu w wierszach y0..y1 (cala szerokosc ekranu). */
void tv_pulpit(int y0, int y1);

/* Szary pasek menu w wierszu 0: znak menu, tekst lewy (ze znacznikami),
   tekst prawy (np. zegar) dosuniety do prawej. prawy moze byc NULL. */
void tv_pasek_menu(const char *lewy, const char *prawy);

/* Status line w wierszu MY_MAX: pozycje (np. "~Esc~ Koniec"), te ktore
   sie nie mieszcza, sa pomijane. */
void tv_status(const char *const pozycje[], int n);

/* Status line okien aplikacji (Esc, Enter, strzalki). */
void tv_status_aplikacji(void);

/* Tlo ekranu aplikacji: pasek menu z tytulem, pulpit, status line
   aplikacji. Zegar w pasku rysuje zadanie sprawdz() od kolumny X_time. */
void tv_tlo(const char *tytul);

/* Niebieskie okno: wnetrze w kolorze wnetrze, ramka, tytul na srodku,
   cien. aktywne != 0: podwojna jasna ramka i [■]; nr > 0: numer okna. */
void tv_okno(int yp, int xp, int ym, int xm, const char *tytul, int nr,
             int aktywne, unsigned int wnetrze);

/* Szary dialog: wnetrze, podwojna ramka, [■], tytul, cien. */
void tv_dialog(int yp, int xp, int ym, int xm, const char *tytul);

/* Zielony przycisk o szerokosci w (bez cienia) na szarym tle dialogu;
   etykieta ze znacznikami wysrodkowana. Cien zajmuje kolumne x+w
   i wiersz y+1. */
void tv_przycisk(int y, int x, int w, const char *etykieta, int fokus, int domyslny);

/* Pole wpisu w dialogu (szerokosc w). */
void tv_pole(int y, int x, int w, const char *tekst, int aktywne);

/* Tekst wysrodkowany w polu o szerokosci w (reszta pola wypelniona). */
void tv_srodek(int y, int x, int w, unsigned int at, const char *tekst);

#endif
