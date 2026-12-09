/* scheduler.c - planista RT: agenda zlecen (SysA), kolejka wykonania (SysQ)
 * i semafory danych raportow.
 *
 * Co sekunde check_agenda() zmniejsza delay rekordow agendy; gotowe trafiaja
 * do kolejki przez insert_to_queue(), a check_queue() wybiera z niej rekord,
 * ktorego main_modul() uruchamia check_services().
 */
#include "blank/moje.h"
#include "konfig.h"
#include "loc.h"
#include "randf.h"
#include "scheduler.h"
#include "core.h"
#include "rtlog.h"
#include "powiadom.h"


#define L_REP_MAX 5

struct agenda* SysA[AG_SIZE];
struct agenda* SysQ[Q_SIZE];
int AgendaMax = -1, NoServisMax = -1;
char select_mode = MAX_PRIOR;
time_t sek_akt;
void (*scheduler_po_sekundzie)(void) = NULL;

static void** RepDataPtr[L_REP_MAX];
static int report_act[L_REP_MAX + 2];
static int ag_rep, q_rep;

static int w_planiscie = 0;           /* != 0: kod wolany przez planiste (nie czekamy na klawisz) */
static int kolejka_pelna_zgloszona = 0;

/* Wpis do dziennika RT (rtlog.h); zlecenie systemowe SysA[0] (sprawdz,
   co sekunde) pomijamy, zeby nie zaglusalo zlecen uzytkownika. */
static void rt_log(int rodzaj, const struct agenda* A)
{
    const char* nazwa;
    if (A == NULL || A == SysA[0]) return;
    nazwa = A->name != NULL ? A->name : (A->S != NULL ? A->S->name : NULL);
    rtlog_dodaj(rodzaj, nazwa, A->prior, sek_akt);
}

/* Rekord czeka w kolejce na wykonanie (wykonane wpisy maja state == 0
   i tylko czekaja na sprzatniecie). */
int agenda_oczekuje(const struct agenda* A)
{
    int i;
    if (A == NULL) return 0;
    for (i = 0; i < Q_SIZE; i++)
        if (SysQ[i] == A && A->state != 0) return 1;
    return 0;
}

int agenda_aktywne(const struct agenda* A)
{
    return A != NULL && (A->number_of_calls != 0 || agenda_oczekuje(A));
}

/* Usuwa wszystkie wpisy rekordu z kolejki. */
static void kolejka_usun(const struct agenda* A)
{
    int i;
    for (i = 0; i < Q_SIZE; i++)
        if (SysQ[i] == A) SysQ[i] = NULL;
    while (NoServisMax >= 0 && SysQ[NoServisMax] == NULL) NoServisMax--;
}

/* Komunikat z czekaniem na klawisz - tylko poza planista (w planiscie
   czekanie wolaloby GET_char() -> check_services() rekurencyjnie). */
static void komunikat_bledu(const char* komunikat, const char* nazwa)
{
    int x, y;
    if (w_planiscie) return;
    x = m_wherex();
    y = m_wherey();
    setcursor(nocursor);
    term_printf(MY_MAX, X_L0, ATTR_A, (char*)komunikat, nazwa);
    term_cur(y, x);
    setcursor(cursor);
    czekaj_na_klawisz();
}

/* Brak miejsca/pamieci na zlecenie: dziennik RT, powiadomienie, komunikat. */
static void blad_zlecenia(const struct agenda* A, const char* komunikat, const char* powiadomienie)
{
    const char* nazwa = A->name != NULL ? A->name : A->S->name;
    rt_log(RTLOG_PELNA, A);
    powiadom(POW_ALARM, powiadomienie, nazwa);
    komunikat_bledu(komunikat, nazwa);
}

