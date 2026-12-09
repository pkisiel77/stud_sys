#include "blank/moje.h"
#include "sensor_sim.h"
#include "sys_rep.h"
#include "scheduler.h"
#include "zlecenia.h"

#include "test_util.h"

static void reset_scheduler(void)
{
    memset(SysA, 0, sizeof(struct agenda *) * AG_SIZE);
    memset(SysQ, 0, sizeof(struct agenda *) * Q_SIZE);
    AgendaMax = -1;
    NoServisMax = -1;
}

static struct agenda ready_task(int priority)
{
    struct agenda task;
    memset(&task, 0, sizeof(task));
    task.mode = 'p';
    task.state = 1;
    task.prior = priority;
    task.cur_prior = priority;
    task.number_of_calls = -1;
    return task;
}

static void test_max_priority_scans_whole_queue(void)
{
    struct agenda low = ready_task(10);
    struct agenda high = ready_task(200);

    reset_scheduler();
    SysQ[0] = &low;
    SysQ[2] = &high;
    NoServisMax = 2;
    select_mode = MAX_PRIOR;

    CHECK(check_queue() == &high);
    CHECK(high.state == -1);
    CHECK(low.state == 1);
}

static void test_no_priority_marks_selected_task_running(void)
{
    struct agenda first = ready_task(1);
    struct agenda second = ready_task(100);

    reset_scheduler();
    SysQ[1] = &first;
    SysQ[2] = &second;
    NoServisMax = 2;
    select_mode = NO_PRIOR;

    CHECK(check_queue() == &first);
    CHECK(first.state == -1);
    CHECK(second.state == 1);
}

static void test_random_mode_uses_real_queue_index(void)
{
    struct agenda only = ready_task(10);

    reset_scheduler();
    SysQ[7] = &only;
    NoServisMax = 7;
    select_mode = RAND_PRIOR;

    CHECK(check_queue() == &only);
    CHECK(only.state == -1);
}

static void test_random_mode_accepts_zero_weight(void)
{
    struct agenda only = ready_task(0);

    reset_scheduler();
    SysQ[7] = &only;
    NoServisMax = 7;
    select_mode = RAND_PRIOR;

    CHECK(check_queue() == &only);
    CHECK(only.state == -1);
}

static void test_completed_entry_is_removed_before_selection(void)
{
    struct agenda completed = ready_task(100);
    struct agenda ready = ready_task(10);

    reset_scheduler();
    completed.state = 0;
    SysQ[0] = &completed;
    SysQ[1] = &ready;
    NoServisMax = 1;
    select_mode = MAX_PRIOR;

    CHECK(check_queue() == &ready);
    CHECK(SysQ[0] == NULL);
}

static void test_agenda_releases_ready_task_to_queue(void)
{
    struct agenda task = ready_task(30);

    reset_scheduler();
    task.mode = 's';
    task.delay = 0.0f;
    task.Interval = 5;
    task.number_of_calls = 2;
    task.state = 0;
    SysA[0] = &task;
    AgendaMax = 0;

    check_agenda(1);

    CHECK(task.number_of_calls == 1);
    CHECK(task.delay == 4.0f);
    CHECK(task.state == 1);
    CHECK(SysQ[0] == &task);
}

