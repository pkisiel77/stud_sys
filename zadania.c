/* zadania.c - zadania agendy RT z pliku JSON (opis: zadania.h) */
#include <locale.h>
#include <stdarg.h>
#include "blank/moje.h"
#include "core.h"
#include "loc.h"
#include "scheduler.h"
#include "dek_budz.h"
#include "sensor_sim.h"
#include "mqtt_pub.h"
#include "reguly.h"
#include "powiadom.h"
#include "third_party/cjson/cJSON.h"
#include "zadania.h"

#define ZAD_PLIK_MAX (256 * 1024)   /* wiekszy plik zadan to pomylka */

/* ---------------- bledy ---------------------------------------------- */

static void blad(struct zad_bledy *bl, const char *fmt, ...)
{
    va_list ap;
    bl->wszystkie++;
    if (bl->n >= ZAD_BLEDY_MAX) return;
    va_start(ap, fmt);
    vsnprintf(bl->tekst[bl->n], ZAD_BLAD_DL, fmt, ap);
    va_end(ap);
    bl->n++;
}

/* Miejsce pola: "zadania[1]" + ".godzina" */
static void miejsce(char *buf, size_t n, const char *rodzic, const char *klucz)
{
    if (*rodzic == '\0') snprintf(buf, n, "%s", klucz);
    else snprintf(buf, n, "%s.%s", rodzic, klucz);
}

/* Linia i kolumna (od 1) pozycji poz w tekscie. */
static void linia_kolumna(const char *tekst, const char *poz, int *linia, int *kol)
{
    const char *p;
    *linia = 1;
    *kol = 1;
    for (p = tekst; *p && p < poz; p++) {
        if (*p == '\n') { (*linia)++; *kol = 1; }
        else (*kol)++;
    }
}

/* ---------------- pola ----------------------------------------------- */

/* Kazdy klucz obiektu musi byc na liscie dozwolonych (literowka w nazwie
   pola nie moze przejsc po cichu). Zwraca liczbe nieznanych kluczy. */
static int klucze(const cJSON *o, const char *const dozwolone[], const char *gdzie,
                  struct zad_bledy *bl)
{
    const cJSON *c;
    char m[96];
    int zle = 0, i;
    cJSON_ArrayForEach(c, o) {
        for (i = 0; dozwolone[i] != NULL; i++)
            if (strcmp(c->string, dozwolone[i]) == 0) break;
        if (dozwolone[i] == NULL) {
            miejsce(m, sizeof(m), gdzie, c->string);
            blad(bl, L_ZAD_ERR_UNKNOWN, m);
            zle++;
        }
    }
    return zle;
}

/* Pole calkowite: brak -> domysl (albo blad, gdy wymagane). 0 - blad. */
static int pole_int(const cJSON *o, const char *klucz, int min, int max, int domysl,
                    int wymagane, int *out, const char *gdzie, struct zad_bledy *bl)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, klucz);
    char m[96];
    miejsce(m, sizeof(m), gdzie, klucz);
    if (v == NULL) {
        if (wymagane) { blad(bl, L_ZAD_ERR_MISSING, m); return 0; }
        *out = domysl;
        return 1;
    }
    if (!cJSON_IsNumber(v) || v->valuedouble != (double)(int)v->valuedouble) {
        blad(bl, L_ZAD_ERR_NOT_INT, m);
        return 0;
    }
    if (v->valueint < min || v->valueint > max) {
        blad(bl, L_ZAD_ERR_RANGE_I, m, min, max);
        return 0;
    }
    *out = v->valueint;
    return 1;
}

static int pole_float(const cJSON *o, const char *klucz, double min, double max,
                      float domysl, float *out, const char *gdzie, struct zad_bledy *bl)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, klucz);
    char m[96];
    miejsce(m, sizeof(m), gdzie, klucz);
    if (v == NULL) { *out = domysl; return 1; }
    if (!cJSON_IsNumber(v)) { blad(bl, L_ZAD_ERR_NOT_NUM, m); return 0; }
    if (v->valuedouble < min || v->valuedouble > max) {
        blad(bl, L_ZAD_ERR_RANGE_F, m, min, max);
        return 0;
    }
    *out = (float)v->valuedouble;
    return 1;
}

/* Tekst 1..max_dl znakow. domysl == NULL: pole wymagane. */
static int pole_str(const cJSON *o, const char *klucz, int max_dl, const char *domysl,
                    char *out, size_t n, const char *gdzie, struct zad_bledy *bl)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, klucz);
    char m[96];
    size_t dl;
    miejsce(m, sizeof(m), gdzie, klucz);
    if (v == NULL) {
        if (domysl == NULL) { blad(bl, L_ZAD_ERR_MISSING, m); return 0; }
        snprintf(out, n, "%s", domysl);
        return 1;
    }
    if (!cJSON_IsString(v)) { blad(bl, L_ZAD_ERR_NOT_STR, m); return 0; }
    dl = strlen(v->valuestring);
    if (dl < 1 || (int)dl > max_dl) { blad(bl, L_ZAD_ERR_LEN, m, max_dl); return 0; }
    snprintf(out, n, "%s", v->valuestring);
    return 1;
}