/* Zeruje agende i kolejke oraz przydziela bufory danych raportow. */
void scheduler_init(void)
{
    int i, k;
    sek_akt = time(NULL);
    AgendaMax = -1;
    NoServisMax = -1;
    for (i = 1; i < AG_SIZE; i++)
    {
        SysA[i] = NULL;
    }
    for (i = 0; i < Q_SIZE; i++)
    {
        SysQ[i] = NULL;
    }
    ag_rep = L_REP_MAX;
    q_rep = ag_rep + 1;
    report_act[ag_rep] = 0;
    report_act[q_rep] = 0;
    for (i = 0; i < L_REP_MAX; i++)
    {
        report_act[i] = 0;
        RepDataPtr[i] = (void*)malloc(AG_SIZE * sizeof(void*));
        for (k = 0; k < AG_SIZE; k++)
        {
            RepDataPtr[i][k] = NULL;
        }
    }
}

void chk_time(void)
{
    time_t sek1970, dt;
    sek1970 = time(NULL);
    if (sek_akt != sek1970) /* Zmiana sekundy */
    {
        dt = sek1970 - sek_akt;
        sek_akt = sek1970;
        w_planiscie++;
        check_agenda(dt);
        if (scheduler_po_sekundzie != NULL) scheduler_po_sekundzie();
        w_planiscie--;
    }
}

/* Wolane z GET_char() (co ~50 ms): sprawdza agende po zmianie sekundy i
   wykonuje wszystkie gotowe zlecenia z kolejki, w kolejnosci wyboru
   check_queue(). Wybrane zlecenie ma state < 0, wiec nie wraca w tej samej
   petli; limit Q_SIZE - zabezpieczenie przed modulem, ktory sam
   dorzuca zlecenia do kolejki. */
void check_services(void)
{
    struct agenda* A;
    int n;
    chk_time(); /* tam sprawdza sie agende po kazdej sekundzie */
    for (n = 0; n < Q_SIZE && (A = check_queue()) != NULL; n++)
    {
        if (A->S->main_modul == NULL)
        {
            A->state = 0; /* nie ma czego wykonac: zdejmiemy z kolejki */
            continue;
        }
        w_planiscie++;
        A->S->main_modul(A);
        w_planiscie--;
    }
}

/* Zlecenie wykonane do konca (number_of_calls == 0) znika z agendy, gdy
   jego ostatnie wywolanie nie czeka juz w kolejce. Pozostale odliczaja
   delay; po uplywie trafiaja do kolejki. */
void check_agenda(time_t dt)
{
    int i;
    for (i = 0; i <= AgendaMax; i++)
    {
        struct agenda* A = SysA[i];
        if (A == NULL) continue;
        if (A->number_of_calls == 0)
        {
            if (!agenda_oczekuje(A)) free_service(A);
            continue;
        }
        A->delay -= dt;
        if (A->delay > 0) continue;
        A->delay += A->Interval;
        if (A->delay < 0) A->delay = A->Interval;
        /* wywolanie liczy sie tylko, gdy weszlo do kolejki (zadanie wciaz
           czekajace w kolejce laczy kolejne aktywacje) */
        if (insert_to_queue(A) >= 0 && A->number_of_calls > 0) A->number_of_calls--;
    }
}

/* Kopia nazwy zlecenia (NULL -> ""); zwalnia ja free_agenda_mem(). */
static char* kopia_nazwy(const char* nazwa)
{
    size_t n;
    char* k;
    if (nazwa == NULL) nazwa = "";
    n = strlen(nazwa) + 1;
    k = (char*)malloc(n);
    if (k != NULL) memcpy(k, nazwa, n);
    return k;
}

/* Pierwszy wolny indeks agendy (SysA[0] - zlecenie systemowe); -1 gdy
   pelna. Indeksy powyzej AgendaMax sa zawsze wolne. */
static int wolne_miejsce_agendy(void)
{
    int i;
    for (i = 1; i < AG_SIZE; i++)
        if (SysA[i] == NULL) return i;
    return -1;
}

/* Liczba wywolan wedlug trybu (p - stale, t - jedno, s - seria >= 1) i
   poprawne czasy; zmienia szablon wywolujacego. */
static void normalizuj_wzor(struct agenda* A)
{
    if (A->mode == 'p') A->number_of_calls = -1;
    else if (A->mode == 't') A->number_of_calls = 1;
    else if (A->number_of_calls <= 0) A->number_of_calls = 1;
    if (A->Interval < 1) A->Interval = 1;
    if (A->delay < 0) A->delay = 0;
}

