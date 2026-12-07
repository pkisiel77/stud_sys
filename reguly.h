#ifndef STUD_SYS_REGULY_H
#define STUD_SYS_REGULY_H
/* reguly.c - proste reguly na wartosciach zadan (typ "regula" w pliku
 * zadan, zadania.h): warunek na wartosci zadania (A->rt.value, np.
 * "Temp hala" > 28) i akcja - powiadomienie albo zatrzymanie zadania.
 *
 * Reguly sprawdza planista co sekunde (scheduler_po_sekundzie). Akcja
 * jest wykonywana przy przejsciu warunku z falszu na prawde (nie co
 * sekunde); powiadom zglasza tez powrot do normy. Zadanie bez zadnego
 * pomiaru (rt.elapsed == 0) nie jest oceniane. */

#define REG_MAX 32

enum reg_akcja { REG_POWIADOM = 'p', REG_ZATRZYMAJ = 'z' };

struct regula {
    char nazwa[24];
    char zadanie[24];   /* nazwa zadania w agendzie (A->name) */
    char op;            /* '>' '<' 'g' (>=) 'l' (<=) */
    char akcja;         /* enum reg_akcja */
    float prog;
    int spelniona;      /* stan z ostatniej oceny */
};

/* Dodaje regule i wlacza ocene w planiscie. Regula o tej samej nazwie
   juz jest - 0 (pominieta); pelna tablica - -1; dodana - 1. */
int reguly_dodaj(const struct regula *r);

/* Ocena wszystkich regul (wolana co sekunde przez planiste). */
void reguly_ocen(void);

/* Czy warunek jest spelniony dla wartosci v (bez stanu). */
int reguly_warunek(char op, float v, float prog);

/* Operator do wyswietlenia: ">", ">=", "<", "<=". */
const char *reguly_op_tekst(char op);

int reguly_liczba(void);
const struct regula *reguly_nr(int i);
/* Czy w agendzie jest zadanie o tej nazwie. */
int reguly_zadanie_istnieje(const char *nazwa);
void reguly_wyczysc(void);

#endif