/* Wartosc tekstowa z listy nazwy[] -> kody[i]. */
static int pole_enum(const cJSON *o, const char *klucz, const char *const nazwy[],
                     const char *kody, const char *lista, char domysl, char *out,
                     const char *gdzie, struct zad_bledy *bl)
{
    char txt[32], m[96];
    int i;
    if (cJSON_GetObjectItemCaseSensitive(o, klucz) == NULL) { *out = domysl; return 1; }
    if (!pole_str(o, klucz, (int)sizeof(txt) - 1, NULL, txt, sizeof(txt), gdzie, bl)) return 0;
    for (i = 0; nazwy[i] != NULL; i++)
        if (strcmp(txt, nazwy[i]) == 0) { *out = kody[i]; return 1; }
    miejsce(m, sizeof(m), gdzie, klucz);
    blad(bl, L_ZAD_ERR_ENUM, m, lista);
    return 0;
}

/* ---------------- typy zadan ----------------------------------------- */

static int parsuj_budzik(const cJSON *o, struct zadanie_def *z, const char *gdzie,
                         struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"typ", "nazwa", "godzina", "co_ile_min",
                                            "wyprzedzenie_min", NULL};
    char godz[8], m[96];
    int ok = klucze(o, dozwolone, gdzie, bl) == 0;
    ok &= pole_str(o, "nazwa", ZAD_NAZWA - 1, NULL, z->nazwa, sizeof(z->nazwa), gdzie, bl);
    if (pole_str(o, "godzina", 5, NULL, godz, sizeof(godz), gdzie, bl)) {
        int g, mi;
        char reszta;
        if (sscanf(godz, "%2d:%2d%c", &g, &mi, &reszta) != 2 || strlen(godz) != 5 ||
            g < 0 || g > 23 || mi < 0 || mi > 59) {
            miejsce(m, sizeof(m), gdzie, "godzina");
            blad(bl, L_ZAD_ERR_TIME, m);
            ok = 0;
        } else {
            z->p.budzik.godz = g;
            z->p.budzik.min = mi;
        }
    } else {
        ok = 0;
    }
    ok &= pole_int(o, "co_ile_min", 1, 1440, 2, 0, &z->p.budzik.co_ile, gdzie, bl);
    ok &= pole_int(o, "wyprzedzenie_min", 1, 1440, 15, 0, &z->p.budzik.wyprzedz, gdzie, bl);
    return ok;
}

static int parsuj_harmonogram(const cJSON *o, struct zad_harmonogram *h, const char *gdzie,
                              struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"tryb", "interwal_s", "wywolan", "priorytet",
                                            "opoznienie_s", NULL};
    static const char *const tryby[] = {"staly", "seria", "jednorazowe", NULL};
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, "harmonogram");
    char g[64], m[96];
    int ok;

    h->tryb = 'p';
    h->interwal = 1;
    h->wywolan = -1;
    h->priorytet = 100;
    h->opoznienie = 0;
    if (v == NULL) return 1;
    miejsce(g, sizeof(g), gdzie, "harmonogram");
    if (!cJSON_IsObject(v)) { blad(bl, L_ZAD_ERR_NOT_OBJ, g); return 0; }
    ok = klucze(v, dozwolone, g, bl) == 0;
    ok &= pole_enum(v, "tryb", tryby, "pst", "staly, seria, jednorazowe", 'p', &h->tryb, g, bl);
    ok &= pole_int(v, "interwal_s", 1, 86400, 1, 0, &h->interwal, g, bl);
    ok &= pole_int(v, "priorytet", 1, 255, 100, 0, &h->priorytet, g, bl);
    ok &= pole_int(v, "opoznienie_s", 0, 86400, 0, 0, &h->opoznienie, g, bl);
    if (h->tryb == 's') {
        ok &= pole_int(v, "wywolan", 1, 1000000, 1, 1, &h->wywolan, g, bl);
    } else if (cJSON_GetObjectItemCaseSensitive(v, "wywolan") != NULL) {
        miejsce(m, sizeof(m), g, "wywolan");
        blad(bl, L_ZAD_ERR_WYWOLAN, m);
        ok = 0;
    } else {
        h->wywolan = h->tryb == 't' ? 1 : -1;
    }
    return ok;
}

