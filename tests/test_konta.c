/* Testy jednostkowe kont operatorow (konta.c). */
#include "konta.h"
#include "test_util.h"

static void test_sprawdz(void)
{
    CHECK(konto_sprawdz("student", "st") == ROLA_STUDENT);
    CHECK(konto_sprawdz("admin", "admin") == ROLA_ADMIN);
    CHECK(konto_sprawdz("student", "admin") == ROLA_BRAK);  /* cudze haslo */
    CHECK(konto_sprawdz("admin", "") == ROLA_BRAK);
    CHECK(konto_sprawdz("Admin", "admin") == ROLA_BRAK);    /* wielkosc liter */
    CHECK(konto_sprawdz("nikt", "st") == ROLA_BRAK);
    CHECK(konto_sprawdz(NULL, "st") == ROLA_BRAK);
    CHECK(konto_sprawdz("student", NULL) == ROLA_BRAK);
}

static void test_sesja(void)
{
    konto_wyloguj();
    CHECK_STR(konto_operator(), "");
    CHECK(konto_rola() == ROLA_BRAK);

    CHECK(konto_zaloguj("student", "zle") == ROLA_BRAK);
    CHECK_STR(konto_operator(), "");                 /* nieudane nie loguje */

    CHECK(konto_zaloguj("admin", "admin") == ROLA_ADMIN);
    CHECK_STR(konto_operator(), "admin");
    CHECK(konto_rola() == ROLA_ADMIN);

    CHECK(konto_zaloguj("student", "zle") == ROLA_BRAK);
    CHECK(konto_rola() == ROLA_ADMIN);               /* sesja bez zmian */

    konto_wyloguj();
    CHECK_STR(konto_operator(), "");
    CHECK(konto_rola() == ROLA_BRAK);
    CHECK_STR(konto_nazwa_roli(ROLA_BRAK), "-");
}

int main(void)
{
    test_sprawdz();
    test_sesja();
    return test_wynik("konta");
}
