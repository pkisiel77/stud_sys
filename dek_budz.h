
int budz_main(void *A);
int budz_blankiet(int nr_rekordu, int ob_pocz,
                    int ob_konc, int x_lewy_gorny,
                    int y_lewy_gorny, int anim_pid,
                    char *D);
char *dane_budz(int ob_pocz, int ob_konc, int *rozmiar_ob);
void wpis_budz(int ob_pocz, int ob_konc,
               char *D, int rozmiar_ob, char zapis[], char *Kod_op);
int dec_budz(int decyzja, int kod_decyzji, int nr_dec,
                      int kod_raportu, int np, int *nr_rekordu);
struct budzik
 {char nazwa[78];
  int godz;
  int min;
  int poprz_godz_budz;
  int poprz_min_budz;
  char mod_time;
  int sek;
  int co_ile;
  int wyprzedz;
 };

void ustaw_czas_budzika(struct agenda *A, struct budzik *B);
/* Zapis budzikow z agendy do pliku zadan sesji (zadania_plik_sesji()):
   zadania typu "budzik" w pliku sa zastepowane biezacymi. */
void budz_zapisz_do_pliku(void);
/* Jednorazowa migracja starego pliku ~/.stud_sys_budz.dat do pliku zadan
   json: budziki, ktorych tam nie ma, sa dopisywane, a stary plik dostaje
   nazwe .stud_sys_budz.dat.migrated. Zwraca liczbe dopisanych budzikow,
   0 - brak starego pliku, -1 - blad (stary plik zostaje). */
int budz_migruj_dat(const char *json);
/* Formularz nowego budzika otwarty spoza aplikacji (np. z pulpitu); tlo()
   rysuje ekran pod formularzem (bez term_flush). 1 - zapisano, 0 - anulowano. */
int budz_nowy_na_tle(void (*tlo)(void));