#ifndef STUD_SYS_ZADANIA_H
#define STUD_SYS_ZADANIA_H
/* zadania.c - zadania agendy RT opisane w pliku JSON.
 *
 * Plik opisuje instancje zadan istniejacych uslug (kod uslug zostaje
 * w C): typ, nazwe, parametry typu i - dla zadan cyklicznych - blok
 * "harmonogram" (pola struct agenda). Przyklad: examples/zadania.json,
 * opis formatu: docs/zadania_json.md.
 *
 *   {"wersja": 1, "zadania": [
 *     {"typ": "budzik", "nazwa": "Kawa", "godzina": "10:30"},
 *     {"typ": "czujnik", "nazwa": "Temp hala", "progi": [12, 28],
 *      "harmonogram": {"tryb": "staly", "interwal_s": 1}},
 *     {"typ": "mqtt", "nazwa": "Do brokera", "broker": "localhost",
 *      "topic": "stud_sys", "zrodlo": "Temp hala"},
 *     {"typ": "regula", "nazwa": "Za goraco", "zadanie": "Temp hala",
 *      "warunek": ">", "prog": 28, "akcja": "powiadom"}]}
 *
 * Walidacja jest scisla: nieznany klucz, zly typ wartosci albo wartosc
 * spoza zakresu to blad, a zadanie z bledem jest pomijane (pozostale
 * sie wczytuja). Blad skladni odrzuca caly plik. */

#define ZAD_MAX        32   /* najwiecej zadan w pliku */
#define ZAD_NAZWA      78   /* jak struct budzik.nazwa */
#define ZAD_NAZWA_RT   24   /* nazwa zadania cyklicznego (dziennik RT, Stan systemu) */
#define ZAD_BLEDY_MAX  16
#define ZAD_BLAD_DL    160

#define ZAD_MQTT_BROKER 128 /* jak struct mqtt_cfg (mqtt_pub.h) */
#define ZAD_MQTT_TOPIC   64

enum zad_typ { ZAD_BUDZIK, ZAD_CZUJNIK, ZAD_MQTT, ZAD_REGULA };

struct zad_harmonogram {
    char tryb;          /* 'p' staly, 's' seria, 't' jednorazowe */
    int interwal;       /* okres [s] */
    int wywolan;        /* liczba wywolan (seria) */
    int priorytet;
    int opoznienie;     /* sekundy do pierwszego wywolania */
};

struct zadanie_def {
    int typ;            /* enum zad_typ */
    int nr;             /* pozycja w tablicy "zadania" (od 0) */
    char nazwa[ZAD_NAZWA];
    struct zad_harmonogram h;
    union {
        struct { int godz, min, co_ile, wyprzedz; } budzik;
        struct {
            char przebieg;  /* 's' 'q' 'w' 'n' jak struct sensor_sim */
            float amplituda, czestotliwosc, offset, prog_min, prog_max;
        } czujnik;
        struct {
            char broker[ZAD_MQTT_BROKER];
            int port, qos;
            char topic[ZAD_MQTT_TOPIC];
            char zrodlo[ZAD_NAZWA_RT];  /* nazwa zadania; "" - wszystkie */
        } mqtt;
        struct {
            char zadanie[ZAD_NAZWA_RT]; /* zadanie, ktorego wartosc sprawdza */
            char op;                    /* '>' '<' 'g' (>=) 'l' (<=) jak reguly.h */
            char akcja;                 /* 'p' powiadom, 'z' zatrzymaj */
            float prog;
        } regula;
    } p;
};

/* Bledy walidacji: tekst z miejscem bledu, np. "zadania[1].godzina: ...". */
struct zad_bledy {
    int n;              /* liczba zapisanych bledow (najwyzej ZAD_BLEDY_MAX) */
    int wszystkie;      /* wszystkie wykryte bledy */
    char tekst[ZAD_BLEDY_MAX][ZAD_BLAD_DL];
};

/* Parsuje tekst JSON. Zwraca liczbe poprawnych zadan zapisanych w out
   (najwyzej max); bledy w bl. Plik bez bledow: bl->wszystkie == 0. */
int zadania_parsuj(const char *json, struct zadanie_def *out, int max,
                   struct zad_bledy *bl);

/* Jak zadania_parsuj() dla pliku; -1 gdy pliku nie da sie przeczytac. */
int zadania_wczytaj(const char *sciezka, struct zadanie_def *out, int max,
                    struct zad_bledy *bl);

/* Sprawdzenie pliku bez uruchamiania systemu (stud_sys --sprawdz PLIK):
   raport na stdout - zadania albo bledy z miejscem w pliku. Zwraca kod
   wyjscia: 0 - plik poprawny, 1 - bledy, 2 - nie mozna przeczytac pliku. */
int zadania_sprawdz(const char *sciezka);

/* Domyslny plik zadan: ~/.stud_sys_zadania.json */
const char *zadania_sciezka_domyslna(void);

/* Wstawia zadania do agendy. Pomijane - *pominiete (moze byc NULL): budzik
   identyczny z juz istniejacym (nazwa i godzina), zadanie mqtt, gdy
   w agendzie jest juz publikacja MQTT (jedno polaczenie na proces),
   i regula o nazwie juz istniejacej reguly (reguly.h).
   Zwraca liczbe wstawionych. */
int zadania_uruchom(const struct zadanie_def *z, int n, int *pominiete);

/* Sprawdza zadanie (np. z buildera) ta sama walidacja co plik: zadanie
   zamienione na JSON i sparsowane. 1 - poprawne (wynik w out), 0 - bledy
   w bl (miejsce "zadania[0].pole"). */
int zadania_sprawdz_def(const struct zadanie_def *z, struct zadanie_def *out,
                        struct zad_bledy *bl);

/* Dopisuje zadanie na koniec tablicy "zadania" w pliku (brak pliku -
   nowy plik). Zadanie jest najpierw sprawdzane (zadania_sprawdz_def);
   pliku, ktory nie jest poprawnym JSON-em zadan, nie nadpisuje. Zapis
   przez plik tymczasowy. Zwraca indeks zadania w tablicy albo -1 (bledy
   w bl). Plik jest zapisywany od nowa (wciecia cJSON). */
int zadania_dopisz(const char *sciezka, const struct zadanie_def *z, struct zad_bledy *bl);

/* Budziki aplikacji Budzik w pliku zadan: usuwa z pliku poprawne zadania
   typu "budzik" (z bledem zostaja do poprawienia) i dopisuje b[0..n-1] (pozostale zadania bez zmian; brak
   pliku - nowy plik, zepsutego pliku nie nadpisuje). 0 - ok, -1 - blad. */
int zadania_zapisz_budziki(const char *sciezka, const struct zadanie_def *b, int n,
                           struct zad_bledy *bl);

/* Plik zadan biezacej sesji: podany przy starcie (--zadania) albo
   domyslny. */
const char *zadania_plik_sesji(void);

/* Start systemu: wczytuje plik (sciezka == NULL - domyslny, brak pliku
   to nie blad), uruchamia zadania, wynik i bledy zglasza w dzienniku
   zdarzen (powiadom.h). Zwraca liczbe wstawionych zadan albo -1, gdy
   podanego wprost pliku nie ma. */
int zadania_start(const char *sciezka);

#endif
