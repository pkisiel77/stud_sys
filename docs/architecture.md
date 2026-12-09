# Architektura systemu

## Cel

Ten dokument opisuje techniczną budowę `stud_sys` z perspektywy developera. Koncentruje się na aktualnym stanie projektu: schedulerze RT, rekordach `agenda`, silniku blankietów oraz głównych modułach funkcjonalnych.

## Warstwy systemu

Projekt ma cztery główne warstwy:

1. definicja usług i start systemu,
2. scheduler i agenda zadań,
3. silnik blankietów i raportów,
4. moduły funkcjonalne.

## Start systemu

Punkt wejścia:

- `core.c`

Przebieg startu:

1. `main()` inicjalizuje konsolę przez `InitConsole()`.
2. `open_sys()` buduje konfigurację usług przez `set_services()`.
3. `open_sys()` zeruje agendę i kolejkę przez `scheduler_init()` (`scheduler.c`) i inicjalizuje rekordy startowe `agenda` dla usług RT.
4. lista aplikacji jest budowana przez `build_presentation_menu()`, a przyciski dialogu aplikacji na pulpicie opisuje tablica `desk_apps[]`.
5. `login_run()` (`login.c`) pokazuje ekran logowania; dane sprawdza `konto_zaloguj()` (`konta.c`). Brak logowania (Esc, 3 nieudane próby) kończy pracę.
6. `desktop_run()` (`desktop.c`) pokazuje pulpit i zwraca wybraną aplikację; wejście w usługę kieruje do `raporty(...)`. `DESKTOP_LOGOUT` (klawisz `W`) kończy sesję i wraca do kroku 5.

W aktualnym trybie prezentacyjnym pulpit pokazuje każdemu operatorowi:

- `Budzik`
- `Demo IoT: czujnik symulowany`
- `-- Stan systemu --`

a administratorowi (`konto_rola() == ROLA_ADMIN`) także `O systemie...`
(`admin.c`) i `MQTT Publisher` (`mqtt_pub.c`). `build_presentation_menu()`
dopisuje je na końcu (szuka usług po `decyzje`), a `core.c` przycina liczbę
ikon do `DESK_APPS_USER` dla zwykłego operatora. `O systemie` rysuje własne
okna (`ui_wpis.h`, jak Budzik i MQTT): menu i podgląd odświeżany co sekundę
(ostatnie wpisy `/tmp/stud_sys.log`, informacje o węźle, agendzie i pamięci).

Przełącznik tekst/grafika pozostaje elementem historycznych backendów. Wersja
`ncurses` działa wyłącznie w trybie tekstowym i nie pokazuje tego przełącznika.

Pozycja `Stan systemu` otwiera dedykowany dashboard zamiast ogólnego silnika
formularzy. Dashboard pobiera migawkę agendy i kolejki, prezentuje alarmy oraz
stan zadań i pozostawia scheduler aktywny podczas przeglądania.

## Rejestracja usług

Plik:

- `konfig.c`

Każda usługa ma wpis `struct Service`.

Najważniejsze pola:

- `name` - nazwa usługi,
- `kod_uslugi` - numer logiczny usługi,
- `str_size` - rozmiar rekordu,
- `main_modul` - callback RT uruchamiany przez scheduler,
- `def_blankiet` - formularz/raport,
- `dane_rap_bl` - dostarczenie danych do blankietu,
- `wpis_rap_bl` - zapis zmian,
- `decyzje` - obsługa decyzji z blankietu.

Aktywne moduły zarejestrowane w systemie:

- `Sprawdz.otoczenia`
- `Budzik`
- `O systemie...`
- `MQTT Publisher`
- `Czujnik Sim`
- `-- Stan systemu --`

## Model danych RT

Podstawowa struktura:

- `blank/sys_dekl.h`

Centralnym obiektem systemu jest `struct agenda`.

Najważniejsze pola:

- `name`
- `mode`
- `Interval`
- `delay`
- `prior`
- `prior_plus`
- `cur_prior`
- `number_of_calls`
- `S`

Znaczenie:

- `Interval` określa cykl uruchamiania,
- `delay` określa czas do najbliższego uruchomienia,
- `prior` i `cur_prior` sterują wyborem zadania,
- `S` łączy rekord z definicją `struct Service`.

