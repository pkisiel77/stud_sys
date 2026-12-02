/* Testy jednostkowe tekstow w stylu Turbo Vision (tv.c): znaczniki "~X~"
   i dopasowanie status line do szerokosci ekranu. */
#include "tv.h"
#include "test_util.h"

static void test_dl(void)
{
    CHECK(tv_dl("") == 0);
    CHECK(tv_dl("Koniec") == 6);
    CHECK(tv_dl("~Esc~ Koniec") == 10);
    CHECK(tv_dl("~1-3~ Otworz") == 10);
    CHECK(tv_dl("~~") == 0);
}

static void test_status_ile(void)
{
    const char *p[] = {"~Esc~ Koniec", "~N~ Budzik", "~Z~ Zdarzenia"};
    /* 1 + 10 + 2 + 8 + 2 + 11 = 34 kolumny */
    CHECK(tv_status_ile(p, 3, 80) == 3);
    CHECK(tv_status_ile(p, 3, 34) == 3);
    CHECK(tv_status_ile(p, 3, 33) == 2);
    CHECK(tv_status_ile(p, 3, 11) == 1);
    CHECK(tv_status_ile(p, 3, 10) == 0);
    CHECK(tv_status_ile(p, 0, 80) == 0);
}

int main(void)
{
    test_dl();
    test_status_ile();
    return test_wynik("test_tv");
}
