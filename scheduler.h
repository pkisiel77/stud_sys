#ifndef _SCHEDULER_H_
#define _SCHEDULER_H_
/* Planista RT (scheduler.c). Funkcje dla modulow uslug (insert_to_agenda,
   service_default, getAgendaPtr, ...) sa zadeklarowane w blank/sys_dekl.h;
   tutaj jest stan planisty i jego petla. */
#include <time.h>
#include "blank/sys_dekl.h"

extern struct agenda* SysA[AG_SIZE]; /* agenda zlecen; SysA[0] - zlecenie systemowe */
extern struct agenda* SysQ[Q_SIZE];  /* kolejka zlecen gotowych do wykonania */
extern int AgendaMax;                /* najwyzszy zajety indeks SysA */
extern int NoServisMax;              /* najwyzszy zajety indeks SysQ */
extern char select_mode;             /* NO_PRIOR / MAX_PRIOR / RAND_PRIOR */
extern time_t sek_akt;               /* czas ostatniego tykniecia planisty */

void scheduler_init(void);
void chk_time(void);
/* Wolane po kazdej sekundzie planisty, po sprawdzeniu agendy (np. ocena
   regul, reguly.h); NULL - nic. */
extern void (*scheduler_po_sekundzie)(void);
void check_services(void);
void check_agenda(time_t dt);
struct agenda* check_queue(void);
/* 1 - rekord czeka w kolejce na wykonanie (dashboard, pulpit). */
int agenda_oczekuje(const struct agenda* A);
/* 1 - zlecenie aktywne dla licznikow i wizualizacji: ma jeszcze wywolania
   albo jego ostatnie wywolanie czeka w kolejce. Logika modulow (czy
   zlecenie nie zostalo odwolane) sprawdza samo number_of_calls != 0. */
int agenda_aktywne(const struct agenda* A);
#endif