W praktyce rekord `agenda` jest nagłówkiem rekordu usługi. Za nim może znajdować się payload specyficzny dla modułu, np.:

- `struct budzik`
- `struct mqtt_cfg`
- `struct sensor_sim`

## Przepływ wykonania RT

Główny przepływ:

1. rekord znajduje się w `SysA`,
2. `check_agenda()` zmniejsza `delay`,
3. gotowe rekordy trafiają do kolejki przez `insert_to_queue()`,
4. `check_queue()` wybiera rekord do wykonania,
5. wywoływany jest `A->S->main_modul(A)`; `check_services()` (wołana z `GET_char()`)
   powtarza kroki 4–5, aż w kolejce nie zostanie nic gotowego,
6. po wykonaniu rekord wraca do dalszego harmonogramowania albo jest usuwany.

Powiązane funkcje (`scheduler.c`, deklaracje w `scheduler.h` i `blank/sys_dekl.h`):

- `check_agenda()`
- `insert_to_agenda()`
- `insert_to_queue()`
- `check_queue()`
- `cancel_serv()`

Cykl życia zlecenia w kolejce:

- wywołanie (`number_of_calls`) liczy się dopiero, gdy rekord wejdzie do kolejki;
  aktywacja rekordu, który wciąż czeka w kolejce, łączy się z poprzednią,
- rekord z `number_of_calls == 0` jest usuwany z agendy dopiero po wykonaniu
  ostatniego wywołania (`agenda_oczekuje()`); `free_service()` usuwa go też z `SysQ`,
- `status` decyduje o aktywacji rekordu, który wciąż jest w kolejce:
  0 – pomijana, 1 – drugi wpis, wykona się po poprzedniej (rekord uzbraja
  `cancel_serv()`), 2 – zastępuje poprzednią (jeden wpis, czas oczekiwania od nowa),
- `prior_plus` podnosi `cur_prior` o tyle za każdą sekundę czekania w kolejce,
- pełna agenda/kolejka nie zatrzymuje planisty: zdarzenie trafia do dziennika RT
  i powiadomień; komunikat z czekaniem na klawisz tylko poza planistą (formularze),
- dashboard i kafelki pulpitu oceniają stan przez `agenda_oczekuje()`: „Gotowe”
  to rekord czekający na wykonanie, nie wpis już wykonany.

Dziennik RT (`rtlog.c`): `insert_to_agenda()`, `insert_to_queue()` i
`free_service()` zapisują zdarzenia (dodano / gotowe / usunięto / brak miejsca)
w pierścieniowym buforze `RTLOG_MAX` wpisów; kolejne aktywacje tego samego
zlecenia składają się w jeden wpis z licznikiem. Pulpit pokazuje dziennik pod
klawiszem `H`. Moduł nie zależy od terminala - test w `tests/test_rtlog.c`.

## Pamięć i cykl życia rekordu

Rekordy usług są alokowane dynamicznie.

Główne miejsca:

- `service_default()` - tworzenie domyślnego rekordu usługi,
- `insert_to_agenda()` - kopiowanie lub dołączanie do agendy,
- `free_agenda_mem()` - zwalnianie pamięci pól dynamicznych,
- `free_service()` - zwalnianie całego rekordu.

Ważne:

- `agenda->name` jest alokowane dynamicznie i musi być zwalniane przez wspólny cleanup,
- rekordy raportowe i rekordy RT nie powinny mieszać wskaźników do tymczasowych danych.

## Silnik blankietów

Pliki:

- `blank/wewy.c` - klawiatura, `okno_menu()`, komunikaty, przełączniki trybu, `wczytaj_*()`; definiuje globalne zmienne silnika
- `blank/wewy_pola.c` - pola znakowe i grupowe, indeksy tablic, formaty, okno pomocy
- `blank/wewy_raporty.c` - pola tekstowe, hasła i uprawnienia, definicje i pamięć raportów, zapis raportu
- `blank/wewy_dane.c` - API pól formularza: `dana_*()`, `tabl_*()`, `grupa_*()`, `blankiet()`
- `blank/wewy_blankiet.c` - `rap_blank()`: pętla blankietu, obsługa wpisu, otwieranie i animacja
- `blank/wewy_liczby.c` - pola liczbowe (float/double/int, tablice liczb)
- `blank/wewy_wsp.h` - wspólny prolog plików `wewy*.c`
- `rap_bl.c`