static int parsuj_czujnik(const cJSON *o, struct zadanie_def *z, const char *gdzie,
                          struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"typ", "nazwa", "przebieg", "amplituda",
                                            "czestotliwosc_hz", "offset", "progi",
                                            "harmonogram", NULL};
    static const char *const przebiegi[] = {"sinus", "prostokat", "pila", "szum", NULL};
    const cJSON *p = cJSON_GetObjectItemCaseSensitive(o, "progi");
    char m[96];
    int ok = klucze(o, dozwolone, gdzie, bl) == 0;

    ok &= pole_str(o, "nazwa", ZAD_NAZWA_RT - 1, NULL, z->nazwa, sizeof(z->nazwa), gdzie, bl);
    ok &= pole_enum(o, "przebieg", przebiegi, "sqwn", "sinus, prostokat, pila, szum", 's',
                    &z->p.czujnik.przebieg, gdzie, bl);
    ok &= pole_float(o, "amplituda", 0.0, 1e6, 10.0f, &z->p.czujnik.amplituda, gdzie, bl);
    ok &= pole_float(o, "czestotliwosc_hz", 0.001, 100.0, 0.1f, &z->p.czujnik.czestotliwosc,
                     gdzie, bl);
    ok &= pole_float(o, "offset", -1e6, 1e6, 20.0f, &z->p.czujnik.offset, gdzie, bl);
    z->p.czujnik.prog_min = 12.0f;
    z->p.czujnik.prog_max = 28.0f;
    if (p != NULL) {
        miejsce(m, sizeof(m), gdzie, "progi");
        if (!cJSON_IsArray(p) || cJSON_GetArraySize(p) != 2 ||
            !cJSON_IsNumber(cJSON_GetArrayItem(p, 0)) ||
            !cJSON_IsNumber(cJSON_GetArrayItem(p, 1)) ||
            cJSON_GetArrayItem(p, 0)->valuedouble >= cJSON_GetArrayItem(p, 1)->valuedouble) {
            blad(bl, L_ZAD_ERR_PROGI, m);
            ok = 0;
        } else {
            z->p.czujnik.prog_min = (float)cJSON_GetArrayItem(p, 0)->valuedouble;
            z->p.czujnik.prog_max = (float)cJSON_GetArrayItem(p, 1)->valuedouble;
        }
    }
    ok &= parsuj_harmonogram(o, &z->h, gdzie, bl);
    return ok;
}

/* Publikacja wartosci zadan do brokera MQTT (mqtt_pub.c). Domyslnie co
   30 s - jak formularz MQTT. */
static int parsuj_mqtt(const cJSON *o, struct zadanie_def *z, const char *gdzie,
                       struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"typ", "nazwa", "broker", "port", "topic",
                                            "qos", "zrodlo", "harmonogram", NULL};
    const cJSON *h = cJSON_GetObjectItemCaseSensitive(o, "harmonogram");
    char m[96];
    int ok = klucze(o, dozwolone, gdzie, bl) == 0;

    ok &= pole_str(o, "nazwa", ZAD_NAZWA_RT - 1, NULL, z->nazwa, sizeof(z->nazwa), gdzie, bl);
    ok &= pole_str(o, "broker", ZAD_MQTT_BROKER - 1, "localhost", z->p.mqtt.broker,
                   sizeof(z->p.mqtt.broker), gdzie, bl);
    ok &= pole_int(o, "port", 1, 65535, 1883, 0, &z->p.mqtt.port, gdzie, bl);
    ok &= pole_int(o, "qos", 0, 2, 0, 0, &z->p.mqtt.qos, gdzie, bl);
    if (pole_str(o, "topic", ZAD_MQTT_TOPIC - 1, "stud_sys", z->p.mqtt.topic,
                 sizeof(z->p.mqtt.topic), gdzie, bl)) {
        if (strpbrk(z->p.mqtt.topic, "+#") != NULL) {   /* wzorce sa tylko do subskrypcji */
            miejsce(m, sizeof(m), gdzie, "topic");
            blad(bl, L_ZAD_ERR_TOPIC, m);
            ok = 0;
        }
    } else {
        ok = 0;
    }
    if (cJSON_GetObjectItemCaseSensitive(o, "zrodlo") != NULL)
        ok &= pole_str(o, "zrodlo", ZAD_NAZWA_RT - 1, NULL, z->p.mqtt.zrodlo,
                       sizeof(z->p.mqtt.zrodlo), gdzie, bl);
    ok &= parsuj_harmonogram(o, &z->h, gdzie, bl);
    if (h == NULL || cJSON_GetObjectItemCaseSensitive(h, "interwal_s") == NULL)
        z->h.interwal = 30;
    return ok;
}

/* Regula: warunek na wartosci innego zadania i akcja (reguly.h). */
static int parsuj_regule(const cJSON *o, struct zadanie_def *z, const char *gdzie,
                         struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"typ", "nazwa", "zadanie", "warunek", "prog",
                                            "akcja", NULL};
    static const char *const ops[] = {">", ">=", "<", "<=", NULL};
    static const char *const akcje[] = {"powiadom", "zatrzymaj", NULL};
    char m[96];
    int ok = klucze(o, dozwolone, gdzie, bl) == 0;

    ok &= pole_str(o, "nazwa", ZAD_NAZWA_RT - 1, NULL, z->nazwa, sizeof(z->nazwa), gdzie, bl);
    ok &= pole_str(o, "zadanie", ZAD_NAZWA_RT - 1, NULL, z->p.regula.zadanie,
                   sizeof(z->p.regula.zadanie), gdzie, bl);
    if (cJSON_GetObjectItemCaseSensitive(o, "warunek") == NULL) {
        miejsce(m, sizeof(m), gdzie, "warunek");
        blad(bl, L_ZAD_ERR_MISSING, m);
        ok = 0;
    } else {
        ok &= pole_enum(o, "warunek", ops, ">g<l", ">, >=, <, <=", '>', &z->p.regula.op,
                        gdzie, bl);
    }
    if (cJSON_GetObjectItemCaseSensitive(o, "prog") == NULL) {
        miejsce(m, sizeof(m), gdzie, "prog");
        blad(bl, L_ZAD_ERR_MISSING, m);
        ok = 0;
    } else {
        ok &= pole_float(o, "prog", -1e6, 1e6, 0.0f, &z->p.regula.prog, gdzie, bl);
    }
    ok &= pole_enum(o, "akcja", akcje, "pz", "powiadom, zatrzymaj", 'p', &z->p.regula.akcja,
                    gdzie, bl);
    return ok;
}

