/* Testy jednostkowe uslugi Budzik.
   Plik wlacza budz.c, zeby sprawdzic takze funkcje static; ten test jest
   linkowany ze wszystkimi modulami oprocz budz.c (CMakeLists.txt). */
#include "budz.c"
#include "konfig.h"
#include "test_util.h"

#include <math.h>
#include <unistd.h>

/* ---------------- budz_format_pozostalo ---------------- */
static void test_format_pozostalo(void)
{
    char buf[20];
    budz_format_pozostalo(0.0f, buf, sizeof(buf));
    CHECK_STR(buf, "00:00");
    budz_format_pozostalo(59.6f, buf, sizeof(buf));    /* zaokraglenie w gore */
    CHECK_STR(buf, "01:00");
    budz_format_pozostalo(125.0f, buf, sizeof(buf));
    CHECK_STR(buf, "02:05");
    budz_format_pozostalo(3725.0f, buf, sizeof(buf));  /* od godziny: hh:mm:ss */
    CHECK_STR(buf, "01:02:05");
    budz_format_pozostalo(-5.0f, buf, sizeof(buf));    /* ujemne = 0 */
    CHECK_STR(buf, "00:00");
    budz_format_pozostalo(1.0e6f, buf, sizeof(buf));   /* godziny obciete do 99 */
    CHECK(strncmp(buf, "99:", 3) == 0);
    budz_format_pozostalo(3725.0f, buf, 4);            /* maly bufor: bez przepelnienia */
    CHECK_STR(buf, "01:");
}

/* ---------------- budz_pozostalo_teraz ---------------- */
static void test_pozostalo_teraz(void)
{
    struct agenda A;
    float left;
    memset(&A, 0, sizeof(A));
    sek_akt = time(NULL) - 30;
    A.delay = 100.0f;
    left = budz_pozostalo_teraz(&A);
    CHECK(left >= 69.0f && left <= 70.0f);
    A.delay = 10.0f;                       /* termin minal: 0, nie wartosc ujemna */
    CHECK(budz_pozostalo_teraz(&A) == 0.0f);
    CHECK(budz_pozostalo_teraz(NULL) == 0.0f);
}

/* ---------------- ustaw_czas_budzika ----------------
   Wynik zalezy od biezacej minuty doby, wiec godzine budzika liczymy
   wzgledem "teraz". Gdy w trakcie wywolania zmieni sie minuta, powtarzamy. */
struct wynik_czasu {
    struct agenda A;
    struct budzik B;
    int sek;               /* sekunda minuty w chwili wywolania */
};

static struct wynik_czasu ustaw(char mode, int dmin_od_teraz, int co_ile, int wyprzedz)
{
    struct wynik_czasu w;
    int godz, min, sek, m1, m2, cel;
    do {
        memset(&w, 0, sizeof(w));
        m1 = czas_zegarowy(&godz, &min, &sek);
        cel = ((m1 + dmin_od_teraz) % 1440 + 1440) % 1440;
        w.A.mode = mode;
        w.B.godz = cel / 60;
        w.B.min = cel % 60;
        w.B.co_ile = co_ile;
        w.B.wyprzedz = wyprzedz;
        ustaw_czas_budzika(&w.A, &w.B);
        w.sek = sek;
        m2 = czas_zegarowy(&godz, &min, &sek);
    } while (m1 != m2 || sek < w.sek);
    return w;
}

static int delay_okolo(float delay, long oczekiwane_sek)
{
    return fabsf(delay - (float)oczekiwane_sek) <= 1.0f;
}

static void test_ustaw_czas_przed_oknem(void)
{
    /* budzik za 10 min, monity od 5 min przed: pierwszy za 5 min */
    struct wynik_czasu w = ustaw('s', 10, 1, 5);
    CHECK(delay_okolo(w.A.delay, 5 * 60L - w.sek));
    CHECK(w.A.Interval == 60);
    CHECK(w.A.number_of_calls == 6);   /* wyprzedz/co_ile + 1 */
    CHECK(w.B.mod_time == 0);
    CHECK(w.B.poprz_godz_budz == w.B.godz && w.B.poprz_min_budz == w.B.min);
}

static void test_ustaw_czas_w_oknie(void)
{
    /* budzik za 2 min, wyprzedzenie 5 min: okno juz trwa, alarm od razu */
    struct wynik_czasu w = ustaw('s', 2, 1, 5);
    CHECK(w.A.delay == 0.0f);
}

static void test_ustaw_czas_nastepna_doba(void)
{
    /* godzina minela 10 min temu: budzik na jutro */
    struct wynik_czasu w = ustaw('s', -10, 1, 5);
    CHECK(delay_okolo(w.A.delay, (1440L - 15L) * 60L - w.sek));
}

