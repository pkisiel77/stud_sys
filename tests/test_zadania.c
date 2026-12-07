/* Testy zadan z pliku JSON (zadania.c): parser, walidacja, wstawianie do agendy. */
#include <locale.h>
#include "blank/moje.h"
#include "konfig.h"
#include "scheduler.h"
#include "dek_budz.h"
#include "sensor_sim.h"
#include "mqtt_pub.h"
#include "reguly.h"
#include "powiadom.h"
#include "zadania.h"
#include "zad_dialog.h"
#include "tv_menu.h"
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

    /* drugi raz: ten sam budzik juz jest (np. dodany wczesniej w aplikacji) */
    CHECK(zadania_uruchom(z, n, &pominiete) == 1);
    CHECK(pominiete == 1);
}

static void czujnik_def(struct zadanie_def *d, const char *nazwa)
{
    memset(d, 0, sizeof(*d));
    d->typ = ZAD_CZUJNIK;
    snprintf(d->nazwa, sizeof(d->nazwa), "%s", nazwa);
    d->p.czujnik.przebieg = 'w';
    d->p.czujnik.amplituda = 5.0f;
    d->p.czujnik.czestotliwosc = 0.1f;
    d->p.czujnik.offset = -2.5f;
    d->p.czujnik.prog_min = 1.0f;
    d->p.czujnik.prog_max = 9.0f;
    d->h.tryb = 's';
    d->h.interwal = 2;
    d->h.wywolan = 4;
    d->h.priorytet = 50;
    d->h.opoznienie = 3;
}

static void test_dopisz(void)
{
    char sciezka[300], *t;
    struct zadanie_def d, spr;
    FILE *fp;
    long dl;
    snprintf(sciezka, sizeof(sciezka), "%s/builder.json", test_home);
    remove(sciezka);

    /* nowy plik, potem dopisanie budzika; locale z przecinkiem */
    setlocale(LC_NUMERIC, "pl_PL.UTF-8");
    czujnik_def(&d, "Builder");
    CHECK(zadania_dopisz(sciezka, &d, &bl) == 0);
    memset(&d, 0, sizeof(d));
    d.typ = ZAD_BUDZIK;
    snprintf(d.nazwa, sizeof(d.nazwa), "%s", "Obiad");
    d.p.budzik.godz = 7; d.p.budzik.min = 5; d.p.budzik.co_ile = 3; d.p.budzik.wyprzedz = 10;
    CHECK(zadania_dopisz(sciezka, &d, &bl) == 1);
    setlocale(LC_NUMERIC, "C");

    CHECK(zadania_wczytaj(sciezka, z, ZAD_MAX, &bl) == 2);
    CHECK(bl.wszystkie == 0);
    CHECK_STR(z[0].nazwa, "Builder");
    CHECK(z[0].p.czujnik.przebieg == 'w' && z[0].h.tryb == 's' && z[0].h.wywolan == 4);
    CHECK(z[0].p.czujnik.czestotliwosc == 0.1f && z[0].p.czujnik.offset == -2.5f);
    CHECK(z[0].h.priorytet == 50 && z[0].h.opoznienie == 3 && z[0].h.interwal == 2);
    CHECK_STR(z[1].nazwa, "Obiad");
    CHECK(z[1].p.budzik.godz == 7 && z[1].p.budzik.min == 5 && z[1].p.budzik.co_ile == 3);
    fp = fopen(sciezka, "rb");
    CHECK(fp != NULL);
    if (fp != NULL) {
        char buf[4096];
        dl = (long)fread(buf, 1, sizeof(buf) - 1, fp);
        buf[dl] = '\0';
        fclose(fp);
        CHECK(strstr(buf, "\"07:05\"") != NULL);
        CHECK(strstr(buf, "0.1,") != NULL || strstr(buf, "0.1\n") != NULL);  /* kropka, 6 cyfr */
    }

    /* bledne zadanie: nic nie zapisane, blad z miejscem */
    czujnik_def(&d, "Zly");
    d.h.interwal = 0;
    CHECK(zadania_sprawdz_def(&d, &spr, &bl) == 0);
    CHECK(jest_blad("zadania[0].harmonogram.interwal_s"));
    CHECK(zadania_dopisz(sciezka, &d, &bl) == -1);
    CHECK(zadania_wczytaj(sciezka, z, ZAD_MAX, &bl) == 2);

    /* zepsuty plik nie jest nadpisywany */
    fp = fopen(sciezka, "w");
    if (fp != NULL) { fputs("{\"wersja\": 1, \"zadania\": [", fp); fclose(fp); }
    czujnik_def(&d, "Dobry");
    CHECK(zadania_dopisz(sciezka, &d, &bl) == -1);
    CHECK(jest_blad("builder.json"));
    fp = fopen(sciezka, "rb");
    t = NULL;
    if (fp != NULL) {
        char buf[64];
        dl = (long)fread(buf, 1, sizeof(buf) - 1, fp);
        buf[dl] = '\0';
        fclose(fp);
        t = strstr(buf, "Dobry");
    }
    CHECK(t == NULL);
    remove(sciezka);
}

