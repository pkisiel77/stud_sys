/*---------------------------------
Data:  18.11.2001

Autor: gonzo77@poczta.fm
---------------------------------*/

#include "blank/moje.h"
#include "admin.h"
#include "loc.h"
#include "scheduler.h"
#include "core.h"
#include "konfig.h"
#include "ui_wpis.h"
#include <stdio.h>
#include <string.h>

/* ================================================================ */
/* O systemie: menu (przeglad logu, informacje) i okno podgladu.
   Okna rysuje modul sam (ui_wpis.h) - jak Budzik i MQTT - zamiast
   komentarzy blankietu; podglad odswieza sie co sekunde. */

#define ADM_LOG_PATH "/tmp/stud_sys.log"
#define ADM_ROWS     64
#define ADM_ROW_LEN  100
#define ADM_MENU_N   2

static struct {
	struct ui_tlo tlo;
	int sel;
	int widok;                         /* -1: samo menu; 0: log; 1: informacje */
	int n;
	char wiersze[ADM_ROWS][ADM_ROW_LEN];
} AW = {{NULL, 0, 0, 0, 0}, 0, -1, 0, {{0}}};

/* Ostatnie (niepuste) wpisy logu systemu. */
static void adm_wczytaj_log(void)
{
	char line[256];
	char bufor[ADM_ROWS][ADM_ROW_LEN];
	int n = 0, i, start;
	FILE *fp = fopen(ADM_LOG_PATH, "r");
	AW.n = 0;
	if (fp == NULL) {
		snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, L_ADMIN_ERR_LOG_OPEN, ADM_LOG_PATH);
		return;
	}
	while (fgets(line, sizeof(line), fp) != NULL) {
		size_t len = strlen(line);
		if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
		if (len == 0) continue;
		snprintf(bufor[n % ADM_ROWS], ADM_ROW_LEN, "%.96s", line);
		n++;
	}
	fclose(fp);
	start = n > ADM_ROWS ? n - ADM_ROWS : 0;
	for (i = start; i < n; i++)
		snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, "%s", bufor[i % ADM_ROWS]);
	if (AW.n == 0) snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, "%s", L_ADMIN_LOG_EMPTY);
}

static void adm_wczytaj_info(void)
{
	int i, zlecenia = 0;
	for (i = 1; i <= AgendaMax && i < AG_SIZE; i++)
		if (SysA[i] != NULL && SysA[i]->number_of_calls != 0) zlecenia++;
	AW.n = 0;
	snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, "%s", L_ADMIN_SYS_INFO_LINE);
	snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, L_ADMIN_INFO_NODE, (int)NODE_NO, Liczba_opcji);
	snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, L_ADMIN_INFO_AGENDA, zlecenia, AG_SIZE - 1);
	snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, L_ADMIN_INFO_MEM, lwmall);
	snprintf(AW.wiersze[AW.n++], ADM_ROW_LEN, L_ADMIN_INFO_LOG, ADM_LOG_PATH);
}

static void adm_odswiez(int wymus)
{
	static time_t ostatnio = 0;
	time_t teraz = time(NULL);
	char *menu[ADM_MENU_N + 1] = {L_ADMIN_MENU_BROWSE_LOG, L_ADMIN_MENU_SYS_INFO, "<Esc>"};
	char *w[ADM_ROWS + 1];
	char tytul[64];
	int i, n, first, yp = Y_G0 + 1, xp = X_L0, vy, vx, vxm, max_n;
	if (!wymus && teraz == ostatnio) return;
	ostatnio = teraz;
	ui_przywroc_tlo(&AW.tlo);
	ui_rysuj_okno(yp, xp, yp + ADM_MENU_N + 2, xp + 31, L_ADMIN_MENU_TITLE, menu,
	              ADM_MENU_N + 1, AW.widok < 0 ? AW.sel : -1, 2);
	if (AW.widok >= 0) {
		if (AW.widok == 0) adm_wczytaj_log(); else adm_wczytaj_info();
		vy = yp + 2;
		vx = xp + 4;
		vxm = MXR_MAX - 2;                  /* + 2 kolumny cienia */
		max_n = MYR_MAX - vy - 3;           /* ramka, wiersz <Esc>, cien */
		if (max_n < 1) max_n = 1;
		n = AW.n < max_n ? AW.n : max_n;
		first = AW.n - n;                   /* log: najnowsze na dole */
		for (i = 0; i < n; i++) w[i] = AW.wiersze[first + i];
		w[n] = "<Esc>";
		snprintf(tytul, sizeof(tytul), "%s",
		         AW.widok == 0 ? L_ADMIN_MENU_BROWSE_LOG : L_ADMIN_MENU_SYS_INFO);
		ui_rysuj_okno(vy, vx, vy + n + 2, vxm, tytul, w, n + 1, -1, 2);
	}
	term_flush();
}

/* ================================================================ */
int admin_blankiet(int nr_rekordu, int ob_pocz,	int ob_konc,
									   int x_lewy_gorny,	int y_lewy_gorny,
									   int anim_pid, char *D)
{
	int w, ch;
	(void)nr_rekordu; (void)ob_pocz; (void)ob_konc; (void)x_lewy_gorny;
	(void)y_lewy_gorny; (void)anim_pid; (void)D;

	setcursor(nocursor);
	AW.widok = -1;
	ui_zapamietaj_tlo(&AW.tlo, Y_G0 + 1, MYR_MAX - Y_G0);
	for (;;) {
		w = ui_klawisz_menu(ui_czekaj_klawisz(adm_odswiez), &AW.sel, ADM_MENU_N, adm_odswiez);
		if (w == UI_NIC) continue;
		if (w < 0 || w >= ADM_MENU_N) break;
		AW.widok = w;                       /* podglad do dowolnego klawisza */
		ch = ui_czekaj_klawisz(adm_odswiez);
		if (ch == SPEC) GET_char();
		AW.widok = -1;
		adm_odswiez(1);
	}
	ui_przywroc_tlo(&AW.tlo);
	ui_zwolnij_tlo(&AW.tlo);
	term_flush();
	setcursor(cursor);
	return BLANKIET_UI_EXIT;
}

char *dane_admin(int ob_pocz, int ob_konc, int *rozmiar_ob)
 {
	(void)ob_pocz; (void)ob_konc;
	static struct Service *S;
    struct admin *St;
	int x,y;
    S=Service;
	*rozmiar_ob=S->str_size;
	St=(struct admin *)Malloc(S->l_rek_max*(*rozmiar_ob));
	x=m_wherex(); y=m_wherey(); setcursor(nocursor);
	term_printf(Y_G0,X_tyt,attr_title,"%s",S->name);
	term_cur(y,x); setcursor(cursor);
	return (char *)St;
}

void wpis_admin(int ob_pocz, int ob_konc, char *D, int rozmiar_ob, char zapis[], char *Kod_op)
{
    (void)ob_pocz; (void)ob_konc; (void)D; (void)rozmiar_ob; (void)zapis; (void)Kod_op;
}

int dec_admin(int decyzja, int kod_decyzji, int nr_dec, int kod_raportu, int np, int *nr_rekordu)
{
	(void)nr_dec; (void)np; (void)nr_rekordu;
	switch(kod_decyzji)
	 {case DEC_GEN_KOD:
	 	 switch(decyzja)
		 {case 't': 
		  break;
		  default: break;
		 }
		break;
		default: break;
	}
	return kod_raportu;
}