static void test_ustaw_czas_tryby(void)
{
    struct wynik_czasu w;

    w = ustaw('s', 30, 2, 0);          /* bez wyprzedzenia: jednorazowy */
    CHECK(w.A.mode == 't');
    CHECK(w.A.number_of_calls == 1);

    w = ustaw('p', 30, 2, 10);         /* permanentny */
    CHECK(w.A.number_of_calls == -1);
    CHECK(w.A.Interval == 120);

    w = ustaw('s', 30, 20, 5);         /* co_ile > wyprzedz: przyciete */
    CHECK(w.B.co_ile == 5);
    CHECK(w.A.Interval == 300);

    w = ustaw('s', 30, 0, 5);          /* co_ile < 1: co najmniej 1 min */
    CHECK(w.B.co_ile == 1);
}

static void test_ustaw_czas_godzina_25(void)
{
    struct agenda A;
    struct budzik B;
    memset(&A, 0, sizeof(A));
    memset(&B, 0, sizeof(B));
    A.mode = 's';
    B.godz = 25;
    B.co_ile = 1;
    B.wyprzedz = 1;
    ustaw_czas_budzika(&A, &B);
    CHECK(B.godz == 1);
}

/* ------ migracja ~/.stud_sys_budz.dat i zapis budzikow do JSON ------ */
static void zapisz_rekord(FILE *fp, const char *nazwa, int godz, int min,
                          int co_ile, int wyprzedz, char mode)
{
    struct budz_rekord_pliku rec;
    memset(&rec, 0, sizeof(rec));
    snprintf(rec.nazwa, sizeof(rec.nazwa), "%s", nazwa);
    rec.godz = godz;
    rec.min = min;
    rec.co_ile = co_ile;
    rec.wyprzedz = wyprzedz;
    rec.mode = mode;
    fwrite(&rec, sizeof(rec), 1, fp);
}

static int policz_budziki(void)
{
    int i, n = 0;
    for (i = 1; i <= AgendaMax; i++)
        if (SysA[i] != NULL && (SysA[i]->S)->decyzje == dec_budz) n++;
    return n;
}

/* Zwalnia wpisy agendy po poprzednim tescie (scheduler_init() przydziela
   bufory raportow, wiec wolamy go tylko raz, w main). */
static void wyczysc_agende(void)
{
    int i;
    for (i = 1; i <= AgendaMax && i < AG_SIZE; i++) {
        free_agenda_mem(SysA[i]);
        SysA[i] = NULL;
    }
    AgendaMax = 0;
}

static const char *json_sciezka(void)
{
    static char p[300];
    snprintf(p, sizeof(p), "%s/.stud_sys_zadania.json", test_home);
    return p;
}

static int istnieje(const char *p)
{
    FILE *fp = fopen(p, "rb");
    if (fp == NULL) return 0;
    fclose(fp);
    return 1;
}

static void stary_plik(int count, int z_rekordami)
{
    FILE *fp = fopen(budz_sciezka(), "wb");
    CHECK(fp != NULL);
    if (fp == NULL) return;
    fwrite(&count, sizeof(int), 1, fp);
    if (z_rekordami) {
        zapisz_rekord(fp, "Demo", 7, 30, 1, 1, 's');
        zapisz_rekord(fp, "Kawa", 15, 5, 2, 4, 'p');
    }
    fclose(fp);
}

static void test_migracja(void)
{
    static struct zadanie_def z[ZAD_MAX];
    struct zad_bledy bl;
    char migr[300];
    snprintf(migr, sizeof(migr), "%s.migrated", budz_sciezka());
    remove(json_sciezka());
    remove(migr);

    stary_plik(2, 1);
    CHECK(budz_migruj_dat(json_sciezka()) == 2);
    CHECK(zadania_wczytaj(json_sciezka(), z, ZAD_MAX, &bl) == 2);
    CHECK(z[0].typ == ZAD_BUDZIK && strcmp(z[0].nazwa, "Demo") == 0);
    CHECK(z[0].p.budzik.godz == 7 && z[0].p.budzik.min == 30 && z[0].p.budzik.co_ile == 1);
    CHECK(strcmp(z[1].nazwa, "Kawa") == 0 && z[1].p.budzik.wyprzedz == 4);
    CHECK(!istnieje(budz_sciezka()) && istnieje(migr));   /* stary plik: kopia */
    CHECK(budz_migruj_dat(json_sciezka()) == 0);          /* jednorazowo */

    /* ten sam stary plik jeszcze raz: budziki juz sa w JSON - bez dubli */
    stary_plik(2, 1);
    CHECK(budz_migruj_dat(json_sciezka()) == 0);
    CHECK(zadania_wczytaj(json_sciezka(), z, ZAD_MAX, &bl) == 2);
    CHECK(!istnieje(budz_sciezka()));
    remove(migr);
}

