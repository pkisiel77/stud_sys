/* Testy jednostkowe dziennika zdarzen (powiadom.c). */
#include "powiadom.h"
#include "test_util.h"

static void test_kolejnosc_i_licznik(void)
{
    const struct pow_zdarzenie *z;
    unsigned n0;
    powiadom_wyczysc();
    n0 = powiadom_numer();
    CHECK(powiadom_liczba() == 0);
    CHECK(powiadom_zdarzenie(0) == NULL);

    powiadom(POW_INFO, "pierwsze %d", 1);
    powiadom(POW_ALARM, "drugie");
    CHECK(powiadom_liczba() == 2);
    CHECK(powiadom_nieprzeczytane() == 2);
    CHECK(powiadom_numer() == n0 + 2);
    z = powiadom_zdarzenie(0);               /* najnowsze */
    CHECK(z != NULL && z->rodzaj == POW_ALARM);
    CHECK_STR(z->tekst, "drugie");
    CHECK_STR(powiadom_zdarzenie(1)->tekst, "pierwsze 1");
    CHECK(powiadom_zdarzenie(2) == NULL);
    CHECK(powiadom_zdarzenie(-1) == NULL);

    powiadom_przeczytane();
    CHECK(powiadom_nieprzeczytane() == 0);
    CHECK(powiadom_liczba() == 2);           /* dziennik zostaje */
}

static void test_zawiniecie_i_obciecie(void)
{
    char dlugi[200];
    int i;
    powiadom_wyczysc();
    for (i = 0; i < POW_MAX + 5; i++) powiadom(POW_INFO, "z%d", i);
    CHECK(powiadom_liczba() == POW_MAX);
    CHECK(powiadom_nieprzeczytane() == POW_MAX);
    CHECK_STR(powiadom_zdarzenie(0)->tekst, "z20");
    CHECK_STR(powiadom_zdarzenie(POW_MAX - 1)->tekst, "z5");

    memset(dlugi, 'x', sizeof(dlugi) - 1);
    dlugi[sizeof(dlugi) - 1] = 0;
    powiadom(POW_INFO, "%s", dlugi);
    CHECK((int)strlen(powiadom_zdarzenie(0)->tekst) == POW_TEXT - 1);
}

int main(void)
{
    test_kolejnosc_i_licznik();
    test_zawiniecie_i_obciecie();
    return test_wynik("powiadom");
}
