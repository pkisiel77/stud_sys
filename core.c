#define _MAIN_MODUL_
#define _WEWY_TERM_
// #define _NCURSES_  // Defined in Makefile with -D_NCURSES_
#include "blank/moje.h"
#include "core.h"
#include "tv.h"
#include "zadania.h"
struct agenda* Agenda = NULL;
int X_time = 30, X_tyt = 1, Liczba_opcji; /* X_tyt: poczatek paska informacyjnego (tv.h) */
// kolory poczatkowe
/* kolory w stylu Turbo Vision (tv.h): formularze jak szare dialogi, pole
   wpisu jak linia wpisu, zegar i tytul w szarym pasku menu */
unsigned int attr = TV_DLG | TERM_FLUSH;
unsigned int at_wpis = TV_INPUT | TERM_FLUSH;
unsigned int attr_time = TV_BAR | TERM_FLUSH;
unsigned int attr_title = TV_BAR | TERM_FLUSH;
#include "konfig.h"
#include "dek_budz.h"   /* budz_blankiet, budz_wczytaj_z_pliku */
#include "mqtt_pub.h"   /* mqtt_auto_start */
#include "sensor_sim.h" /* demonstracyjny monitor IoT */
#include "sys_rep.h"    /* czytelny dashboard stanu systemu */
#include "loc.h"
#include "rap_bl.h"
#include "scheduler.h"
#include "desktop.h"    /* pulpit - ekran startowy */
#include "login.h"      /* ekran logowania przed pulpitem */
#include "konta.h"
#include "admin.h"      /* dec_admin - ikona O systemie */
/* ----------------------------------------------------------- */
static int open_sys(void);
/* ------------------------------------------------------------ */
struct Service* Service;
unsigned short int NODE_NO = 1;
signed char _TYP_KONSOLI_ = -1;
static int if_graf = 0, YZ_max_text, Yz_max_graf, Y_MAX_graf = 34;
int y_shift = 0;
/* ---------------------------------------------------------------- */
/* ---------------------------------------------------------------- */
#define PATH_LOG   "/tmp/stud_sys.log"

static int ZapiszDoLog(char* sciezka, char* tryb);
static int build_presentation_menu(char* menu_view[], int menu_map[], char* graph_text);
static int zaloguj(void);
/* ---------------------------------------------------------------- */
/* Ikony pulpitu w kolejnosci pozycji menu prezentacyjnego
   (build_presentation_menu: Budzik, Demo IoT, Stan systemu, a dla
   administratora takze O systemie i MQTT). */
static const struct desktop_app desk_apps[] = {
    {L_DESK_ICON_BUDZIK, L_DESK_DESC_BUDZIK},
    {L_DESK_ICON_IOT, L_DESK_DESC_IOT},
    {L_DESK_ICON_STATUS, L_DESK_DESC_STATUS},
    {L_DESK_ICON_ADMIN, L_DESK_DESC_ADMIN},
    {L_DESK_ICON_MQTT, L_DESK_DESC_MQTT},
};

#define DESK_APPS_N ((int)(sizeof(desk_apps) / sizeof(desk_apps[0])))
#define DESK_APPS_USER 3  /* ikony kazdego operatora; dalsze - tylko administrator */

/*******************************************************************/

static const char* zadania_plik = NULL; /* --zadania PLIK (NULL - domyslny) */

static void uzycie(const char* prog)
{
    fprintf(stderr, L_CORE_USAGE, prog, prog);
}