/* ---------------- plik ----------------------------------------------- */

int zadania_parsuj(const char *json, struct zadanie_def *out, int max, struct zad_bledy *bl)
{
    static const char *const dozwolone[] = {"wersja", "zadania", NULL};
    static const char *const typy[] = {"budzik", "czujnik", "mqtt", "regula", NULL};
    cJSON *root;
    const cJSON *lista, *o;
    int wersja = 0, n = 0, i = 0;

    memset(bl, 0, sizeof(*bl));
    {
        /* JSON ma zawsze kropke dziesietna, a cJSON (strtod) czyta liczby
           wedlug LC_NUMERIC - w programie po setlocale(LC_ALL, "") np.
           pl_PL z przecinkiem. Na czas parsowania: locale "C". */
        char stare[64];
        const char *lc = setlocale(LC_NUMERIC, NULL);
        snprintf(stare, sizeof(stare), "%s", lc != NULL ? lc : "C");
        setlocale(LC_NUMERIC, "C");
        root = cJSON_ParseWithOpts(json, NULL, 1);
        setlocale(LC_NUMERIC, stare);
    }
    if (root == NULL) {
        int linia, kol;
        const char *poz = cJSON_GetErrorPtr();
        linia_kolumna(json, poz != NULL ? poz : json, &linia, &kol);
        blad(bl, L_ZAD_ERR_SYNTAX, linia, kol);
        return 0;
    }
    lista = cJSON_GetObjectItemCaseSensitive(root, "zadania");
    if (!cJSON_IsObject(root) || !cJSON_IsArray(lista)) {
        blad(bl, "%s", L_ZAD_ERR_ROOT);
        cJSON_Delete(root);
        return 0;
    }
    klucze(root, dozwolone, "", bl);
    if (pole_int(root, "wersja", 1, 1, 1, 1, &wersja, "", bl) == 0) {
        cJSON_Delete(root);
        return 0;
    }
    cJSON_ArrayForEach(o, lista) {
        char gdzie[32];
        struct zadanie_def z;
        char typ = 0;
        int ok;
        snprintf(gdzie, sizeof(gdzie), "zadania[%d]", i++);
        if (n >= max) { blad(bl, L_ZAD_ERR_TOO_MANY, gdzie, max); break; }
        memset(&z, 0, sizeof(z));
        z.nr = i - 1;
        if (!cJSON_IsObject(o)) { blad(bl, L_ZAD_ERR_NOT_OBJ, gdzie); continue; }
        if (cJSON_GetObjectItemCaseSensitive(o, "typ") == NULL) {
            char m[96];
            miejsce(m, sizeof(m), gdzie, "typ");
            blad(bl, L_ZAD_ERR_MISSING, m);
            continue;
        }
        if (!pole_enum(o, "typ", typy, "bcmr", "budzik, czujnik, mqtt, regula", 0, &typ,
                       gdzie, bl))
            continue;
        if (typ == 'b') {
            z.typ = ZAD_BUDZIK;
            ok = parsuj_budzik(o, &z, gdzie, bl);
        } else if (typ == 'm') {
            z.typ = ZAD_MQTT;
            ok = parsuj_mqtt(o, &z, gdzie, bl);
        } else if (typ == 'r') {
            z.typ = ZAD_REGULA;
            ok = parsuj_regule(o, &z, gdzie, bl);
        } else {
            z.typ = ZAD_CZUJNIK;
            ok = parsuj_czujnik(o, &z, gdzie, bl);
        }
        if (ok) out[n++] = z;
    }
    cJSON_Delete(root);
    return n;
}

/* Cala zawartosc pliku (do zwolnienia free()); NULL - nie da sie przeczytac. */
static char *wczytaj_tekst(const char *sciezka)
{
    FILE *fp = fopen(sciezka, "rb");
    char *buf;
    long dl;
    if (fp == NULL) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0 || (dl = ftell(fp)) < 0 || dl > ZAD_PLIK_MAX ||
        fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return NULL;
    }
    buf = (char *)malloc((size_t)dl + 1);
    if (buf == NULL) { fclose(fp); return NULL; }
    if (fread(buf, 1, (size_t)dl, fp) != (size_t)dl) { free(buf); fclose(fp); return NULL; }
    buf[dl] = '\0';
    fclose(fp);
    return buf;
}

int zadania_wczytaj(const char *sciezka, struct zadanie_def *out, int max,
                    struct zad_bledy *bl)
{
    char *buf = wczytaj_tekst(sciezka);
    int n;
    memset(bl, 0, sizeof(*bl));
    if (buf == NULL) return -1;
    n = zadania_parsuj(buf, out, max, bl);
    free(buf);
    return n;
}