static void test_status_snapshot_explains_scheduler_state(void)
{
    struct Service service;
    struct agenda waiting = ready_task(20);
    struct agenda queued = ready_task(30);
    struct agenda disabled = ready_task(40);
    struct sys_status_row rows[AG_SIZE];
    struct sys_status_summary summary;
    int count;

    memset(&service, 0, sizeof(service));
    service.name = "sensor";
    waiting.S = &service;
    waiting.name = "temperature";
    waiting.delay = 5.0f;
    waiting.Interval = 10;
    waiting.rt.value = 21.5f;
    queued.S = &service;
    queued.name = NULL;
    queued.rt.alarm = RT_ALARM_RANGE;
    disabled.S = &service;
    disabled.number_of_calls = 0;

    reset_scheduler();
    SysA[0] = &waiting;
    SysA[3] = &queued;
    SysA[4] = &disabled;
    SysQ[2] = &queued;

    count = sys_status_snapshot(rows, AG_SIZE, &summary);

    CHECK(count == 3);
    CHECK(summary.active == 2);
    CHECK(summary.queued == 1);
    CHECK(summary.alarms == 1);
    CHECK(rows[0].agenda_index == 0);
    CHECK(strcmp(rows[0].name, "temperature") == 0);
    CHECK(rows[0].state == SYS_STATUS_WAITING);
    CHECK(rows[1].agenda_index == 3);
    CHECK(strcmp(rows[1].name, "sensor") == 0);
    CHECK(rows[1].state == SYS_STATUS_READY);
    CHECK(rows[2].state == SYS_STATUS_DISABLED);
    CHECK(sys_status_snapshot(rows, 1, NULL) == 3);
}

static void test_sensor_sample_finishes_queue_execution(void)
{
    struct agenda task = ready_task(100);
    struct sensor_sim sensor;

    memset(&sensor, 0, sizeof(sensor));
    sensor.waveform = 's';
    sensor.amplitude = 10.0f;
    sensor.frequency = 0.1f;
    sensor.offset = 20.0f;
    sensor.thr_min = 12.0f;
    sensor.thr_max = 28.0f;
    task.data = &sensor;
    task.rt.elapsed = 0.0f;

    CHECK(sensor_sim_main(&task) == 0);
    CHECK(task.state == 0);
    CHECK(task.rt.value == 20.0f);
    CHECK(task.rt.elapsed == 1.0f);
    CHECK(task.rt.alarm == RT_ALARM_OK);
}

static void test_system_date_uses_calendar_month(void)
{
    int dzien = 0, miesiac = 0, rok = 0;
    time_t now = time(NULL);
    struct tm expected = *localtime(&now);

    data_systemowa(&dzien, &miesiac, &rok);

    CHECK(miesiac >= 1 && miesiac <= 12);
    CHECK(miesiac == expected.tm_mon + 1);
    CHECK(dzien == expected.tm_mday);
    CHECK(rok == expected.tm_year + 1900);
}

static void test_save_without_new_record_does_not_exit_report(void)
{
    struct agenda existing;
    struct agenda *Aserv = &existing;
    struct agenda *Anew = NULL;
    int nr_rekordu = 3;

    memset(&existing, 0, sizeof(existing));
    existing.number_of_calls = 5;

    CHECK(decyzje_run('w', &Aserv, &Anew, &nr_rekordu, 1, "test") == 0);
    CHECK(Aserv == &existing);
    CHECK(existing.number_of_calls == 5);
    CHECK(nr_rekordu == 3);
}

static void test_record_lookup_past_last_returns_last_record(void)
{
    struct Service service;
    struct agenda first = ready_task(1);
    struct agenda second = ready_task(1);
    int nr_rekordu = 5;

    memset(&service, 0, sizeof(service));
    service.kod_uslugi = 7;
    first.S = &service;
    second.S = &service;

    reset_scheduler();
    SysA[1] = &first;
    SysA[3] = &second;

    /* nr_w_agendzie < 0: szukanie po numerze rekordu, ktory nie istnieje */
    CHECK(rekord_zlecenia_agendy(&nr_rekordu, -1, 7) == &second);
    CHECK(nr_rekordu == 1);

    nr_rekordu = 0;
    CHECK(rekord_zlecenia_agendy(&nr_rekordu, -1, 7) == &first);
    CHECK(nr_rekordu == 0);

    nr_rekordu = 0;
    CHECK(rekord_zlecenia_agendy(&nr_rekordu, -1, 8) == NULL);

    reset_scheduler();
}

/* ---- cykl zycia zadania: agenda <-> kolejka (#147) ---- */
static int wywolania;
static int licz_main(void *DA)
{
    struct agenda *A = (struct agenda *)DA;
    wywolania++;
    A->state = 0;
    return 0;
}

