/* Testy zadan z pliku JSON (zadania.c): parser, walidacja, wstawianie do agendy. */
#include <locale.h>
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "dek_budz.h"
#include "sensor_sim.h"
#include "zadania.h"
#include "test_util.h"

static struct zadanie_def z[ZAD_MAX];
static struct zad_bledy bl;

/* Czy ktorys blad zawiera tekst t. */
static int jest_blad(const char *t)
{
    int i;
    for (i = 0; i < bl.n; i++)
        if (strstr(bl.tekst[i], t) != NULL) return 1;
    return 0;
}

static void test_poprawny_plik(void)
{
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"budzik\", \"nazwa\": \"Kawa\", \"godzina\": \"10:30\","
        "  \"co_ile_min\": 5, \"wyprzedzenie_min\": 20},"
        " {\"typ\": \"budzik\", \"nazwa\": \"Domyslne\", \"godzina\": \"07:05\"},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Temp hala\", \"przebieg\": \"pila\","
        "  \"amplituda\": 4.5, \"czestotliwosc_hz\": 0.25, \"offset\": -3, \"progi\": [-5, 5],"
        "  \"harmonogram\": {\"tryb\": \"seria\", \"interwal_s\": 2, \"wywolan\": 30,"
        "                   \"priorytet\": 150, \"opoznienie_s\": 4}},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Domyslny\"}"
        "]}";
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 4);
    CHECK(bl.wszystkie == 0);

    CHECK(z[0].typ == ZAD_BUDZIK);
    CHECK_STR(z[0].nazwa, "Kawa");
    CHECK(z[0].p.budzik.godz == 10 && z[0].p.budzik.min == 30);
    CHECK(z[0].p.budzik.co_ile == 5 && z[0].p.budzik.wyprzedz == 20);
    CHECK(z[1].p.budzik.godz == 7 && z[1].p.budzik.min == 5);
    CHECK(z[1].p.budzik.co_ile == 2 && z[1].p.budzik.wyprzedz == 15);   /* domyslne */

    CHECK(z[2].typ == ZAD_CZUJNIK);
    CHECK(z[2].p.czujnik.przebieg == 'w');
    CHECK(z[2].p.czujnik.amplituda == 4.5f && z[2].p.czujnik.czestotliwosc == 0.25f);
    CHECK(z[2].p.czujnik.offset == -3.0f);
    CHECK(z[2].p.czujnik.prog_min == -5.0f && z[2].p.czujnik.prog_max == 5.0f);
    CHECK(z[2].h.tryb == 's' && z[2].h.interwal == 2 && z[2].h.wywolan == 30);
    CHECK(z[2].h.priorytet == 150 && z[2].h.opoznienie == 4);

    /* czujnik bez parametrow: jak demo IoT, zadanie stale co 1 s */
    CHECK(z[3].p.czujnik.przebieg == 's' && z[3].p.czujnik.amplituda == 10.0f);
    CHECK(z[3].p.czujnik.prog_min == 12.0f && z[3].p.czujnik.prog_max == 28.0f);
    CHECK(z[3].h.tryb == 'p' && z[3].h.interwal == 1 && z[3].h.wywolan == -1);
    CHECK(z[3].h.priorytet == 100);
    CHECK(z[0].nr == 0 && z[3].nr == 3);
}

static void test_blad_skladni(void)
{
    const char *json = "{\"wersja\": 1,\n \"zadania\": [\n  {\"typ\": \"budzik\",}\n]}";
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 0);
    CHECK(bl.wszystkie == 1);
    CHECK(jest_blad("3"));              /* linia 3 */
}