int main(int argc, char* argv[])
{
    int ret, Ret, l_poz_menu, a;
    int poz_menu = 0; /* pozycja kursora w menu (Ret to numer uslugi) */
    char* graf_text[2] = {L_CORE_MODE_GRAPH, L_CORE_MODE_TEXT};
    char* menu_view[L_SYS + 3];
    int menu_map[L_SYS + 3];
    int visible_options;
    /* ---------------------------------------------------------------- */

    for (a = 1; a < argc; a++)
    {
        if (strcmp(argv[a], "--zadania") == 0 && a + 1 < argc) zadania_plik = argv[++a];
        else if (strcmp(argv[a], "--sprawdz") == 0 && a + 1 < argc && argc == 3)
            return zadania_sprawdz(argv[++a]); /* bez terminala: raport na stdout */
        else { uzycie(argv[0]); return 2; }
    }

    InitConsole();
    term_fill(TERM_WHITE | TERM_BLACK_BG);
    Cls();
    Liczba_opcji = open_sys();
    /* Ignore long-lived allocations created during system startup when
       reporting per-session memory growth in the report engine. */
    lwmallp = lwmall;
    Ret = Liczba_opcji - 1;
    term_fill(TERM_WHITE | TERM_BLUE_BG);
    /* ------------------------------------------------------------- */
    YZ_max_text = MY_MAX;
    Yz_max_graf = YZ_max_text;
    visible_options = build_presentation_menu(menu_view, menu_map, graf_text[0]);
    Ret = 0;
    l_poz_menu = visible_options - 1;
    MYR_MAX = MY_MAX - 1;
    if (visible_options > DESK_APPS_N) visible_options = DESK_APPS_N; /* ikona na kazda pozycje menu */
    Yz_max_graf = Y_MAX_graf;
    if (if_graf != 0) if_graf = otworz_graf_blank(0, 0, -1, -1, Yz_max_graf, TERM_WHITE | TERM_BLACK_BG);
    Ret = zaloguj() ? 0 : -1;
    while (Ret != -1)
    {
        /* moduly administracyjne widzi tylko administrator */
        l_poz_menu = konto_rola() == ROLA_ADMIN ? DESK_APPS_N : DESK_APPS_USER;
        if (l_poz_menu > visible_options) l_poz_menu = visible_options;
        poz_menu = desktop_run(desk_apps, l_poz_menu, poz_menu);
        Ret = poz_menu;
        if (Ret == DESKTOP_LOGOUT)
        {
            ZapiszDoLog(PATH_LOG, "WYLOGOWANIE");
            konto_wyloguj();
            poz_menu = 0;
            Ret = zaloguj() ? 0 : -1;
            continue;
        }
        if (Ret < 0)
        {
            break;
        }

        if (menu_map[Ret] < 0)
        {
            if (menu_view[Ret] != NULL)
            {
                if (if_graf != 0)
                {
                    if_graf = Endgraph(); /* ------ przechodzimy na tekstowy ---- */
                    MY_MAX = YZ_max_text;
                    MYR_MAX = MY_MAX - 1;
                    y_shift = 0;
                }
                else /* ------ przechodzimy na graficzny --- */
                {
                    MY_MAX = Yz_max_graf;
                    MYR_MAX = MY_MAX - 1;
                    //y_shift=12;
                    // okno w trybie graficznym spada o 12 jednostek
                    setcursor(nocursor);
                    if_graf = otworz_graf_blank(0, 0, -1, -1, Yz_max_graf, TERM_WHITE | TERM_BLACK_BG);
                }
                menu_view[Ret] = graf_text[if_graf];
                continue;
            }
        }

        Ret = menu_map[Ret];
        if (Ret == L_SYS - 1)
        {
            sensor_sim_start_demo();
            sys_status_dashboard();
            Ret = 0;
            continue;
        }
        if (Ret == L_SYS)
        {
            sys_status_dashboard();
            Ret = 0;
            continue;
        }
        Service = Serv[Ret];
        Agenda = NULL;
        {
            int Nr_rekordu = 0, npzl = 0, kto = 0, r_pocz = 0;
            ret = raporty(Serv[Ret]->kod_uslugi, Nr_rekordu, npzl, kto, r_pocz, Serv[Ret]->l_rek_max, Serv[Ret]);
        }
    }
    zamknij_raporty();
    term_fill(TERM_WHITE | TERM_BLACK_BG);
    Endgraph();
    CloseConsole();
    ZapiszDoLog(PATH_LOG, "KONIEC PRACY");
    (void)ret;
    return 0;
}

/* Ekran logowania; zapisuje wynik w logu. Zwraca 1 gdy operator zalogowany. */
static int zaloguj(void)
{
    char wpis[64];
    if (login_run() == ROLA_BRAK)
    {
        ZapiszDoLog(PATH_LOG, "LOGOWANIE NIEUDANE");
        return 0;
    }
    snprintf(wpis, sizeof(wpis), "LOGOWANIE %s", konto_operator());
    ZapiszDoLog(PATH_LOG, wpis);
    return 1;
}

static int build_presentation_menu(char* menu_view[], int menu_map[], char* graph_text)
{
    int idx = 0, i;
    menu_view[idx] = Menu[1];
    menu_map[idx] = 1;
    idx++;
    menu_view[idx] = L_CORE_MENU_IOT_DEMO;
    menu_map[idx] = L_SYS - 1;
    idx++;
    menu_view[idx] = Menu[L_SYS];
    menu_map[idx] = L_SYS;
    idx++;
    /* tylko dla administratora (DESK_APPS_USER): O systemie i MQTT */
    for (i = 1; i < L_SYS; i++)
    {
        if (Serv[i]->decyzje == dec_admin || Serv[i]->decyzje == dec_mqtt)
        {
            menu_view[idx] = Menu[i];
            menu_map[idx] = i;
            idx++;
        }
    }
    (void)graph_text;
    menu_view[idx] = NULL;
    return idx;
}

