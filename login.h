#ifndef STUD_SYS_LOGIN_H
#define STUD_SYS_LOGIN_H
/* Ekran logowania przed pulpitem: operator + haslo (konta w konta.c).
 * Po LOGIN_PROBY nieudanych probach albo Esc konczy prace systemu.
 * Scheduler pracuje w tle (GET_char() wola check_services()). */

#define LOGIN_PROBY 3

/* != 0 gdy ekran logowania jest na ekranie: sprawdz() nie rysuje wtedy
   zegara w wierszu 0 (ekran ma wlasny pasek z data i godzina). */
extern int login_active;

/* Pokazuje ekran logowania. Zwraca role zalogowanego operatora
   (enum konto_rola) albo ROLA_BRAK (Esc lub za duzo nieudanych prob). */
int login_run(void);

#endif