static void test_korzen(void)
{
    CHECK(zadania_parsuj("[1, 2]", z, ZAD_MAX, &bl) == 0 && bl.wszystkie == 1);
    CHECK(zadania_parsuj("{\"wersja\": 1}", z, ZAD_MAX, &bl) == 0 && bl.wszystkie == 1);
    CHECK(zadania_parsuj("{\"wersja\": 2, \"zadania\": []}", z, ZAD_MAX, &bl) == 0);
    CHECK(jest_blad("wersja"));
    CHECK(zadania_parsuj("{\"zadania\": []}", z, ZAD_MAX, &bl) == 0);
    CHECK(jest_blad("wersja"));
    CHECK(zadania_parsuj("{\"wersja\": 1, \"zadania\": []}", z, ZAD_MAX, &bl) == 0);
    CHECK(bl.wszystkie == 0);           /* pusta lista to poprawny plik */
}

/* Zadanie z bledem jest pomijane, pozostale sie wczytuja. */
static void test_bledne_zadania(void)
{
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"budzik\", \"nazwa\": \"Zla godz\", \"godzina\": \"24:00\"},"
        " {\"typ\": \"budzik\", \"nazwa\": \"Literowka\", \"godzina\": \"10:00\", \"co_ile\": 3},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Progi\", \"progi\": [5, 5]},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Tryb\", \"harmonogram\": {\"tryb\": \"czasem\"}},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Wywolan\", \"harmonogram\": {\"wywolan\": 5}},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Seria\", \"harmonogram\": {\"tryb\": \"seria\"}},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Interwal\", \"harmonogram\": {\"interwal_s\": 1.5}},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Za dluga nazwa czujnika RT\"},"
        " {\"typ\": \"robot\", \"nazwa\": \"X\"},"
        " {\"nazwa\": \"Bez typu\"},"
        " 7,"
        " {\"typ\": \"budzik\", \"nazwa\": \"Dobry\", \"godzina\": \"6:30\"},"
        " {\"typ\": \"budzik\", \"nazwa\": \"Dobry\", \"godzina\": \"06:30\"}"
        "]}";
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 1);
    CHECK(bl.wszystkie == 12);
    CHECK_STR(z[0].nazwa, "Dobry");
    CHECK(z[0].nr == 12);                                  /* pozycja w pliku */
    CHECK(jest_blad("zadania[0].godzina"));
    CHECK(jest_blad("zadania[1].co_ile"));
    CHECK(jest_blad("zadania[2].progi"));
    CHECK(jest_blad("zadania[3].harmonogram.tryb"));
    CHECK(jest_blad("zadania[4].harmonogram.wywolan"));
    CHECK(jest_blad("zadania[5].harmonogram.wywolan"));   /* seria wymaga liczby wywolan */
    CHECK(jest_blad("zadania[6].harmonogram.interwal_s"));
    CHECK(jest_blad("zadania[7].nazwa"));
    CHECK(jest_blad("zadania[8].typ"));
    CHECK(jest_blad("zadania[9].typ"));
    CHECK(jest_blad("zadania[10]"));
    CHECK(jest_blad("zadania[11].godzina"));               /* "6:30" - wymagane HH:MM */
}

static void test_limit_bledow_i_zadan(void)
{
    char json[8192];
    int i, n = 0;
    n += snprintf(json + n, sizeof(json) - n, "{\"wersja\": 1, \"zadania\": [");
    for (i = 0; i < 40; i++)
        n += snprintf(json + n, sizeof(json) - n, "%s{\"typ\": \"czujnik\", \"nazwa\": \"C%d\"}",
                      i ? "," : "", i);
    snprintf(json + n, sizeof(json) - n, "]}");
    CHECK(zadania_parsuj(json, z, 3, &bl) == 3);          /* najwyzej max zadan */
    CHECK(jest_blad("zadania[3]"));

    n = snprintf(json, sizeof(json), "{\"wersja\": 1, \"zadania\": [");
    for (i = 0; i < 20; i++)
        n += snprintf(json + n, sizeof(json) - n, "%s{\"typ\": \"x\"}", i ? "," : "");
    snprintf(json + n, sizeof(json) - n, "]}");
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 0);
    CHECK(bl.n == ZAD_BLEDY_MAX && bl.wszystkie == 20);
}

/* Program pracuje z locale uzytkownika (np. pl_PL: przecinek dziesietny),
   a liczby w JSON maja kropke. */