static void test_migracja_bledna(void)
{
    static struct zadanie_def z[ZAD_MAX];
    struct zad_bledy bl;
    FILE *fp;
    remove(json_sciezka());
    stary_plik(-1, 0);                                  /* uszkodzony licznik */
    CHECK(budz_migruj_dat(json_sciezka()) == -1);
    CHECK(istnieje(budz_sciezka()));                    /* zostaje do oceny */
    CHECK(!istnieje(json_sciezka()));
    remove(budz_sciezka());
    CHECK(budz_migruj_dat(json_sciezka()) == 0);        /* brak starego pliku */

    /* 0 i zly tryb w starym pliku: wartosci domyslne */
    fp = fopen(budz_sciezka(), "wb");
    if (fp != NULL) {
        int count = 1;
        fwrite(&count, sizeof(int), 1, fp);
        zapisz_rekord(fp, "Zero", 12, 0, 0, 0, 'x');
        fclose(fp);
    }
    CHECK(budz_migruj_dat(json_sciezka()) == 1);
    CHECK(zadania_wczytaj(json_sciezka(), z, ZAD_MAX, &bl) == 1);
    CHECK(z[0].p.budzik.co_ile == 2 && z[0].p.budzik.wyprzedz == 15);
    {
        char migr[300];
        snprintf(migr, sizeof(migr), "%s.migrated", budz_sciezka());
        remove(migr);
    }
}

static void test_zapis_json(void)
{
    static struct zadanie_def z[ZAD_MAX];
    struct zad_bledy bl;
    FILE *fp;
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"czujnik\", \"nazwa\": \"Temp\"},"
        " {\"typ\": \"budzik\", \"nazwa\": \"Zly\", \"godzina\": \"25:00\"},"
        " {\"typ\": \"budzik\", \"nazwa\": \"Stary\", \"godzina\": \"06:00\"}]}";
    int n, i;

    wyczysc_agende();
    fp = fopen(json_sciezka(), "w");
    CHECK(fp != NULL);
    if (fp == NULL) return;
    fputs(json, fp);
    fclose(fp);
    /* w agendzie dwa budziki (Stary zostal usuniety w aplikacji) */
    n = zadania_parsuj("{\"wersja\": 1, \"zadania\": ["
                       "{\"typ\": \"budzik\", \"nazwa\": \"A\", \"godzina\": \"08:00\"},"
                       "{\"typ\": \"budzik\", \"nazwa\": \"B\", \"godzina\": \"09:15\"}]}",
                       z, ZAD_MAX, &bl);
    CHECK(n == 2 && zadania_uruchom(z, n, NULL) == 2);
    CHECK(policz_budziki() == 2);
    budz_zapisz_do_pliku();
    n = zadania_wczytaj(json_sciezka(), z, ZAD_MAX, &bl);
    CHECK(n == 3 && bl.wszystkie == 1);      /* Zly (25:00) zostal w pliku */
    CHECK(strstr(bl.tekst[0], "zadania[1].godzina") != NULL);
    CHECK(z[0].typ == ZAD_CZUJNIK && strcmp(z[0].nazwa, "Temp") == 0);   /* bez zmian */
    CHECK(strcmp(z[1].nazwa, "A") == 0 && strcmp(z[2].nazwa, "B") == 0);
    for (i = 0; i < n; i++) CHECK(strcmp(z[i].nazwa, "Stary") != 0);

    /* usuniecie budzika w aplikacji (number_of_calls = 0) trafia do pliku */
    for (i = 1; i <= AgendaMax; i++)
        if (SysA[i] != NULL && (SysA[i]->S)->decyzje == dec_budz &&
            strcmp(((struct budzik *)SysA[i]->data)->nazwa, "A") == 0)
            SysA[i]->number_of_calls = 0;
    budz_zapisz_do_pliku();
    CHECK(zadania_wczytaj(json_sciezka(), z, ZAD_MAX, &bl) == 2);
    CHECK(strcmp(z[1].nazwa, "B") == 0 && bl.wszystkie == 1);
    remove(json_sciezka());
}

int main(void)
{
    test_ustaw_home();
    set_services();
    scheduler_init();

    test_format_pozostalo();
    test_pozostalo_teraz();
    test_ustaw_czas_przed_oknem();
    test_ustaw_czas_w_oknie();
    test_ustaw_czas_nastepna_doba();
    test_ustaw_czas_tryby();
    test_ustaw_czas_godzina_25();
    test_migracja();
    test_migracja_bledna();
    test_zapis_json();

    wyczysc_agende();
    remove(budz_sciezka());
    rmdir(test_home);
    return test_wynik("budzik");
}