/* ---------------- zapis (builder zadan) ------------------------------ */

/* float -> double z 6 cyframi znaczacymi: 0.1f zapisuje sie jako 0.1,
   nie 0.100000001490116. */
static double liczba(float v)
{
    char buf[32];
    snprintf(buf, sizeof(buf), "%.6g", (double)v);
    return strtod(buf, NULL);
}

static void harmonogram_do_json(cJSON *o, const struct zad_harmonogram *zh)
{
    cJSON *h = cJSON_AddObjectToObject(o, "harmonogram");
    cJSON_AddStringToObject(h, "tryb", zh->tryb == 's' ? "seria" :
                                       zh->tryb == 't' ? "jednorazowe" : "staly");
    cJSON_AddNumberToObject(h, "interwal_s", zh->interwal);
    if (zh->tryb == 's') cJSON_AddNumberToObject(h, "wywolan", zh->wywolan);
    cJSON_AddNumberToObject(h, "priorytet", zh->priorytet);
    cJSON_AddNumberToObject(h, "opoznienie_s", zh->opoznienie);
}

static cJSON *zadanie_do_json(const struct zadanie_def *z)
{
    cJSON *o = cJSON_CreateObject();
    if (o == NULL) return NULL;
    if (z->typ == ZAD_REGULA) {
        cJSON_AddStringToObject(o, "typ", "regula");
        cJSON_AddStringToObject(o, "nazwa", z->nazwa);
        cJSON_AddStringToObject(o, "zadanie", z->p.regula.zadanie);
        cJSON_AddStringToObject(o, "warunek", reguly_op_tekst(z->p.regula.op));
        cJSON_AddNumberToObject(o, "prog", liczba(z->p.regula.prog));
        cJSON_AddStringToObject(o, "akcja", z->p.regula.akcja == 'z' ? "zatrzymaj" : "powiadom");
    } else if (z->typ == ZAD_MQTT) {
        cJSON_AddStringToObject(o, "typ", "mqtt");
        cJSON_AddStringToObject(o, "nazwa", z->nazwa);
        cJSON_AddStringToObject(o, "broker", z->p.mqtt.broker);
        cJSON_AddNumberToObject(o, "port", z->p.mqtt.port);
        cJSON_AddStringToObject(o, "topic", z->p.mqtt.topic);
        cJSON_AddNumberToObject(o, "qos", z->p.mqtt.qos);
        if (z->p.mqtt.zrodlo[0] != '\0') cJSON_AddStringToObject(o, "zrodlo", z->p.mqtt.zrodlo);
        harmonogram_do_json(o, &z->h);
    } else if (z->typ == ZAD_BUDZIK) {
        char godz[8];
        snprintf(godz, sizeof(godz), "%02d:%02d", z->p.budzik.godz % 100, z->p.budzik.min % 100);
        cJSON_AddStringToObject(o, "typ", "budzik");
        cJSON_AddStringToObject(o, "nazwa", z->nazwa);
        cJSON_AddStringToObject(o, "godzina", godz);
        cJSON_AddNumberToObject(o, "co_ile_min", z->p.budzik.co_ile);
        cJSON_AddNumberToObject(o, "wyprzedzenie_min", z->p.budzik.wyprzedz);
    } else {
        static const char kody[] = "sqwn";
        static const char *const przebiegi[] = {"sinus", "prostokat", "pila", "szum"};
        const char *p = strchr(kody, z->p.czujnik.przebieg);
        cJSON *progi;
        cJSON_AddStringToObject(o, "typ", "czujnik");
        cJSON_AddStringToObject(o, "nazwa", z->nazwa);
        cJSON_AddStringToObject(o, "przebieg", przebiegi[p != NULL && *p ? p - kody : 0]);
        cJSON_AddNumberToObject(o, "amplituda", liczba(z->p.czujnik.amplituda));
        cJSON_AddNumberToObject(o, "czestotliwosc_hz", liczba(z->p.czujnik.czestotliwosc));
        cJSON_AddNumberToObject(o, "offset", liczba(z->p.czujnik.offset));
        progi = cJSON_AddArrayToObject(o, "progi");
        cJSON_AddItemToArray(progi, cJSON_CreateNumber(liczba(z->p.czujnik.prog_min)));
        cJSON_AddItemToArray(progi, cJSON_CreateNumber(liczba(z->p.czujnik.prog_max)));
        harmonogram_do_json(o, &z->h);
    }
    return o;
}

/* cJSON_Print z kropka dziesietna niezaleznie od LC_NUMERIC. */
static char *drukuj(const cJSON *o)
{
    char stare[64], *t;
    const char *lc = setlocale(LC_NUMERIC, NULL);
    snprintf(stare, sizeof(stare), "%s", lc != NULL ? lc : "C");
    setlocale(LC_NUMERIC, "C");
    t = cJSON_Print(o);
    setlocale(LC_NUMERIC, stare);
    return t;
}