Silnik odpowiada za:

- rysowanie pól i okien,
- obsługę Enter/Esc,
- przejścia między kontrolkami,
- wykonanie decyzji zdefiniowanych przez moduł.

Typowy przepływ formularza:

1. `raporty(...)` uruchamia raport dla usługi,
2. `def_blankiet(...)` renderuje i obsługuje pola,
3. kontrolki zwracają numer kolejnego kroku,
4. decyzja trafia do `decyzje(...)`,
5. wynik decyzji określa zapis, wyjście albo przejście dalej.

To jest najwrażliwsza warstwa projektu. Błędne wskaźniki lub zły kontrakt rekordu zwykle kończą się tu crashem albo zapętleniem.

## Kontrakt modułu blankietu

Każdy moduł raportowy powinien trzymać się tego kontraktu:

1. `dane_rap_bl()` musi zwrócić poprawny wskaźnik do danych i ustawić `*rozmiar_ob`,
2. `def_blankiet()` musi pracować na poprawnym rekordzie,
3. kontrolki grupowe muszą dostać adres rekordu, a nie przypadkowego pola,
4. `decyzje()` musi zwracać kody zgodne z silnikiem raportu,
5. zapis nie może mieć niespodziewanych efektów ubocznych przy zwykłym otwarciu raportu.

To był główny obszar ostatnich napraw stabilizacyjnych.

## Moduł Budzik

Plik:

- `budz.c`

Rola:

- główny moduł prezentacyjny,
- zarządzanie listą alarmów,
- formularz dodawania i edycji wpisu,
- przeliczanie czasu do alarmu,
- widok listy z żywą aktualizacją countdownu.

Ważne elementy:

- `budz_main()` - callback RT,
- `budz_blankiet()` - główny formularz usługi,
- `budz_menu_live()` - lista z dynamicznym odświeżaniem,
- `ustaw_czas_budzika()` i `ustaw_delay_budzika()` - przeliczenia czasu.

## Raport Stan systemu

Plik:

- `sys_rap.c`

Rola:

- podgląd rekordów `agenda`,
- diagnostyka pracy schedulera,
- wgląd w okres, priorytet i opóźnienie zadań.

Obecna wersja została uproszczona tak, aby uniknąć błędów grupowej kontrolki rekordowej. Raport korzysta z prostszego renderowania rekordu.

## MQTT i czujnik symulowany

Pliki:

- `mqtt_pub.c`
- `sensor_sim.c`

Rola:

- `MQTT Publisher` publikuje dane aktywnych usług do brokera,
- `Czujnik Sim` generuje przykładowe dane okresowe.

W trybie prezentacyjnym nie są eksponowane na pulpicie, ale pozostają częścią architektury i konfiguracji usług.

## Warstwa terminala

Pliki:

- `blank/term_ncurses.c`

Rola:

- inicjalizacja `ncurses`,
- mapowanie klawiszy specjalnych,
- operacje ekranowe,
- buforowanie i flush terminala.

Przy pracy z UI trzeba uważać na:

- pełne repainty całego okna,
- wypisy na `stderr`,
- zbyt częste odświeżanie w pętli wejścia.

To były źródła migania i problemów z interfejsem w ostatnich iteracjach.

## Pliki kluczowe