static struct Service usluga_testowa = {
    .name = "test", .l_rek_max = 1, .kod_uslugi = 990,
    .str_size = (int)sizeof(struct agenda), .main_modul = licz_main,
};

static int dodaj_zadanie(char mode, int wywolan)
{
    struct agenda wzor;
    memset(&wzor, 0, sizeof(wzor));
    wzor.S = &usluga_testowa;
    wzor.mode = mode;
    wzor.Interval = 1;
    wzor.delay = 0.0f;
    wzor.prior = 10;
    wzor.number_of_calls = wywolan;
    return insert_to_agenda(&wzor);
}

static int w_kolejce(const struct agenda *A)
{
    int i;
    for (i = 0; i < Q_SIZE; i++)
        if (SysQ[i] == A) return 1;
    return 0;
}

/* Jednorazowe zadanie w kolejce nie moze zniknac z agendy, zanim sie
   wykona (licznik spada do 0 juz przy wstawieniu do kolejki). */
static void test_oneshot_waits_in_queue_until_executed(void)
{
    struct agenda *A;
    int poz;

    reset_scheduler();
    wywolania = 0;
    poz = dodaj_zadanie('t', 1);
    CHECK(poz > 0);
    A = SysA[poz];
    check_agenda(1);
    CHECK(w_kolejce(A));
    check_agenda(1);           /* sekunda minela, kolejka jeszcze nie obsluzona */
    CHECK(SysA[poz] == A);
    CHECK(check_queue() == A);
    A->S->main_modul(A);
    CHECK(wywolania == 1);
    check_agenda(1);           /* wykonane: teraz usuwamy */
    CHECK(SysA[poz] == NULL);
    CHECK(!w_kolejce(A));
    CHECK(check_queue() == NULL);
}

/* Usuniecie zadania z agendy usuwa je tez z kolejki. */
static void test_free_service_clears_queue(void)
{
    struct agenda *A;
    int poz;

    reset_scheduler();
    poz = dodaj_zadanie('p', -1);
    A = SysA[poz];
    check_agenda(1);
    CHECK(w_kolejce(A));
    A->state = 0;              /* wykonane, czeka na sprzatniecie */
    free_service(A);
    CHECK(SysA[poz] == NULL);
    CHECK(!w_kolejce(A));
}

/* Seria wykonuje wszystkie wywolania, takze gdy kolejka jest obslugiwana
   rzadziej niz co sekunde (aktywacja zadania czekajacego w kolejce nie
   zjada wywolania), potem zadanie znika. */
static void test_series_runs_all_calls(void)
{
    int poz, s;

    reset_scheduler();
    wywolania = 0;
    poz = dodaj_zadanie('s', 3);
    for (s = 0; s < 5; s++) {
        struct agenda *A;
        check_agenda(1);
        check_agenda(1);       /* kolejka obslugiwana co 2 s */
        A = check_queue();
        if (A != NULL) A->S->main_modul(A);
    }
    CHECK(wywolania == 3);
    CHECK(SysA[poz] == NULL);
}

/* Pelna kolejka nie zatrzymuje planisty (bez czekania na klawisz). */
static void test_full_queue_does_not_block(void)
{
    static struct agenda zajete[Q_SIZE];
    struct agenda nowe = ready_task(1);
    int i;

    reset_scheduler();
    for (i = 0; i < Q_SIZE; i++) {
        zajete[i] = ready_task(1);
        SysQ[i] = &zajete[i];
    }
    NoServisMax = Q_SIZE - 1;
    nowe.S = &usluga_testowa;
    nowe.state = 0;
    CHECK(insert_to_queue(&nowe) == -1);
    CHECK(!w_kolejce(&nowe));
}