static cJSON *parsuj_c(const char *t)
{
    char stare[64];
    cJSON *o;
    const char *lc = setlocale(LC_NUMERIC, NULL);
    snprintf(stare, sizeof(stare), "%s", lc != NULL ? lc : "C");
    setlocale(LC_NUMERIC, "C");
    o = cJSON_ParseWithOpts(t, NULL, 1);
    setlocale(LC_NUMERIC, stare);
    return o;
}

int zadania_sprawdz_def(const struct zadanie_def *z, struct zadanie_def *out,
                        struct zad_bledy *bl)
{
    cJSON *root = cJSON_CreateObject(), *lista, *o = zadanie_do_json(z);
    char *t;
    int n = 0;
    memset(bl, 0, sizeof(*bl));
    if (root == NULL || o == NULL) {
        cJSON_Delete(root);
        cJSON_Delete(o);
        blad(bl, "%s", L_ZAD_ERR_MEM);
        return 0;
    }
    cJSON_AddNumberToObject(root, "wersja", 1);
    lista = cJSON_AddArrayToObject(root, "zadania");
    cJSON_AddItemToArray(lista, o);
    t = drukuj(root);
    cJSON_Delete(root);
    if (t == NULL) { blad(bl, "%s", L_ZAD_ERR_MEM); return 0; }
    n = zadania_parsuj(t, out, 1, bl);
    free(t);
    return n == 1 && bl->wszystkie == 0;
}

/* Korzen pliku zadan do zmiany: istniejacy plik albo nowy (brak pliku).
   NULL - plik jest, ale nie jest poprawnym JSON-em zadan (blad w bl). */
static cJSON *wczytaj_korzen(const char *sciezka, struct zad_bledy *bl)
{
    char *tekst = wczytaj_tekst(sciezka);
    cJSON *root, *lista;
    if (tekst == NULL) {
        FILE *test = fopen(sciezka, "rb");
        if (test != NULL) {                     /* jest, ale za duzy albo nieczytelny */
            fclose(test);
            blad(bl, L_ZAD_ERR_FILE_BAD, sciezka);
            return NULL;
        }
        root = cJSON_CreateObject();            /* nowy plik */
        if (root == NULL) { blad(bl, "%s", L_ZAD_ERR_MEM); return NULL; }
        cJSON_AddNumberToObject(root, "wersja", 1);
        cJSON_AddArrayToObject(root, "zadania");
        return root;
    }
    root = parsuj_c(tekst);
    free(tekst);
    lista = root != NULL ? cJSON_GetObjectItemCaseSensitive(root, "zadania") : NULL;
    if (root == NULL || !cJSON_IsObject(root) || !cJSON_IsArray(lista)) {
        /* zepsutego pliku nie nadpisujemy - uzytkownik moze go poprawic */
        cJSON_Delete(root);
        blad(bl, L_ZAD_ERR_FILE_BAD, sciezka);
        return NULL;
    }
    return root;
}

/* Zapis korzenia przez plik tymczasowy (przerwany zapis nie psuje
   pliku); zwalnia root. 0 - ok, -1 - blad w bl. */
static int zapisz_korzen(const char *sciezka, cJSON *root, struct zad_bledy *bl)
{
    char *t = drukuj(root), tmp[300];
    FILE *fp;
    int ok;
    cJSON_Delete(root);
    if (t == NULL) { blad(bl, "%s", L_ZAD_ERR_MEM); return -1; }
    snprintf(tmp, sizeof(tmp), "%s.tmp", sciezka);
    fp = fopen(tmp, "wb");
    ok = fp != NULL && fputs(t, fp) >= 0 && fputc('\n', fp) != EOF;
    if (fp != NULL && fclose(fp) != 0) ok = 0;
    free(t);
    if (!ok || rename(tmp, sciezka) != 0) {
        remove(tmp);
        blad(bl, L_ZAD_ERR_WRITE, sciezka);
        return -1;
    }
    return 0;
}

int zadania_dopisz(const char *sciezka, const struct zadanie_def *z, struct zad_bledy *bl)
{
    struct zadanie_def spr;
    cJSON *root, *lista;
    int nr;

    if (!zadania_sprawdz_def(z, &spr, bl)) return -1;
    if ((root = wczytaj_korzen(sciezka, bl)) == NULL) return -1;
    lista = cJSON_GetObjectItemCaseSensitive(root, "zadania");
    nr = cJSON_GetArraySize(lista);
    if (nr >= ZAD_MAX) {
        cJSON_Delete(root);
        blad(bl, L_ZAD_ERR_FILE_FULL, sciezka, ZAD_MAX);
        return -1;
    }
    cJSON_AddItemToArray(lista, zadanie_do_json(z));
    return zapisz_korzen(sciezka, root, bl) == 0 ? nr : -1;
}