/* Wpisuje do agendy kopie szablonu A (naglowek + dane uslugi, wlasna kopia
   nazwy). Zwraca indeks w SysA albo -1. */
int insert_to_agenda(struct agenda* A)
{
    struct agenda* An;
    int poz, size, ag_size = (int)sizeof(struct agenda);
    if (A == NULL || A->S == NULL) return -1;
    if (A->mode != 'p' && A->mode != 's' && A->mode != 't') return -1;
    poz = wolne_miejsce_agendy();
    if (poz < 0)
    {
        blad_zlecenia(A, L_CORE_ERR_AGENDA_FULL, L_POW_RT_AGENDA_FULL);
        return -1;
    }
    size = A->S->str_size; /* naglowek agendy + dane uslugi */
    An = (struct agenda*)Malloc(size);
    if (An == NULL)
    {
        blad_zlecenia(A, L_CORE_ERR_NO_MEM_ORDER, L_POW_RT_NO_MEM);
        return -1;
    }
    normalizuj_wzor(A);
    przepisz((char*)An, (char*)A, ag_size);
    An->data = NULL; /* nie wskaznik do danych szablonu */
    if (size > ag_size)
    {
        An->data = (An + 1);
        przepisz((char*)An->data, (char*)A->data, size - ag_size);
    }
    /* nazwa zadania: wlasna (np. z pliku zadan) albo nazwa uslugi */
    An->name = kopia_nazwy(A->name != NULL ? A->name : A->S->name);
    SysA[poz] = An;
    if (poz > AgendaMax) AgendaMax = poz;
    rt_log(RTLOG_DODANO, An);
    return poz;
}

/* Szablon zlecenia uslugi o podanej funkcji decyzji (wyzerowany, z
   domyslnymi czasami); NULL gdy brak uslugi RT lub pamieci. Wywolujacy
   uzupelnia pola, wpisuje insert_to_agenda() i zwalnia free_agenda_mem(). */
struct agenda* service_default(int (*decyzje)(int decyzja, int kod_decyzji, int nr_dec,
                                              int kod_uslugi, int np, int* nr_rekordu))
{
    struct Service* S = NULL;
    struct agenda* A;
    int nr;
    for (nr = 1; nr < L_SYS; nr++)
    {
        if (Serv[nr]->decyzje == decyzje)
        {
            S = Serv[nr];
            break;
        }
    }
    if (S == NULL || S->main_modul == NULL) return NULL;
    A = (struct agenda*)Malloc(S->str_size);
    if (A == NULL)
    {
        komunikat_bledu(L_CORE_ERR_NO_MEM_ORDER, S->name);
        return NULL;
    }
    memset(A, 0, S->str_size);
    A->S = S;
    if (S->str_size > (int)sizeof(struct agenda)) A->data = (A + 1);
    A->name = kopia_nazwy(S->name);
    A->mode = 'n';
    A->number_of_calls = 1;
    A->prior = 1;
    A->cur_prior = A->prior;
    A->Interval = 60;
    A->delay = 160;
    A->rt.alarm = RT_ALARM_OK;
    return A;
}

/* Postarzanie: priorytet rosnie o prior_plus za kazda sekunde czekania
   w kolejce (last_time - chwila wstawienia). */
static void mod_prior(struct agenda* Q)
{
    long czeka = (long)(sek_akt - Q->last_time);
    if (czeka < 0) czeka = 0;
    Q->cur_prior = Q->prior + (int)(Q->prior_plus * czeka);
}

void free_agenda_mem(struct agenda* A)
{
    if (A == NULL) return;
    if (A->name != NULL)
    {
        const char* service_name = (A->S != NULL) ? A->S->name : NULL;
        if (A->name != service_name) free(A->name);
    }
    Free(A);
}

/* i >= 0: zdejmuje wykonany wpis SysQ[i]. Gdy w kolejce czeka kolejna
   aktywacja tego zlecenia (status 1), rekord jest uzbrajany ponownie;
   inaczej zlecenie jednorazowe znika tez z agendy.
   i < 0: zwalnia szablon jednorazowego zlecenia A. */