/* prior_plus podnosi priorytet zadania czekajacego w kolejce. */
static void test_priority_grows_while_waiting(void)
{
    struct agenda czeka = ready_task(10);
    struct agenda nowe = ready_task(25);

    reset_scheduler();
    czeka.prior_plus = 5;
    czeka.last_time = sek_akt - 4;     /* czeka 4 s: 10 + 4*5 = 30 */
    nowe.last_time = sek_akt;
    SysQ[0] = &nowe;
    SysQ[1] = &czeka;
    NoServisMax = 1;
    select_mode = MAX_PRIOR;

    CHECK(check_queue() == &czeka);
    CHECK(czeka.cur_prior == 30);
}

/* Dashboard: wykonany wpis w kolejce nie jest "gotowy", a zadanie
   czekajace w kolejce na ostatnie wywolanie nie jest "wylaczone". */
static void test_status_snapshot_follows_queue_state(void)
{
    struct agenda wykonane = ready_task(20);
    struct agenda ostatnie = ready_task(30);
    struct sys_status_row rows[AG_SIZE];
    struct sys_status_summary summary;

    reset_scheduler();
    wykonane.S = &usluga_testowa;
    wykonane.state = 0;
    ostatnie.S = &usluga_testowa;
    ostatnie.mode = 't';
    ostatnie.number_of_calls = 0;
    SysA[1] = &wykonane;
    SysA[2] = &ostatnie;
    SysQ[0] = &wykonane;
    SysQ[1] = &ostatnie;
    NoServisMax = 1;

    CHECK(sys_status_snapshot(rows, AG_SIZE, &summary) == 2);
    CHECK(rows[0].state == SYS_STATUS_WAITING);
    CHECK(rows[1].state == SYS_STATUS_READY);
    CHECK(summary.queued == 1);
    CHECK(summary.active == 2);
}

/* Aktywne dla licznikow: z wywolaniami albo z ostatnim w kolejce. */
static void test_active_counts_pending_last_call(void)
{
    struct agenda stale = ready_task(1);
    struct agenda ostatnie = ready_task(1);
    struct agenda odwolane = ready_task(1);

    reset_scheduler();
    ostatnie.number_of_calls = 0;
    odwolane.number_of_calls = 0;
    odwolane.state = 0;
    SysQ[0] = &ostatnie;
    NoServisMax = 0;
    CHECK(agenda_aktywne(&stale));
    CHECK(agenda_aktywne(&ostatnie));
    CHECK(!agenda_aktywne(&odwolane));
    CHECK(!agenda_aktywne(NULL));
}

/* Wszystkie bufory danych raportow zajete: pobierz_rekord_uslugi() nie
   moze uzyc NULL z getRepDataPtr(). */
static void test_record_fetch_without_free_report_buffer(void)
{
    void **zajete[8];
    struct agenda *As = NULL, *Anew = NULL, **SA = NULL;
    int n = 0, rozmiar, nr = 0;

    scheduler_init();          /* przydziela bufory danych raportow */
    reset_scheduler();
    while (n < 8 && (zajete[n] = getRepDataPtr(&rozmiar)) != NULL) n++;
    CHECK(n < 8);
    CHECK(pobierz_rekord_uslugi(&nr, 990, 3, &As, &Anew, &SA, NULL, "test") == 0);
    CHECK(nr == -1);
    CHECK(As == NULL);
    while (n > 0) freeRepDataPtr(zajete[--n]);
    CHECK(getRepDataPtr(&rozmiar) != NULL);
    freeRepDataPtr(NULL);
}

/* Jedno wywolanie check_services() wykonuje wszystkie gotowe zlecenia
   (wczesniej jedno na wywolanie GET_char, ~20/s - kolejka sie zatykala). */
static void test_services_run_all_ready_tasks(void)
{
    int i, n = 40;

    reset_scheduler();
    wywolania = 0;
    for (i = 0; i < n; i++) CHECK(dodaj_zadanie('p', -1) > 0);
    check_agenda(1);
    check_services();
    CHECK(wywolania == n);
    for (i = 0; i < Q_SIZE; i++)
        CHECK(SysQ[i] == NULL || SysQ[i]->state == 0);
    for (i = 1; i <= n; i++) free_service(SysA[i]);
}

