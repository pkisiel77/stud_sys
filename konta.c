/* konta.c - konta operatorow i biezaca sesja (opis: konta.h) */
#include "konta.h"
#include "loc.h"
#include <stdio.h>
#include <string.h>

struct konto {
    const char *login;
    const char *haslo;
    int rola;
};

static const struct konto konta[] = {
    {"student", "st", ROLA_STUDENT},
    {"admin", "admin", ROLA_ADMIN},
};

#define L_KONT ((int)(sizeof(konta) / sizeof(konta[0])))

static char sesja_login[KONTO_LOGIN] = "";
static int sesja_rola = ROLA_BRAK;

int konto_sprawdz(const char *login, const char *haslo)
{
    int i;
    if (login == NULL || haslo == NULL) return ROLA_BRAK;
    for (i = 0; i < L_KONT; i++)
        if (strcmp(konta[i].login, login) == 0 && strcmp(konta[i].haslo, haslo) == 0)
            return konta[i].rola;
    return ROLA_BRAK;
}

int konto_zaloguj(const char *login, const char *haslo)
{
    int rola = konto_sprawdz(login, haslo);
    if (rola == ROLA_BRAK) return ROLA_BRAK;
    snprintf(sesja_login, sizeof(sesja_login), "%s", login);
    sesja_rola = rola;
    return rola;
}

void konto_wyloguj(void)
{
    sesja_login[0] = '\0';
    sesja_rola = ROLA_BRAK;
}

const char *konto_operator(void) { return sesja_login; }
int konto_rola(void) { return sesja_rola; }

const char *konto_nazwa_roli(int rola)
{
    switch (rola) {
    case ROLA_ADMIN:   return L_KONTO_ROLA_ADMIN;
    case ROLA_STUDENT: return L_KONTO_ROLA_STUDENT;
    default:           return "-";
    }
}
