#ifndef STUD_SYS_KONTA_H
#define STUD_SYS_KONTA_H
/* Konta operatorow i biezaca sesja (kto jest zalogowany, z jaka rola).
 * Ekran logowania (login.c) sprawdza dane przez konto_zaloguj(); pulpit
 * pokazuje operatora i od roli zalezy, ktore aplikacje widac.
 * Bez zaleznosci od terminala - testowane w tests/test_konta.c.
 *
 * Konta sa demonstracyjne (wpisane w kod, haslo jawne w dokumentacji):
 *   student / st     - zwykly operator
 *   admin   / admin  - administrator (moduly administracyjne) */

#define KONTO_LOGIN 16   /* maks. dlugosc nazwy operatora + 1 */
#define KONTO_HASLO 16

enum konto_rola { ROLA_BRAK = -1, ROLA_STUDENT = 0, ROLA_ADMIN = 1 };

/* Rola konta o tych danych albo ROLA_BRAK (bledny operator lub haslo). */
int konto_sprawdz(const char *login, const char *haslo);
/* Jak konto_sprawdz(), a przy sukcesie zaczyna sesje operatora. */
int konto_zaloguj(const char *login, const char *haslo);
void konto_wyloguj(void);
const char *konto_operator(void);   /* "" gdy nikt nie jest zalogowany */
int konto_rola(void);               /* ROLA_BRAK gdy nikt */
const char *konto_nazwa_roli(int rola);

#endif