/* Usluga bez main_modul nie zostaje w kolejce na zawsze jako wykonywana. */
static void test_service_without_main_leaves_queue(void)
{
    static struct Service bez_main = {
        .name = "bez", .l_rek_max = 1, .kod_uslugi = 991,
        .str_size = (int)sizeof(struct agenda),
    };
    struct agenda task = ready_task(5);

    reset_scheduler();
    task.S = &bez_main;
    SysQ[0] = &task;
    NoServisMax = 0;
    check_services();
    CHECK(task.state == 0);
    CHECK(check_queue() == NULL);
    CHECK(SysQ[0] == NULL);
}

/* status 1 ("wchodzi zawsze"): aktywacja zlecenia czekajacego w kolejce
   wykonuje sie takze - stara i nowa. */
static void test_status_always_runs_both_activations(void)
{
    struct agenda *A;
    int poz, i;

    reset_scheduler();
    wywolania = 0;
    poz = dodaj_zadanie('p', -1);
    A = SysA[poz];
    A->status = 1;
    check_agenda(1);
    check_agenda(1);           /* druga aktywacja, pierwsza jeszcze czeka */
    check_services();
    CHECK(wywolania == 2);
    CHECK(check_queue() == NULL);
    for (i = 0; i < Q_SIZE; i++) CHECK(SysQ[i] == NULL);
    free_service(A);
}

/* status 1: nowa aktywacja w trakcie wykonania (np. dialog budzika woła
   GET_char) nie uzbraja rekordu ponownie - bez rekurencji tego samego
   zlecenia; wykona sie po zakonczeniu. */
static void test_status_always_does_not_rearm_running_task(void)
{
    struct agenda task = ready_task(5);

    reset_scheduler();
    task.S = &usluga_testowa;
    task.status = 1;
    task.state = -1;           /* wykonywane */
    SysQ[0] = &task;
    NoServisMax = 0;
    CHECK(insert_to_queue(&task) == 1);
    CHECK(task.state == -1);
    CHECK(check_queue() == NULL);
    task.state = 0;            /* koniec wykonania */
    CHECK(check_queue() == &task);
}

/* status 2 ("usuwa poprzednio wstawione"): jeden wpis, czas oczekiwania
   liczony od nowej aktywacji. */
static void test_status_replace_keeps_one_entry(void)
{
    struct agenda task = ready_task(5);
    int i, n = 0;

    reset_scheduler();
    task.S = &usluga_testowa;
    task.status = 2;
    task.last_time = sek_akt - 10;
    SysQ[0] = &task;
    NoServisMax = 0;
    CHECK(insert_to_queue(&task) == -1);
    CHECK(task.last_time == sek_akt);
    for (i = 0; i < Q_SIZE; i++) n += SysQ[i] == &task;
    CHECK(n == 1);
}

int main(void)
{
    test_max_priority_scans_whole_queue();
    test_no_priority_marks_selected_task_running();
    test_random_mode_uses_real_queue_index();
    test_random_mode_accepts_zero_weight();
    test_completed_entry_is_removed_before_selection();
    test_agenda_releases_ready_task_to_queue();
    test_status_snapshot_explains_scheduler_state();
    test_sensor_sample_finishes_queue_execution();
    test_system_date_uses_calendar_month();
    test_save_without_new_record_does_not_exit_report();
    test_record_lookup_past_last_returns_last_record();
    test_oneshot_waits_in_queue_until_executed();
    test_free_service_clears_queue();
    test_series_runs_all_calls();
    test_full_queue_does_not_block();
    test_priority_grows_while_waiting();
    test_status_snapshot_follows_queue_state();
    test_active_counts_pending_last_call();
    test_record_fetch_without_free_report_buffer();
    test_services_run_all_ready_tasks();
    test_status_always_runs_both_activations();
    test_status_always_does_not_rearm_running_task();
    test_status_replace_keeps_one_entry();
    test_service_without_main_leaves_queue();

    return test_wynik("scheduler");
}
