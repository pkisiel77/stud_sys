/* Testy jednostkowe dziennika harmonogramu RT (rtlog.c). */
#include "rtlog.h"
#include "test_util.h"

static void test_kolejnosc(void)
{
    rtlog_wyczysc();
    CHECK(rtlog_liczba() == 0);
    CHECK(rtlog_wpis(0) == NULL);
    rtlog_dodaj(RTLOG_DODANO, "Budzik", 5, 100);
    rtlog_dodaj(RTLOG_USUNIETO, "Budzik", 5, 101);
    CHECK(rtlog_liczba() == 2);
    CHECK(rtlog_wpis(0)->rodzaj == RTLOG_USUNIETO);
    CHECK(rtlog_wpis(0)->czas == 101);
    CHECK(rtlog_wpis(1)->rodzaj == RTLOG_DODANO);
    CHECK_STR(rtlog_wpis(1)->nazwa, "Budzik");
    CHECK(rtlog_wpis(2) == NULL);
    CHECK(rtlog_wpis(-1) == NULL);
}

static void test_skladanie_aktywacji(void)
{
    int i;
    rtlog_wyczysc();
    for (i = 0; i < 10; i++) rtlog_dodaj(RTLOG_KOLEJKA, "Czujnik", 3, 200 + i);
    CHECK(rtlog_liczba() == 1);
    CHECK(rtlog_wpis(0)->ile == 10);
    CHECK(rtlog_wpis(0)->czas == 209);
    /* inne zlecenie przerywa serie */
    rtlog_dodaj(RTLOG_KOLEJKA, "Budzik", 5, 210);
    rtlog_dodaj(RTLOG_KOLEJKA, "Czujnik", 3, 211);
    CHECK(rtlog_liczba() == 3);
    CHECK(rtlog_wpis(0)->ile == 1);
    /* dodanie/usuniecie nie sa skladane */
    rtlog_dodaj(RTLOG_DODANO, "X", 1, 212);
    rtlog_dodaj(RTLOG_DODANO, "X", 1, 213);
    CHECK(rtlog_liczba() == 5);
    CHECK(rtlog_suma(RTLOG_KOLEJKA) == 12);
    CHECK(rtlog_suma(RTLOG_DODANO) == 2);
    CHECK(rtlog_suma(99) == 0);
}

static void test_zawiniecie_i_nazwa(void)
{
    char nazwa[16];
    int i;
    rtlog_wyczysc();
    for (i = 0; i < RTLOG_MAX + 3; i++) {
        snprintf(nazwa, sizeof(nazwa), "z%d", i);
        rtlog_dodaj(RTLOG_DODANO, nazwa, 0, i);
    }
    CHECK(rtlog_liczba() == RTLOG_MAX);
    CHECK_STR(rtlog_wpis(0)->nazwa, "z66");
    CHECK_STR(rtlog_wpis(RTLOG_MAX - 1)->nazwa, "z3");
    CHECK(rtlog_suma(RTLOG_DODANO) == RTLOG_MAX + 3);

    rtlog_dodaj(RTLOG_PELNA, "bardzo dluga nazwa zlecenia RT ponad limit", 0, 0);
    CHECK((int)strlen(rtlog_wpis(0)->nazwa) == RTLOG_NAME - 1);
    rtlog_dodaj(RTLOG_PELNA, NULL, 0, 0);
    CHECK_STR(rtlog_wpis(0)->nazwa, "?");
}

int main(void)
{
    test_kolejnosc();
    test_skladanie_aktywacji();
    test_zawiniecie_i_nazwa();
    return test_wynik("rtlog");
}