static void test_dialog_pola(void)
{
    struct zd_stan st;
    struct zadanie_def d, spr;
    zd_domyslne(&st, 9, 30);
    CHECK(st.fokus == ZD_NAZWA);
    CHECK(zd_widoczne(&st, ZD_GODZ) && !zd_widoczne(&st, ZD_PRZEBIEG));
    zd_klawisz(&st, 0, 'A');
    zd_klawisz(&st, 0, 'b');
    CHECK_STR(st.tekst[ZD_NAZWA], "Ab");
    CHECK(zd_do_def(&st, &d) == 1);
    CHECK(d.typ == ZAD_BUDZIK && d.p.budzik.godz == 9 && d.p.budzik.min == 30);
    CHECK(zadania_sprawdz_def(&d, &spr, &bl) == 1);

    /* czujnik: Shift+Tab na Typ, strzalka w prawo */
    zd_klawisz(&st, 1, TVM_SHIFT_TAB);
    CHECK(st.fokus == ZD_TYP);
    zd_klawisz(&st, 1, FFR);
    CHECK(zd_widoczne(&st, ZD_PRZEBIEG) && !zd_widoczne(&st, ZD_GODZ));
    CHECK(!zd_widoczne(&st, ZD_WYWOLAN));
    st.wybor[ZD_TRYB] = 1;                      /* seria */
    CHECK(zd_widoczne(&st, ZD_WYWOLAN));
    snprintf(st.tekst[ZD_CZEST], sizeof(st.tekst[0]), "0,5");   /* przecinek */
    CHECK(zd_do_def(&st, &d) == 1);
    CHECK(d.typ == ZAD_CZUJNIK && d.h.tryb == 's' && d.h.wywolan == 10);
    CHECK(d.p.czujnik.czestotliwosc == 0.5f);
    snprintf(st.tekst[ZD_PRIOR], sizeof(st.tekst[0]), "1.5");
    CHECK(zd_do_def(&st, &d) == 0 && st.fokus == ZD_PRIOR && st.blad[0] != '\0');
    snprintf(st.tekst[ZD_PRIOR], sizeof(st.tekst[0]), "abc");
    CHECK(zd_do_def(&st, &d) == 0);

    /* Tab po ostatnim polu: Zapisz, Enter -> ZD_ZAPISZ; Esc -> ZD_ANULUJ */
    st.fokus = ZD_OPOZN;
    zd_klawisz(&st, 0, TAB);
    CHECK(st.fokus == ZD_ZAPISZ);
    CHECK(zd_klawisz(&st, 0, CR) == ZD_ZAPISZ);
    CHECK(zd_klawisz(&st, 0, Esc) == ZD_ANULUJ);
}

static void test_mqtt(void)
{
    struct zadanie_def spr;
    const struct mqtt_cfg *c = NULL;
    int i, pom;
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"mqtt\", \"nazwa\": \"Do brokera\", \"broker\": \"10.0.0.5\","
        "  \"port\": 8883, \"topic\": \"hala/1\", \"qos\": 1, \"zrodlo\": \"Temp hala\","
        "  \"harmonogram\": {\"interwal_s\": 5}},"
        " {\"typ\": \"mqtt\", \"nazwa\": \"Domyslne\"},"
        " {\"typ\": \"mqtt\", \"nazwa\": \"Zly\", \"topic\": \"a/#\", \"port\": 0, \"x\": 1}"
        "]}";
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 2);
    CHECK(z[0].typ == ZAD_MQTT && strcmp(z[0].p.mqtt.broker, "10.0.0.5") == 0);
    CHECK(z[0].p.mqtt.port == 8883 && z[0].p.mqtt.qos == 1 && z[0].h.interwal == 5);
    CHECK(strcmp(z[0].p.mqtt.zrodlo, "Temp hala") == 0);
    CHECK(strcmp(z[1].p.mqtt.broker, "localhost") == 0 && z[1].p.mqtt.port == 1883);
    CHECK(strcmp(z[1].p.mqtt.topic, "stud_sys") == 0 && z[1].p.mqtt.zrodlo[0] == '\0');
    CHECK(z[1].h.interwal == 30 && z[1].h.tryb == 'p');      /* domyslnie co 30 s */
    CHECK(bl.wszystkie == 3);
    CHECK(jest_blad("zadania[2].topic") && jest_blad("zadania[2].port") &&
          jest_blad("zadania[2].x"));

    /* zapis i ponowne sprawdzenie daje to samo */
    CHECK(zadania_sprawdz_def(&z[0], &spr, &bl) == 1);
    CHECK(strcmp(spr.p.mqtt.topic, "hala/1") == 0 && strcmp(spr.p.mqtt.zrodlo, "Temp hala") == 0);
    CHECK(spr.p.mqtt.qos == 1 && spr.h.interwal == 5);

    /* do agendy: jedno zadanie mqtt, drugie pominiete (jedno polaczenie) */
    CHECK(!mqtt_w_agendzie());
    CHECK(zadania_uruchom(z, 2, &pom) == 1 && pom == 1);
    CHECK(mqtt_w_agendzie());
    for (i = 1; i <= AgendaMax; i++)
        if (SysA[i] != NULL && (SysA[i]->S)->decyzje == dec_mqtt) {
            c = (const struct mqtt_cfg *)SysA[i]->data;
            CHECK(strcmp(SysA[i]->name, "Do brokera") == 0);
            CHECK(SysA[i]->Interval == 5 && SysA[i]->mode == 'p');
            SysA[i]->number_of_calls = 0;       /* sprzatanie dla kolejnych testow */
        }
    CHECK(c != NULL && strcmp(c->broker, "10.0.0.5") == 0 && c->port == 8883);
    CHECK(c != NULL && strcmp(c->zrodlo, "Temp hala") == 0 && c->qos == 1);
}