int zadania_zapisz_budziki(const char *sciezka, const struct zadanie_def *b, int n,
                           struct zad_bledy *bl)
{
    cJSON *root, *lista, *o, *nast;
    int i;
    memset(bl, 0, sizeof(*bl));
    if ((root = wczytaj_korzen(sciezka, bl)) == NULL) return -1;
    lista = cJSON_GetObjectItemCaseSensitive(root, "zadania");
    for (o = lista->child; o != NULL; o = nast) {   /* bez starych budzikow */
        const cJSON *typ = cJSON_GetObjectItemCaseSensitive(o, "typ");
        struct zadanie_def tmp;
        struct zad_bledy ign;
        nast = o->next;
        memset(&ign, 0, sizeof(ign));
        /* budzik z bledem nie trafil do agendy - zostaje do poprawienia */
        if (cJSON_IsString(typ) && strcmp(typ->valuestring, "budzik") == 0 &&
            parsuj_budzik(o, &tmp, "", &ign))
            cJSON_Delete(cJSON_DetachItemViaPointer(lista, o));
    }
    for (i = 0; i < n; i++) {
        if (b[i].typ != ZAD_BUDZIK) continue;
        if (cJSON_GetArraySize(lista) >= ZAD_MAX) {
            cJSON_Delete(root);
            blad(bl, L_ZAD_ERR_FILE_FULL, sciezka, ZAD_MAX);
            return -1;
        }
        cJSON_AddItemToArray(lista, zadanie_do_json(&b[i]));
    }
    return zapisz_korzen(sciezka, root, bl);
}

int zadania_sprawdz(const char *sciezka)
{
    static struct zadanie_def z[ZAD_MAX];
    struct zad_bledy bl;
    int n = zadania_wczytaj(sciezka, z, ZAD_MAX, &bl), i;

    if (n < 0) {
        printf(L_ZAD_CHK_NO_FILE, sciezka);
        return 2;
    }
    for (i = 0; i < n; i++) {
        if (z[i].typ == ZAD_BUDZIK)
            printf(L_ZAD_CHK_BUDZIK, z[i].nr, z[i].nazwa, z[i].p.budzik.godz, z[i].p.budzik.min,
                   z[i].p.budzik.co_ile, z[i].p.budzik.wyprzedz);
        else if (z[i].typ == ZAD_REGULA)
            printf(L_ZAD_CHK_REGULA, z[i].nr, z[i].nazwa, z[i].p.regula.zadanie,
                   reguly_op_tekst(z[i].p.regula.op), (double)z[i].p.regula.prog,
                   z[i].p.regula.akcja == 'z' ? "zatrzymaj" : "powiadom");
        else if (z[i].typ == ZAD_MQTT)
            printf(L_ZAD_CHK_MQTT, z[i].nr, z[i].nazwa, z[i].p.mqtt.broker, z[i].p.mqtt.port,
                   z[i].p.mqtt.topic, z[i].p.mqtt.zrodlo[0] ? z[i].p.mqtt.zrodlo : "*",
                   z[i].h.interwal);
        else
            printf(L_ZAD_CHK_CZUJNIK, z[i].nr, z[i].nazwa,
                   z[i].h.tryb == 'p' ? "staly" : z[i].h.tryb == 's' ? "seria" : "jednorazowe",
                   z[i].h.interwal, z[i].h.priorytet);
    }
    for (i = 0; i < bl.n; i++) printf(L_ZAD_CHK_ERR, sciezka, bl.tekst[i]);
    if (bl.wszystkie > bl.n) printf(L_ZAD_CHK_MORE, bl.wszystkie - bl.n);
    if (bl.wszystkie == 0) {
        printf(L_ZAD_CHK_OK, sciezka, n);
        return 0;
    }
    printf(L_ZAD_CHK_SUMMARY, sciezka, bl.wszystkie, n);
    return 1;
}

const char *zadania_sciezka_domyslna(void)
{
    static char path[256];
    const char *home = getenv("HOME");
    snprintf(path, sizeof(path), "%s/.stud_sys_zadania.json", home ? home : ".");
    return path;
}

/* ---------------- agenda --------------------------------------------- */

static int budzik_istnieje(const struct zadanie_def *z)
{
    int i;
    for (i = 1; i < AG_SIZE; i++) {
        const struct agenda *A = SysA[i];
        const struct budzik *B;
        if (A == NULL || A->S == NULL || A->S->decyzje != dec_budz || A->number_of_calls == 0)
            continue;
        B = (const struct budzik *)A->data;
        if (B->godz == z->p.budzik.godz && B->min == z->p.budzik.min &&
            strcmp(B->nazwa, z->nazwa) == 0) return 1;
    }
    return 0;
}

static int uruchom_budzik(const struct zadanie_def *z)
{
    struct agenda *A = service_default(dec_budz);
    struct budzik *B;
    int poz;
    if (A == NULL) return -1;
    B = (struct budzik *)A->data;
    memset(B, 0, sizeof(*B));
    snprintf(B->nazwa, sizeof(B->nazwa), "%s", z->nazwa);
    B->godz = z->p.budzik.godz;
    B->min = z->p.budzik.min;
    B->co_ile = z->p.budzik.co_ile;
    B->wyprzedz = z->p.budzik.wyprzedz;
    A->mode = 's';
    ustaw_czas_budzika(A, B);
    poz = insert_to_agenda(A);
    free_agenda_mem(A);
    return poz;
}

