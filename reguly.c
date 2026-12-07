/* reguly.c - reguly na wartosciach zadan (opis: reguly.h) */
#include "blank/moje.h"
#include "scheduler.h"
#include "loc.h"
#include "powiadom.h"
#include "reguly.h"

static struct regula reg[REG_MAX];
static int n_reg;

int reguly_warunek(char op, float v, float prog)
{
    switch (op) {
    case '>': return v > prog;
    case 'g': return v >= prog;
    case '<': return v < prog;
    case 'l': return v <= prog;
    default:  return 0;
    }
}

const char *reguly_op_tekst(char op)
{
    switch (op) {
    case '>': return ">";
    case 'g': return ">=";
    case '<': return "<";
    case 'l': return "<=";
    default:  return "?";
    }
}

static struct agenda *zadanie(const char *nazwa)
{
    int i;
    for (i = 1; i <= AgendaMax && i < AG_SIZE; i++) {
        struct agenda *A = SysA[i];
        if (A != NULL && A->number_of_calls != 0 && A->name != NULL &&
            strcmp(A->name, nazwa) == 0) return A;
    }
    return NULL;
}

int reguly_zadanie_istnieje(const char *nazwa)
{
    return zadanie(nazwa) != NULL;
}

int reguly_dodaj(const struct regula *r)
{
    int i;
    for (i = 0; i < n_reg; i++)
        if (strcmp(reg[i].nazwa, r->nazwa) == 0) return 0;
    if (n_reg >= REG_MAX) return -1;
    reg[n_reg] = *r;
    reg[n_reg].spelniona = 0;
    n_reg++;
    scheduler_po_sekundzie = reguly_ocen;
    return 1;
}

void reguly_ocen(void)
{
    int i;
    for (i = 0; i < n_reg; i++) {
        struct regula *r = &reg[i];
        struct agenda *A = zadanie(r->zadanie);
        int teraz;
        if (A == NULL || A->rt.elapsed <= 0.0f) {   /* brak zadania albo pomiaru */
            r->spelniona = 0;
            continue;
        }
        teraz = reguly_warunek(r->op, A->rt.value, r->prog);
        if (teraz && !r->spelniona) {
            if (r->akcja == REG_ZATRZYMAJ) {
                A->number_of_calls = 0;             /* planista usunie zadanie */
                powiadom(POW_ALARM, L_POW_REG_STOP, r->nazwa, r->zadanie,
                         (double)A->rt.value, reguly_op_tekst(r->op), (double)r->prog);
            } else {
                powiadom(POW_ALARM, L_POW_REG_ON, r->nazwa, r->zadanie,
                         (double)A->rt.value, reguly_op_tekst(r->op), (double)r->prog);
            }
        } else if (!teraz && r->spelniona && r->akcja == REG_POWIADOM) {
            powiadom(POW_INFO, L_POW_REG_OFF, r->nazwa, r->zadanie, (double)A->rt.value);
        }
        r->spelniona = teraz;
    }
}

int reguly_liczba(void)
{
    return n_reg;
}

const struct regula *reguly_nr(int i)
{
    return i >= 0 && i < n_reg ? &reg[i] : NULL;
}

void reguly_wyczysc(void)
{
    n_reg = 0;
    scheduler_po_sekundzie = NULL;
}
