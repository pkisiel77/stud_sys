#ifndef STUD_SYS_DESKTOP_H
#define STUD_SYS_DESKTOP_H
/* Pulpit - domyslny ekran startowy systemu (zamiast samego okna menu).
 *
 * Styl Turbo Vision (tv.h): pasek menu z data i zegarem, kafelki stanu
 * (budziki, harmonogram RT, czujnik IoT, system) jako okna na pulpicie,
 * dialog aplikacji z przyciskami i status line z klawiszami. Ekran jest
 * odswiezany co sekunde; GET_char() wola check_services(), wiec scheduler
 * pracuje, gdy pulpit czeka na klawisz. */

struct desktop_app {
    const char *label;  /* krotki podpis na przycisku */
    const char *descr;  /* pelny opis w wierszu pod przyciskami */
};

/* != 0 gdy pulpit jest na ekranie: sprawdz() nie rysuje wtedy zegara
   w wierszu 0 (pulpit ma wlasny pasek z data i godzina). */
extern int desktop_active;

#define DESKTOP_LOGOUT (-2)

/* Pokazuje pulpit z n aplikacjami, kursor na sel. Zwraca indeks
   wybranej aplikacji (Enter albo klawisz 1..n), -1 (Esc - koniec pracy)
   albo DESKTOP_LOGOUT (W - wylogowanie operatora). */
int desktop_run(const struct desktop_app apps[], int n, int sel);

#endif