static int uruchom_czujnik(const struct zadanie_def *z)
{
    struct agenda *A = service_default(dec_sensor_sim);
    struct sensor_sim *S;
    char *nazwa;
    int poz;
    if (A == NULL) return -1;
    S = (struct sensor_sim *)A->data;
    S->waveform = z->p.czujnik.przebieg;
    S->amplitude = z->p.czujnik.amplituda;
    S->frequency = z->p.czujnik.czestotliwosc;
    S->offset = z->p.czujnik.offset;
    S->thr_min = z->p.czujnik.prog_min;
    S->thr_max = z->p.czujnik.prog_max;
    A->mode = z->h.tryb;
    A->number_of_calls = z->h.wywolan;
    A->Interval = z->h.interwal;
    A->delay = (float)z->h.opoznienie;
    A->prior = z->h.priorytet;
    A->cur_prior = A->prior;
    /* wlasna nazwa zadania zamiast nazwy uslugi (insert_to_agenda ja kopiuje) */
    nazwa = (char *)malloc(strlen(z->nazwa) + 1);
    if (nazwa != NULL) {
        strcpy(nazwa, z->nazwa);
        if (A->name != A->S->name) free(A->name);
        A->name = nazwa;
    }
    poz = insert_to_agenda(A);
    free_agenda_mem(A);
    return poz;
}

static int uruchom_mqtt(const struct zadanie_def *z)
{
    struct mqtt_cfg cfg;
    mqtt_cfg_domyslna(&cfg);
    snprintf(cfg.broker, sizeof(cfg.broker), "%s", z->p.mqtt.broker);
    snprintf(cfg.topic, sizeof(cfg.topic), "%s", z->p.mqtt.topic);
    snprintf(cfg.zrodlo, sizeof(cfg.zrodlo), "%s", z->p.mqtt.zrodlo);
    cfg.port = z->p.mqtt.port;
    cfg.qos = z->p.mqtt.qos;
    cfg.interval = z->h.interwal;
    return mqtt_wstaw(&cfg, z->nazwa, z->h.tryb, z->h.wywolan, z->h.priorytet,
                      z->h.opoznienie);
}

int zadania_uruchom(const struct zadanie_def *z, int n, int *pominiete)
{
    int i, wstawione = 0, pom = 0;
    for (i = 0; i < n; i++) {
        int poz;
        if (z[i].typ == ZAD_BUDZIK) {
            if (budzik_istnieje(&z[i])) { pom++; continue; }
            poz = uruchom_budzik(&z[i]);
        } else if (z[i].typ == ZAD_MQTT) {
            if (mqtt_w_agendzie()) { pom++; continue; }
            poz = uruchom_mqtt(&z[i]);
        } else if (z[i].typ == ZAD_REGULA) {
            struct regula r;
            int w;
            memset(&r, 0, sizeof(r));
            snprintf(r.nazwa, sizeof(r.nazwa), "%.*s", (int)sizeof(r.nazwa) - 1, z[i].nazwa);
            snprintf(r.zadanie, sizeof(r.zadanie), "%s", z[i].p.regula.zadanie);
            r.op = z[i].p.regula.op;
            r.akcja = z[i].p.regula.akcja;
            r.prog = z[i].p.regula.prog;
            w = reguly_dodaj(&r);
            if (w == 0) { pom++; continue; }
            poz = w > 0 ? 0 : -1;
        } else {
            poz = uruchom_czujnik(&z[i]);
        }
        if (poz >= 0) wstawione++;
    }
    if (pominiete != NULL) *pominiete = pom;
    return wstawione;
}

static char zad_plik[256];  /* plik zadan biezacej sesji (zadania_start) */

const char *zadania_plik_sesji(void)
{
    return zad_plik[0] != '\0' ? zad_plik : zadania_sciezka_domyslna();
}

int zadania_start(const char *sciezka)
{
    static struct zadanie_def z[ZAD_MAX];
    struct zad_bledy bl;
    const char *plik = sciezka != NULL ? sciezka : zadania_sciezka_domyslna();
    int n, i, wstawione, pominiete;

    snprintf(zad_plik, sizeof(zad_plik), "%s", plik);
    budz_migruj_dat(plik);      /* stary ~/.stud_sys_budz.dat -> JSON (jednorazowo) */
    n = zadania_wczytaj(plik, z, ZAD_MAX, &bl);
    if (n < 0) {
        if (sciezka == NULL) return 0;          /* brak domyslnego pliku to nie blad */
        powiadom(POW_ALARM, L_POW_ZAD_NO_FILE, plik);
        return -1;
    }
    for (i = 0; i < bl.n; i++) powiadom(POW_ALARM, L_POW_ZAD_ERR, bl.tekst[i]);
    if (bl.wszystkie > bl.n) powiadom(POW_ALARM, L_ZAD_MORE, bl.wszystkie - bl.n);
    wstawione = zadania_uruchom(z, n, &pominiete);
    for (i = 0; i < n; i++)     /* literowka w nazwie zadania reguly */
        if (z[i].typ == ZAD_REGULA && !reguly_zadanie_istnieje(z[i].p.regula.zadanie))
            powiadom(POW_ALARM, L_POW_REG_NO_TASK, z[i].nazwa, z[i].p.regula.zadanie);
    powiadom(bl.wszystkie > 0 ? POW_ALARM : POW_INFO, L_POW_ZAD_OK, wstawione, pominiete,
             bl.wszystkie);
    return wstawione;
}