static void test_locale_z_przecinkiem(void)
{
    static const char *const lokale[] = {"pl_PL.UTF-8", "pl_PL.utf8", "de_DE.UTF-8",
                                         "de_DE.utf8", "fr_FR.UTF-8", NULL};
    const char *json = "{\"wersja\": 1, \"zadania\": [{\"typ\": \"czujnik\","
                       " \"nazwa\": \"L\", \"czestotliwosc_hz\": 0.25}]}";
    int i;
    for (i = 0; lokale[i] != NULL; i++)
        if (setlocale(LC_NUMERIC, lokale[i]) != NULL) break;
    if (lokale[i] == NULL) {
        printf("test_locale_z_przecinkiem: brak locale z przecinkiem - pominiety\n");
        return;
    }
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 1);
    CHECK(bl.wszystkie == 0);
    CHECK(z[0].p.czujnik.czestotliwosc == 0.25f);
    CHECK(strcmp(setlocale(LC_NUMERIC, NULL), lokale[i]) == 0);  /* przywrocone */
    setlocale(LC_NUMERIC, "C");
}

static void test_plik(void)
{
    char sciezka[300];
    FILE *fp;
    CHECK(zadania_wczytaj("/nie/ma/takiego/pliku.json", z, ZAD_MAX, &bl) == -1);
    snprintf(sciezka, sizeof(sciezka), "%s/zadania.json", test_home);
    fp = fopen(sciezka, "w");
    CHECK(fp != NULL);
    if (fp == NULL) return;
    fputs("{\"wersja\": 1, \"zadania\": [{\"typ\": \"czujnik\", \"nazwa\": \"Plik\"}]}\n", fp);
    fclose(fp);
    CHECK(zadania_wczytaj(sciezka, z, ZAD_MAX, &bl) == 1);
    CHECK_STR(z[0].nazwa, "Plik");
    remove(sciezka);
}

static void test_uruchom(void)
{
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"budzik\", \"nazwa\": \"Kawa\", \"godzina\": \"10:30\"},"
        " {\"typ\": \"czujnik\", \"nazwa\": \"Temp hala\", \"progi\": [1, 2],"
        "  \"harmonogram\": {\"tryb\": \"seria\", \"interwal_s\": 3, \"wywolan\": 7}}"
        "]}";
    int n, pominiete = -1, i, budz = 0, czuj = 0;

    memset(SysA, 0, sizeof(struct agenda *) * AG_SIZE);
    AgendaMax = 0;
    n = zadania_parsuj(json, z, ZAD_MAX, &bl);
    CHECK(n == 2);
    CHECK(zadania_uruchom(z, n, &pominiete) == 2);
    CHECK(pominiete == 0);
    for (i = 1; i < AG_SIZE; i++) {
        struct agenda *A = SysA[i];
        if (A == NULL) continue;
        if (A->S->decyzje == dec_budz) {
            budz++;
            CHECK_STR(((struct budzik *)A->data)->nazwa, "Kawa");
        } else if (A->S->decyzje == dec_sensor_sim) {
            const struct sensor_sim *S = (const struct sensor_sim *)A->data;
            czuj++;
            CHECK_STR(A->name, "Temp hala");        /* wlasna nazwa zadania */
            CHECK(A->mode == 's' && A->number_of_calls == 7 && A->Interval == 3);
            CHECK(S->thr_min == 1.0f && S->thr_max == 2.0f);
        }
    }
    CHECK(budz == 1 && czuj == 1);

    /* drugi raz: ten sam budzik juz jest (np. z ~/.stud_sys_budz.dat) */
    CHECK(zadania_uruchom(z, n, &pominiete) == 1);
    CHECK(pominiete == 1);
}

int main(void)
{
    test_ustaw_home();
    set_services();
    test_poprawny_plik();
    test_blad_skladni();
    test_korzen();
    test_bledne_zadania();
    test_limit_bledow_i_zadan();
    test_locale_z_przecinkiem();
    test_plik();
    test_uruchom();
    return test_wynik("zadania");
}
