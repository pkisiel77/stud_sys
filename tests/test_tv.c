/* Testy jednostkowe tekstow w stylu Turbo Vision (tv.c): znaczniki "~X~",
   dopasowanie paska klawiszy do szerokosci ekranu i klawisze rozwijanego
   menu (tv_menu.c). */
#include "tv.h"
#include "tv_menu.h"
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
    /* pozycja z odstepem: 10 + 2, 8 + 2, 11 + 2 = 35 kolumn */
    CHECK(tv_status_ile(p, 3, 80) == 3);
    CHECK(tv_status_ile(p, 3, 35) == 3);
    CHECK(tv_status_ile(p, 3, 34) == 2);
    CHECK(tv_status_ile(p, 3, 12) == 1);
    CHECK(tv_status_ile(p, 3, 11) == 0);
    CHECK(tv_status_ile(p, 0, 80) == 0);
}

static const struct tvm_pozycja m_plik[] = {
    {"~N~owy", "N", 'n'},
    {NULL, NULL, TVM_SEPARATOR},
    {"~K~oniec", "Esc", 27},
};
static const struct tvm_pozycja m_widok[] = {
    {NULL, NULL, TVM_SEPARATOR},
    {"~Z~darzenia", "Z", 'z'},
    {"~O~dswiez", NULL, 'r'},
};
static const struct tvm_menu menu[] = {
    {"~S~ystem", m_plik, 3},
    {"~W~idok", m_widok, 3},
};

static void test_menu_alt(void)
{
    CHECK(tvm_alt_litera(16) == 'q');
    CHECK(tvm_alt_litera(31) == 's');
    CHECK(tvm_alt_litera(17) == 'w');
    CHECK(tvm_alt_litera(50) == 'm');
    CHECK(tvm_alt_litera(72) == 0);     /* strzalka w gore */
    CHECK(tvm_alt_litera(68) == 0);     /* F10 */
    CHECK(tvm_menu_litery(menu, 2, 'w') == 1);
    CHECK(tvm_menu_litery(menu, 2, 'S') == 0);
    CHECK(tvm_menu_litery(menu, 2, 'x') == -1);
    CHECK(tvm_x(menu, 0) == 1);
    CHECK(tvm_x(menu, 1) == 1 + 6 + 4);
}

static void test_menu_klawisze(void)
{
    struct tvm_stan s;
    tvm_otworz(menu, 2, &s, 1);
    CHECK(s.menu == 1 && s.poz == 1);   /* separator pominiety */
    CHECK(tvm_klawisz(menu, 2, &s, 1, DOWN) == TVM_DALEJ && s.poz == 2);
    CHECK(tvm_klawisz(menu, 2, &s, 1, DOWN) == TVM_DALEJ && s.poz == 1);  /* zawija */
    CHECK(tvm_klawisz(menu, 2, &s, 1, UP) == TVM_DALEJ && s.poz == 2);
    CHECK(tvm_klawisz(menu, 2, &s, 0, CR) == 'r');
    CHECK(tvm_klawisz(menu, 2, &s, 1, FFR) == TVM_DALEJ && s.menu == 0 && s.poz == 0);
    CHECK(tvm_klawisz(menu, 2, &s, 1, LEFT) == TVM_DALEJ && s.menu == 1);
    CHECK(tvm_klawisz(menu, 2, &s, 1, 31) == TVM_DALEJ && s.menu == 0);   /* Alt+S */
    CHECK(tvm_klawisz(menu, 2, &s, 1, End) == TVM_DALEJ && s.poz == 2);
    CHECK(tvm_klawisz(menu, 2, &s, 1, UP) == TVM_DALEJ && s.poz == 0);
    CHECK(tvm_klawisz(menu, 2, &s, 0, 'K') == 27);  /* litera pozycji */
    CHECK(tvm_klawisz(menu, 2, &s, 0, 'x') == TVM_DALEJ);
    CHECK(tvm_klawisz(menu, 2, &s, 0, 27) == TVM_ANULUJ);
    CHECK(tvm_klawisz(menu, 2, &s, 1, TVM_F10) == TVM_ANULUJ);
}

static void test_dialog_klawisze(void)
{
    const char *const p[] = {"~T~ak", "~N~ie", "~A~nuluj"};
    int f = 0;
    CHECK(tvm_alt_cyfra(TVM_ALT_1) == 1);
    CHECK(tvm_alt_cyfra(TVM_ALT_1 + 8) == 9);
    CHECK(tvm_alt_cyfra(TVM_ALT_1 + 9) == 0);
    CHECK(tvm_alt_cyfra(31) == 0);
    CHECK(tvd_klawisz(p, 3, &f, 0, TAB) == TVM_DALEJ && f == 1);
    CHECK(tvd_klawisz(p, 3, &f, 1, FFR) == TVM_DALEJ && f == 2);
    CHECK(tvd_klawisz(p, 3, &f, 0, TAB) == TVM_DALEJ && f == 0);       /* zawija */
    CHECK(tvd_klawisz(p, 3, &f, 1, TVM_SHIFT_TAB) == TVM_DALEJ && f == 2);
    CHECK(tvd_klawisz(p, 3, &f, 1, LEFT) == TVM_DALEJ && f == 1);
    CHECK(tvd_klawisz(p, 3, &f, 0, CR) == 1);
    CHECK(tvd_klawisz(p, 3, &f, 0, 'a') == 2 && f == 2);
    CHECK(tvd_klawisz(p, 3, &f, 0, 'T') == 0);
    CHECK(tvd_klawisz(p, 3, &f, 0, 'x') == TVM_DALEJ);
    CHECK(tvd_klawisz(p, 3, &f, 0, Esc) == TVM_ANULUJ);
    CHECK(tvd_klawisz(p, 3, &f, 1, TVM_ALT_F3) == TVM_ANULUJ);
}

int main(void)
{
    test_dl();
    test_status_ile();
    test_menu_alt();
    test_menu_klawisze();
    test_dialog_klawisze();
    return test_wynik("test_tv");
}