void cancel_serv(struct agenda* A, int i)
{
    if (i >= 0)
    {
        int j;
        A = SysQ[i];
        SysQ[i] = NULL;
        for (j = 0; j <= NoServisMax; j++)
        {
            if (SysQ[j] == A)
            {
                A->state = 1;
                return;
            }
        }
        if (A->mode == 't') free_service(A);
        return;
    }
    if (A->mode == 't') free_agenda_mem(A);
}

/* RAND_PRIOR: losuje wpis z wagami cur_prior (prog[k] - suma wag do k). */
static int losuj_wpis(const int prog[], const int wpis[], int n, int suma)
{
    int k, r;
    if (suma <= 0) return wpis[0];
    r = (int)(suma * RND01());
    for (k = 0; k < n; k++)
        if (r < prog[k]) return wpis[k];
    return wpis[n - 1];
}

/* Wybiera z kolejki zlecenie do wykonania wedlug select_mode i oznacza je
   jako wykonywane (state < 0); po drodze sprzata wpisy wykonane. */
struct agenda* check_queue(void)
{
    int i, sel = -1, max_prior = 0, n = 0, suma = 0;
    int prog[Q_SIZE], wpis[Q_SIZE];
    for (i = 0; i <= NoServisMax; i++)
    {
        struct agenda* A = SysQ[i];
        if (A == NULL) continue;
        if (A->state == 0) /* wykonany: zdejmujemy z kolejki */
        {
            cancel_serv(A, i);
            if (NoServisMax == i) NoServisMax--;
            continue;
        }
        if (A->state < 0) continue; /* w trakcie wykonania */
        if (select_mode == NO_PRIOR)
        {
            sel = i;
            break;
        }
        if (A->prior_plus > 0) mod_prior(A);
        if (select_mode == MAX_PRIOR)
        {
            if (sel < 0 || A->cur_prior > max_prior)
            {
                sel = i;
                max_prior = A->cur_prior;
            }
        }
        else if (select_mode == RAND_PRIOR)
        {
            if (A->cur_prior > 0) suma += A->cur_prior;
            prog[n] = suma;
            wpis[n++] = i;
        }
    }
    if (select_mode == RAND_PRIOR && n > 0) sel = losuj_wpis(prog, wpis, n, suma);
    if (sel < 0) return NULL;
    SysQ[sel]->state = -SysQ[sel]->state;
    return SysQ[sel];
}

/* Wolne miejsce w kolejce: pusty slot albo wpis wykonany (zdejmujemy go);
   -1 gdy kolejka pelna. */
static int wolne_miejsce_kolejki(void)
{
    int i;
    for (i = 0; i <= NoServisMax; i++)
    {
        if (SysQ[i] == NULL) return i;
        if (SysQ[i]->state == 0)
        {
            cancel_serv(SysQ[i], i);
            return i;
        }
    }
    return i < Q_SIZE ? i : -1;
}

/* Wstawia gotowe zlecenie do kolejki. Gdy poprzednia aktywacja jeszcze
   czeka albo sie wykonuje, decyduje status (formularz zlecenia):
   0 - nowa nie wchodzi; 1 - wchodzi i wykona sie po poprzedniej (drugi
   wpis; rekord uzbraja cancel_serv() po wykonaniu); 2 - zastepuje
   poprzednia: jeden wpis, czas oczekiwania od nowej aktywacji.
   Zwraca indeks w SysQ albo -1. */
int insert_to_queue(struct agenda* A)
{
    int i, poz = -1, kolejna = 0;
    for (i = 0; i <= NoServisMax; i++)
    {
        if (SysQ[i] != A) continue;
        if (A->state == 0) /* wykonany wpis czeka na sprzatniecie: zajmujemy go */
        {
            poz = i;
            break;
        }
        if (A->status != 1)
        {
            if (A->status > 1) A->last_time = sek_akt;
            return -1;
        }
        kolejna = 1;
    }
    if (poz < 0) poz = wolne_miejsce_kolejki();
    if (poz < 0)
    {
        /* wola planista (check_agenda): bez czekania na klawisz;
           powiadomienie tylko przy pierwszym odrzuceniu */
        rt_log(RTLOG_PELNA, A);
        if (!kolejka_pelna_zgloszona)
            powiadom(POW_ALARM, L_POW_RT_QUEUE_FULL, A->name != NULL ? A->name : A->S->name);
        kolejka_pelna_zgloszona = 1;
        return -1;
    }
    if (poz > NoServisMax) NoServisMax = poz;
    kolejka_pelna_zgloszona = 0;
    SysQ[poz] = A;
    if (!kolejna) /* kolejna aktywacja nie rusza stanu czekajacej/wykonywanej */
    {
        A->state = 1;
        A->last_time = sek_akt;
        A->cur_prior = A->prior;
    }
    rt_log(RTLOG_KOLEJKA, A);
    return poz;
}

