#ifndef STUD_SYS_TV_MENU_H
#define STUD_SYS_TV_MENU_H
/* tv_menu.c - rozwijane menu w pasku menu (wiersz 1) i dialogi
 * z przyciskami, styl tv.h.
 *
 *  - F10 otwiera pierwsze menu, Alt+litera - menu z ta litera (~X~),
 *  - strzalki lewo/prawo zmieniaja menu, gora/dol - pozycje,
 *  - Enter albo litera pozycji (~X~) wybiera, Esc zamyka.
 *
 * Wybor zwraca kod pozycji (np. klawisz akcji, ktory program obsluzy
 * jak nacisniety). Logika klawiszy (tvm_klawisz) nie rysuje - testy
 * w tests/test_tv.c. */

#define TVM_SEPARATOR  (-1)     /* kod pozycji: linia oddzielajaca */
#define TVM_DALEJ      (-2)     /* tvm_klawisz: menu dalej otwarte */
#define TVM_ANULUJ     (-3)     /* tvm_klawisz: menu zamkniete bez wyboru */

/* Kody klawiszy specjalnych (po SPEC), jak w GET_char() (DOS). */
#define TVM_SHIFT_TAB  15
#define TVM_F1         59
#define TVM_F6         64
#define TVM_F10        68
#define TVM_SHIFT_F6   89
#define TVM_ALT_F3     106
#define TVM_ALT_1      120      /* Alt+1..9: 120..128 */

struct tvm_pozycja {
    const char *tekst;          /* ze znacznikiem klawisza, np. "~N~owy budzik" */
    const char *skrot;          /* skrot pokazany z prawej (moze byc NULL) */
    int kod;                    /* zwracany przy wyborze; TVM_SEPARATOR - linia */
};

struct tvm_menu {
    const char *tytul;          /* w pasku menu, np. "~S~ystem" */
    const struct tvm_pozycja *poz;
    int n;
};

struct tvm_stan {
    int menu;                   /* otwarte menu */
    int poz;                    /* zaznaczona pozycja */
};

/* Litera klawisza Alt+litera z kodu skaningowego (po SPEC); 0 - to nie
   Alt+litera. */
int tvm_alt_litera(int kod);

/* Cyfra 1..9 klawisza Alt+cyfra z kodu skaningowego; 0 - to nie Alt+cyfra. */
int tvm_alt_cyfra(int kod);

/* Indeks menu, ktorego tytul ma klawisz c (bez wzgledu na wielkosc
   liter); -1 - brak. */
int tvm_menu_litery(const struct tvm_menu *m, int nm, int c);

/* Ustawia stan na menu nr (pierwsza pozycja, ktora nie jest separatorem). */
void tvm_otworz(const struct tvm_menu *m, int nm, struct tvm_stan *s, int nr);

/* Obsluga klawisza w otwartym menu: spec != 0 - klawisz specjalny (kod
   po SPEC), inaczej zwykly znak. Zwraca kod wybranej pozycji, TVM_DALEJ
   albo TVM_ANULUJ. */
int tvm_klawisz(const struct tvm_menu *m, int nm, struct tvm_stan *s, int spec, int ch);

/* Kolumna tytulu menu nr w pasku menu (jak rysuje tv_menu()). */
int tvm_x(const struct tvm_menu *m, int nr);

/* Pasek menu z tytulami (aktywne: podswietlone; -1 - zadne). */
void tvm_pasek(const struct tvm_menu *m, int nm, int aktywne);

/* Menu otwarte od menu nr: petla klawiszy az do wyboru albo Esc.
   tlo() (moze byc NULL) przerysowuje ekran pod menu - wolane co sekunde
   (zegar) i po kazdym klawiszu. Zwraca kod pozycji albo TVM_ANULUJ. */
int tvm_uruchom(const struct tvm_menu *m, int nm, int nr, void (*tlo)(void));

/* ---- dialog z przyciskami ----
 * Tab, strzalki w prawo/dol - nastepny przycisk, Shift+Tab, w lewo/gore -
 * poprzedni, Enter - przycisk z fokusem, litera (~X~) - przycisk z ta
 * litera, Esc albo Alt+F3 - zamkniecie bez wyboru. */

/* Obsluga klawisza: zwraca indeks wybranego przycisku, TVM_DALEJ albo
   TVM_ANULUJ; *fokus - przycisk z fokusem. */
int tvd_klawisz(const char *const przyciski[], int n, int *fokus, int spec, int ch);

/* Dialog na srodku ekranu: tytul, wiersze tekstu, przyciski (fokus na
   przycisku fokus). tlo() (moze byc NULL) przerysowuje ekran pod
   dialogiem co sekunde. Zwraca indeks przycisku albo TVM_ANULUJ. */
int tvd_pytanie(const char *tytul, const char *const linie[], int nl,
                const char *const przyciski[], int nb, int fokus, void (*tlo)(void));

#endif