/* -------------------------------------------------------------------- */
static int open_sys(void)
{
    int liczba_opcji, i;
    struct agenda* A;
    liczba_opcji = set_services();
    otworz_raporty(0);
    scheduler_init();
    /* ------------------- Ustawiamy zlecenie sprawdzania ---------- */
    {
        int rozmiar, zl = 0;
        AgendaMax = 0;
        rozmiar = Serv[zl]->str_size;
        /* zlecenie systemowe SysA[0] zyje do konca programu: malloc bez licznika lwmall */
        A = (struct agenda*)malloc(rozmiar);
        A->S = Serv[zl];
        A->data = (A + 1);
        A->mode = 'p';
        A->number_of_calls = -1;
        A->Interval = 1;
        A->prior = 200;
        A->prior_plus = 0;
        { const char* sn = (A->S)->name; int snlen = sn ? (int)strlen(sn)+1 : 1;
          A->name = (char*)malloc(snlen); if(A->name) memcpy(A->name, sn ? sn : "", snlen); }
        A->state = 0;
        A->delay = 0;
        A->last_time = sek_akt;
        SysA[0] = A;
    }
    wewy_abort_off();
    wpis_danych_bez_potwierdz();
def_haslo("st", "Student");
    haslo_nieaktywne();
    for (i = 0; i < liczba_opcji; i++)
    {
        int kod_uslugi, rek0, kolor = 0, ramka = 1, max_l_data_blank = 100;
        int rap_idx;
        kod_uslugi = Serv[i]->kod_uslugi;
        rek0 = 0;
        rap_idx = def_Report(kod_uslugi, -1, rek0, rek0 + Serv[i]->l_rek_max - 1, Serv[i]->str_size,
                             Serv[i]->name, kolor, ramka, Serv[i]->D, max_l_data_blank, Serv[i]->typ_bazy,
                             Serv[i]->def_blankiet, Serv[i]->dane_rap_bl, Serv[i]->wpis_rap_bl);
        if (rap_idx < 0)
        {
            komunikat_ent(MY_MAX, X_L0, ATTR_A, L_CORE_ERR_DEF_REPORT,
                          kod_uslugi, Serv[i]->name);
        }
    }
    budz_wczytaj_z_pliku();
    zadania_start(zadania_plik); /* po budzikach: te same budziki nie dubluja sie */
    mqtt_auto_start();
    term_clear(TERM_CLS_SCR);
    sek_akt = time(NULL);
    return liczba_opcji;
}

/* ==================================================================== */
int czas_zegarowy(int* godz, int* min, int* sek)
{
    time_t sek1970;
    struct tm* Time;
    sek1970 = time(NULL);
    Time = localtime(&sek1970);
    *godz = Time->tm_hour;
    *sek = Time->tm_sec;
    *min = Time->tm_min;
    return (Time->tm_hour * 60l) + (*min);
}

int data_systemowa(int* dzien, int* miesiac, int* rok)
{
    time_t sek1970;
    struct tm* Time;
    sek1970 = time(NULL);
    Time = localtime(&sek1970);
    *dzien = Time->tm_mday;
    *miesiac = Time->tm_mon + 1; /* tm_mon liczone od 0 */
    *rok = Time->tm_year + 1900;
    return 0;
}


/*-------------------------------------------------------------*/
static int ZapiszDoLog(char* sciezka, char* tryb)
{
    FILE* fp;
    fp = fopen(sciezka, "a");
    if (fp == NULL) { fprintf(stderr, L_CORE_ERR_LOG_OPEN, sciezka); return 0; }
    else
    {
        // zapis data i time otwarcia systemu
        int godz, min, sek, dzien, miesiac, rok;
        czas_zegarowy(&godz, &min, &sek);
        data_systemowa(&dzien, &miesiac, &rok);
        fprintf(fp, "\n#LOG:[%.2d.%.2d.%.2d](czas) [%.2d.%.2d.%.4d](data)#%s", godz, min, sek, dzien, miesiac, rok,
                tryb);
        fclose(fp);
    }
    return 0;
}

/*-------------------------------------------------------------*/