/* ==================================================================== */
struct agenda** getAgendaPtr(int* ag_size)
{
    *ag_size = AG_SIZE;
    report_act[ag_rep] = 1;
    return SysA;
}

struct agenda** getQueuePtr(int* q_size)
{
    *q_size = Q_SIZE;
    report_act[q_rep] = 1;
    return SysQ;
}

void** getRepDataPtr(int* d_size)
{
    int i;
    for (i = 0; i < L_REP_MAX; i++) { if (report_act[i] == 0) break; }
    if (i == L_REP_MAX)
    {
        *d_size = 0;
        return NULL;
    }
    *d_size = AG_SIZE;
    report_act[i] = 1;
    return RepDataPtr[i];
}

void freeAgendaPtr(void)
{
    report_act[ag_rep] = 0;
    return;
}

void freeQueuePtr(void)
{
    report_act[q_rep] = 0;
    return;
}

void freeRepDataPtr(void** DataPtr)
{
    int i, k;
    for (i = 0; i < L_REP_MAX; i++)
    {
        if (report_act[i] == 1)
        {
            if (DataPtr != NULL && DataPtr != RepDataPtr[i]) continue;
            report_act[i] = 0;
            for (k = 0; k < AG_SIZE; k++) RepDataPtr[i][k] = NULL;
            break;
        }
    }
    return;
}

void free_service(struct agenda* A)
{
    int i, k, nr_ag;
    for (nr_ag = 1; nr_ag < AG_SIZE; nr_ag++) { if (SysA[nr_ag] == A) break; }
    if (nr_ag == AG_SIZE) return;
    if (report_act[ag_rep] == 1) return;
    for (i = 0; i < L_REP_MAX; i++)
    {
        if (report_act[i] == 1)
        {
            for (k = 0; k < AG_SIZE; k++)
            {
                if (RepDataPtr[i][k] == A) return;
                if (A->data != NULL && RepDataPtr[i][k] == A->data) return;
            }
        }
    }
    /*	if(A->data!=NULL) Farfree(A->data);  */
    rt_log(RTLOG_USUNIETO, A);
    kolejka_usun(A);
    free_agenda_mem(A);
    SysA[nr_ag] = NULL;
    if (AgendaMax == nr_ag) AgendaMax--;
    return;
}

struct agenda* rekord_zlecenia_agendy(int* nr_rekordu, int nr_w_agendzie, int kod_uslugi)
{
    struct agenda *A = NULL, *last = NULL, **SA;
    int na, lzl, rap_no;
    SA = getAgendaPtr(&lzl);
    freeAgendaPtr();
    for (na = 1, rap_no = -1; na < lzl; na++)
    {
        if (SA[na] == NULL) continue;
        if ((SA[na]->S)->kod_uslugi == kod_uslugi)
        {
            rap_no++;
            last = SA[na];
            if (nr_w_agendzie < 0)
            {
                if (rap_no == (*nr_rekordu))
                {
                    A = SA[na];
                    break;
                }
            }
            else
            {
                if (na == nr_w_agendzie)
                {
                    A = SA[na];
                    *nr_rekordu = rap_no;
                    break;
                }
            }
        }
    }
    if (rap_no < 0)
    {
        (*nr_rekordu) = 0;
        return NULL;
    }
    if (rap_no < (*nr_rekordu)) (*nr_rekordu) = rap_no;
    /* brak dokladnego dopasowania: ostatni rekord uslugi (zgodnie z
       przycieciem *nr_rekordu powyzej) */
    if (A == NULL) A = last;
    return A;
}