static struct agenda *agenda_nazwa(const char *n)
{
    int i;
    for (i = 1; i <= AgendaMax; i++)
        if (SysA[i] != NULL && SysA[i]->number_of_calls != 0 && SysA[i]->name != NULL &&
            strcmp(SysA[i]->name, n) == 0) return SysA[i];
    return NULL;
}

static int ostatnie_zawiera(const char *t)
{
    const struct pow_zdarzenie *e = powiadom_zdarzenie(0);
    return e != NULL && strstr(e->tekst, t) != NULL;
}

static void test_reguly(void)
{
    struct zadanie_def spr;
    struct agenda *A;
    unsigned nr;
    int pom;
    const char *json =
        "{\"wersja\": 1, \"zadania\": ["
        " {\"typ\": \"czujnik\", \"nazwa\": \"Hala R\"},"
        " {\"typ\": \"regula\", \"nazwa\": \"Za goraco\", \"zadanie\": \"Hala R\","
        "  \"warunek\": \">\", \"prog\": 28.5},"
        " {\"typ\": \"regula\", \"nazwa\": \"Stop\", \"zadanie\": \"Hala R\","
        "  \"warunek\": \"<=\", \"prog\": -5, \"akcja\": \"zatrzymaj\"},"
        " {\"typ\": \"regula\", \"nazwa\": \"Za goraco\", \"zadanie\": \"Hala R\","
        "  \"warunek\": \">\", \"prog\": 1},"
        " {\"typ\": \"regula\", \"nazwa\": \"Zla\", \"zadanie\": \"Hala R\","
        "  \"warunek\": \"=\", \"akcja\": \"wyslij\"}"
        "]}";

    CHECK(reguly_warunek('>', 2, 1) && !reguly_warunek('>', 1, 1) && reguly_warunek('g', 1, 1));
    CHECK(reguly_warunek('<', 0, 1) && reguly_warunek('l', 1, 1) && !reguly_warunek('l', 2, 1));

    reguly_wyczysc();
    CHECK(zadania_parsuj(json, z, ZAD_MAX, &bl) == 4);
    CHECK(z[1].typ == ZAD_REGULA && z[1].p.regula.op == '>' && z[1].p.regula.akcja == 'p');
    CHECK(z[1].p.regula.prog == 28.5f && strcmp(z[1].p.regula.zadanie, "Hala R") == 0);
    CHECK(z[2].p.regula.op == 'l' && z[2].p.regula.akcja == 'z');
    CHECK(jest_blad("zadania[4].warunek") && jest_blad("zadania[4].akcja") &&
          jest_blad("zadania[4].prog"));

    CHECK(zadania_sprawdz_def(&z[2], &spr, &bl) == 1);       /* zapis i odczyt */
    CHECK(spr.p.regula.op == 'l' && spr.p.regula.akcja == 'z' && spr.p.regula.prog == -5.0f);

    CHECK(zadania_uruchom(z, 4, &pom) == 3 && pom == 1);     /* druga "Za goraco" pominieta */
    CHECK(reguly_liczba() == 2 && scheduler_po_sekundzie == reguly_ocen);
    A = agenda_nazwa("Hala R");
    CHECK(A != NULL);
    if (A == NULL) return;

    /* bez pomiaru: nic */
    nr = powiadom_numer();
    A->rt.value = 40.0f;
    reguly_ocen();
    CHECK(powiadom_numer() == nr);

    /* przejscie przez prog: jedno zdarzenie, nie co sekunde */
    A->rt.elapsed = 1.0f;
    reguly_ocen();
    CHECK(powiadom_numer() == nr + 1 && ostatnie_zawiera("Za goraco"));
    reguly_ocen();
    CHECK(powiadom_numer() == nr + 1);
    A->rt.value = 20.0f;                                      /* powrot do normy */
    reguly_ocen();
    CHECK(powiadom_numer() == nr + 2 && powiadom_zdarzenie(0)->rodzaj == POW_INFO);

    /* zatrzymaj: zadanie konczy sie */
    A->rt.value = -5.0f;
    reguly_ocen();
    CHECK(A->number_of_calls == 0 && ostatnie_zawiera("Stop"));
    reguly_ocen();                                            /* zadania juz nie ma */
    CHECK(powiadom_numer() == nr + 3);
    reguly_wyczysc();
    CHECK(scheduler_po_sekundzie == NULL);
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
    test_dopisz();
    test_dialog_pola();
    test_mqtt();
    test_reguly();
    return test_wynik("zadania");
}
