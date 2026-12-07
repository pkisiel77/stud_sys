#ifndef STUD_SYS_ZAD_DIALOG_H
#define STUD_SYS_ZAD_DIALOG_H
/* zad_dialog.c - builder zadan: dialog "Nowe zadanie" (styl tv.h).
 *
 * Typ zadania (budzik / czujnik) i pola jego parametrow; Zapisz dopisuje
 * zadanie do pliku zadan sesji (zadania_plik_sesji(), np.
 * ~/.stud_sys_zadania.json) i od razu wstawia je do agendy. Walidacja ta
 * sama co przy wczytywaniu pliku (zadania_sprawdz_def()).
 *
 * Klawisze: Tab / strzalka w dol - nastepne pole, Shift+Tab / w gore -
 * poprzednie, w polu wyboru spacja i strzalki lewo/prawo zmieniaja
 * wartosc, Enter - nastepne pole (na przycisku: Zapisz / Anuluj),
 * Esc albo Alt+F3 - zamkniecie bez zapisu. */

#include "zadania.h"

enum zd_pole {
    ZD_TYP, ZD_NAZWA,
    ZD_GODZ, ZD_CO_ILE, ZD_WYPRZ,                       /* budzik */
    ZD_PRZEBIEG, ZD_AMPL, ZD_CZEST, ZD_OFFSET, ZD_PMIN, ZD_PMAX,
    ZD_TRYB, ZD_INTERWAL, ZD_WYWOLAN, ZD_PRIOR, ZD_OPOZN, /* czujnik */
    ZD_POL
};

#define ZD_ZAPISZ  ZD_POL           /* fokus na przycisku Zapisz */
#define ZD_ANULUJ  (ZD_POL + 1)

struct zd_stan {
    char tekst[ZD_POL][ZAD_NAZWA];  /* wartosci pol tekstowych */
    int wybor[ZD_POL];              /* indeks wartosci pol wyboru */
    int fokus;                      /* pole albo ZD_ZAPISZ / ZD_ANULUJ */
    int swieze;                     /* pierwszy znak zastepuje wartosc pola */
    char blad[ZAD_BLAD_DL];         /* komunikat pod polami ("" - brak) */
};

/* Wartosci domyslne (budzik o godzinie godz:min). */
void zd_domyslne(struct zd_stan *s, int godz, int min);

/* Czy pole jest widoczne (zalezy od typu i trybu). */
int zd_widoczne(const struct zd_stan *s, int pole);

/* Obsluga klawisza (spec != 0: kod po SPEC). Zwraca ZD_ZAPISZ, gdy
   uzytkownik chce zapisac, ZD_ANULUJ - zamknac, 0 - dalej. */
int zd_klawisz(struct zd_stan *s, int spec, int ch);

/* Pola -> zadanie. 1 - ok; 0 - zla liczba (komunikat w s->blad). */
int zd_do_def(struct zd_stan *s, struct zadanie_def *z);

/* Dialog nad ekranem rysowanym przez tlo() (co sekunde). Zwraca 1, gdy
   zadanie zapisano i uruchomiono, 0 - anulowano. */
int zad_dialog_nowe(void (*tlo)(void));

#endif