- `core.c` - start systemu i główne menu
- `core.h` - wspólny stan aplikacji dla modułów (`Service`, kolory `attr`/`at_wpis`, `X_time`, ...)
- `scheduler.c` - scheduler RT: agenda `SysA`, kolejka `SysQ`, cykl życia rekordów
- `rtlog.c` - dziennik zdarzeń harmonogramu RT
- `login.c` - ekran logowania przed pulpitem; `konta.c` - konta i sesja operatora (bez terminala, test `tests/test_konta.c`)
- `zlecenia.c` - wspólne formularze i decyzje modułów usług (`dane_agendy()`, `decyzje_run()`, ...)
- `konfig.c` - definicja usług
- `blank/sys_dekl.h` - struktury `Service` i `agenda`
- `blank/wewy*.c` - silnik blankietów (podział opisany w sekcji "Silnik blankietów")
- `rap_bl.c` - przepływ raportu
- `budz.c` - główny moduł demonstracyjny
- `ui_wpis.c` - okna menu i pole wpisu dla modułów usług (formularze Budzika i MQTT zostają na ekranie podczas wpisu)
- `zadania.c` - zadania agendy z pliku JSON (`--zadania PLIK` albo `~/.stud_sys_zadania.json`, wczytywane w `open_sys()`; tu też zapisuje swoje budziki aplikacja Budzik, a stary `~/.stud_sys_budz.dat` jest jednorazowo migrowany); parser cJSON w `third_party/cjson/`; format w `docs/zadania_json.md`; `zadania_dopisz()` dopisuje zadanie (walidacja przez JSON, zapis przez plik tymczasowy); typy: budzik, czujnik, mqtt, regula
- `reguly.c` - reguły z pliku zadań: warunek na `A->rt.value` zadania i akcja (powiadom / zatrzymaj), oceniane co sekundę przez hak `scheduler_po_sekundzie` w `scheduler.c`
- `zad_dialog.c` - builder zadań: dialog „Nowe zadanie” (`J`), logika pól bez rysowania (`zd_klawisz()`, `zd_do_def()`)
- `tv.c` - wygląd w stylu Turbo Vision (paleta `TV_*`, pulpit, pasek informacyjny, pasek menu i pasek klawiszy ze znacznikami `~X~`, okna z tytułem `[ TYTUŁ ]`, dialogi, czerwony panel, przyciski, pola wpisu); znaki semigraficzne i cień okna daje warstwa terminala (`term_znak()`, `term_cien()`, `ramka_graficzna()` - podwójna, `ramka_pojedyncza()`)
- `tv_menu.c` - dialogi z przyciskami (`tvd_pytanie()`, logika `tvd_klawisz()`: Tab, Shift+Tab, strzałki, litery, Esc/Alt+F3) oraz rozwijane menu w pasku menu: logika klawiszy bez rysowania (`tvm_klawisz()`, testy w `test_tv`) i pętla `tvm_uruchom()` z przerysowaniem tła co sekundę; `GET_char()` zamienia `Esc`+litera (Alt) na `SPEC` + kod skaningowy DOS (Alt+Q=16 ... Alt+M=50, Alt+1..9=120..128); `Alt+F3` (xterm `kf51`) = 106, `Shift+F6` = 89, `Shift+Tab` = 15
- `sys_rap.c` - raport diagnostyczny
- `loc.h` - tablica stringów TUI dla PL/EN, wybór przez `make TUI_LANG=...`

## Lokalizacja TUI

Wszystkie literały widoczne dla użytkownika żyją w `loc.h` jako makra
`L_<MODUL>_<KLUCZ>`. Makefile mapuje zmienną `TUI_LANG` na `-DLANG_XX`,
a `loc.h` rozgałęzia się po `#if defined(LANG_EN)` / `#else` (domyślnie
PL). Komunikaty `fprintf(stderr, ...)` używane do debugu są celowo poza
tym mechanizmem.

Dodanie nowego języka:

1. dorzucić blok `#elif defined(LANG_XX)` w `loc.h`,
2. zbudować `make TUI_LANG=XX`.

## Zależności runtime

Minimalne:

- `ncurses` z szerokimi znakami (`ncursesw`; w macOS SDK systemowe `libncurses` ma je wbudowane - CMake szuka wtedy zwykłej nazwy). `term_save_image()` zapisuje komórki jako `cchar_t`.
- standardowa biblioteka C

Opcjonalne:

- `paho-mqtt-c` dla `make MQTT=1`

## Rekomendacje dla dalszego rozwoju

1. nie rozpraszać logiki wyjść blankietów po modułach,
2. pilnować kontraktu `dane_rap_bl()` i `def_blankiet()`,
3. ograniczać repainty tylko do zmienionych fragmentów UI,
4. trzymać `agenda` jako jedyne źródło prawdy dla zadań RT,
5. utrzymywać dokumentację zgodną z aktualnym stanem menu i konfiguracji.
