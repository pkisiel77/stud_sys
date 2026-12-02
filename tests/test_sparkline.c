/* Testy jednostkowe historii pomiarow i wykresu ASCII (sparkline.c). */
#include "sparkline.h"
#include "test_util.h"

static void test_hist(void)
{
    struct hist h;
    float out[HIST_MAX + 8];
    int i, n;

    hist_clear(&h);
    CHECK(hist_last(&h, out, 10) == 0);

    for (i = 1; i <= 3; i++) hist_push(&h, (float)i);
    n = hist_last(&h, out, 10);             /* mniej probek niz max */
    CHECK(n == 3);
    CHECK(out[0] == 1.0f && out[2] == 3.0f); /* od najstarszej */

    n = hist_last(&h, out, 2);              /* tylko najnowsze */
    CHECK(n == 2);
    CHECK(out[0] == 2.0f && out[1] == 3.0f);

    for (i = 4; i <= HIST_MAX + 10; i++) hist_push(&h, (float)i); /* zawiniecie */
    n = hist_last(&h, out, HIST_MAX + 8);
    CHECK(n == HIST_MAX);
    CHECK(out[0] == 11.0f);
    CHECK(out[HIST_MAX - 1] == (float)(HIST_MAX + 10));
    CHECK(hist_last(&h, out, 0) == 0);
}

static void test_sparkline(void)
{
    float v[] = {0.0f, 7.0f, 3.5f, -5.0f, 20.0f};
    char out[8];
    CHECK(sparkline(v, 5, 0.0f, 7.0f, out) == 5);
    CHECK_STR(out, " #= #");                /* poza zakresem - skrajne znaki */
    sparkline(v, 2, 1.0f, 1.0f, out);       /* zerowy przedzial: srodkowy znak */
    CHECK_STR(out, "==");
    CHECK(sparkline(v, 0, 0.0f, 1.0f, out) == 0);
    CHECK_STR(out, "");
}

int main(void)
{
    test_hist();
    test_sparkline();
    return test_wynik("sparkline");
}
