# stud_sys

**Wersja dokumentacji:** `0384673`

`stud_sys` to terminalowy system czasu rzeczywistego z prostym harmonogramem RT, formularzami typu `blankiet` i raportem stanu pracy. Projekt wywodzi się ze starszego systemu badawczego, ale aktualna wersja została uproszczona i dostosowana do pracy w terminalu `ncurses`.

Obecny wariant repo jest przygotowany głównie do prezentacji zadania `Budzik`, przy zachowaniu pełnego silnika harmonogramu i raportowania.

## Co robi system

System uruchamia zestaw usług zapisanych jako rekordy `agenda`. Każda usługa ma:

- nazwę,
- tryb pracy,
- priorytet,
- okres wywołania (`Interval`),
- opóźnienie do najbliższego uruchomienia (`delay`).

Scheduler w `scheduler.c` cyklicznie:

- odlicza opóźnienia zadań,
- wybiera gotowe rekordy,
- przenosi je do kolejki wykonania,
- uruchamia przypisany moduł RT.

W praktyce system pozwala:

- definiować zadania czasowe,
- obserwować ich stan,
- modyfikować rekordy przez formularze tekstowe,
- sprawdzać stan pracy schedulera w raporcie systemowym.

## Aktualny widok programu

Po starcie system pokazuje **ekran logowania** (`login.c`). Konta
demonstracyjne (`konta.c`): `student` / `st` (operator, podpowiedziany - wystarczy
wpisać hasło) i `admin` / `admin` (administrator). `Tab` przechodzi po polach
i przyciskach `OK`/`Anuluj` (`Shift+Tab` wstecz), `Enter` loguje, `Esc` kończy pracę; po 3 nieudanych próbach system się zamyka.
Logowania i wylogowania trafiają do `/tmp/stud_sys.log`.

Interfejs jest w stylu DOS-owych programów **Turbo Vision** (`tv.c`):
jednolity niebieski pulpit, cyjanowy pasek informacyjny i szary pasek menu
u góry, pasek klawiszy u dołu (klawisz na czarnym, opis na cyjanowym),
niebieskie okna z podwójną ramką, tytułem `[ TYTUŁ ]` i czarnym cieniem,
cyjanowe pola wpisu, szare przyciski i czerwony panel aplikacji. Ramki i znaki semigraficzne
wymagają terminala w UTF-8; w innym kodowaniu są rysowane znakami ACS.

![Pulpit stud_sys](docs/screenshots/pulpit.png)

| Logowanie | Stan systemu |
|---|---|
| ![Logowanie](docs/screenshots/logowanie.png) | ![Stan systemu](docs/screenshots/stan_systemu.png) |
| **Budzik** | **MQTT** |
| ![Budzik](docs/screenshots/budzik.png) | ![MQTT](docs/screenshots/mqtt.png) |

Więcej zrzutów (zdarzenia, wersja angielska): [`docs/screenshots/`](docs/screenshots/).

Po zalogowaniu widać **pulpit** (`desktop.c`) - ekran główny w stylu
desktopu:

- górny pasek z nazwą systemu, operatorem, datą i zegarem, pod nim pasek menu
  z rozwijanymi listami (`F10`, `Alt+litera`; System, Aplikacje, Widok, Pomoc),
  `F1` - okno z listą klawiszy,
- numerowane okna (kafelki 1-4, panel aplikacji 5): `F6`, `Alt+1..5`, `Alt+F3` zamyka
  kafelek, `Enter` na kafelku - jego akcja; `Esc` pyta o zakończenie pracy (`Tak`/`Nie`),
- kafelki stanu odświeżane co sekundę: `BUDZIKI` (liczba i najbliższy budzik
  z odliczaniem), `HARMONOGRAM RT` (aktywne zadania, kolejka, alarmy),
  `CZUJNIK IoT` (wartość, alarm, wykres ostatnich pomiarów, progi), `SYSTEM` (operator, czas pracy, węzeł, pamięć; `W` wylogowuje),
- dialog `APLIKACJE` z przyciskami - repo jest ustawione w tryb
  prezentacyjny, więc każdy operator widzi:
  - `1 Budzik`
  - `2 Demo IoT` (symulowany czujnik)
  - `3 Stan systemu`

  a administrator (`admin`) dodatkowo moduły administracyjne:
  - `4 O systemie` - podgląd logu systemu i informacje o systemie
  - `5 MQTT` - konfiguracja publikacji pomiarów do brokera
- pasek klawiszy (`Esc Koniec`, `1-3 Otworz`, `Tab Wybor`, `Enter Uruchom`, ...).

Aplikację wybiera się strzałkami lub `Tab` i otwiera `Enter`, albo od razu
klawiszem `1`-`3`. Szybkie akcje: `N` - nowy budzik (formularz na pulpicie),
`S` - czujnik IoT wł./wył., `R` - przerysowanie ekranu, `Z` - dziennik
zdarzeń, `H` - dziennik harmonogramu RT. Zdarzenia (budzik, alarm czujnika, akcje) pokazują się jako baner
na dolnym pasku, a licznik nieprzeczytanych na górnym.
`Esc` na pulpicie kończy pracę systemu. Scheduler pracuje
w tle także wtedy, gdy pulpit czeka na klawisz.

Historyczny przełącznik `GRAFICZNY/TEKSTOWY` nie jest pokazywany w wersji
`ncurses`, ponieważ ten backend udostępnia wyłącznie interfejs tekstowy.

Pozostałe moduły pozostają w kodzie, ale nie są eksponowane na pulpicie prezentacyjnym.

## Główny scenariusz użycia

Najważniejszy aktywny moduł to `Budzik`.

Umożliwia on:

- dodawanie nowych budzików,
- edycję istniejących wpisów,
- usuwanie wpisów,
- podgląd czasu pozostałego do uruchomienia,
- obserwację odliczania na żywo na liście budzików.

Raport `-- Stan systemu --` służy do pokazania:

- jakie rekordy są aktywne,
- jaki mają okres,
- jaki mają priorytet,
- jakie jest ich bieżące opóźnienie.

To jest podstawowy ekran diagnostyczny systemu RT.

Ekran ma formę odświeżanego dashboardu: pokazuje podsumowanie aktywnych zadań,
kolejkę i alarmy, a niżej czytelną tabelę. Nawigacja jest zawsze opisana w
dolnym pasku; `Esc` wraca bezpośrednio na pulpit.

Zadania można też opisać w pliku JSON (`~/.stud_sys_zadania.json` albo
`./stud_sys --zadania examples/zadania.json`): budziki, symulowane czujniki, publikacja MQTT i reguły (np. „Temp hala > 28 → powiadom”)
z parametrami i harmonogramem są wstawiane do agendy przy starcie.
`./stud_sys --sprawdz plik.json` sprawdza plik bez uruchamiania systemu
(kod wyjścia 0/1). Na pulpicie `J` otwiera builder **Nowe zadanie**, który
dopisuje zadanie do pliku i od razu je uruchamia. W tym pliku aplikacja Budzik
zapisuje też swoje budziki (stary `~/.stud_sys_budz.dat` jest przenoszony przy
pierwszym starcie). Format:
[`docs/zadania_json.md`](docs/zadania_json.md).

Gotowy scenariusz uruchomienia symulowanego czujnika opisano w
[`examples/iot-monitor.md`](examples/iot-monitor.md).

## Architektura

Projekt składa się z czterech warstw:

### 1. Scheduler i stan systemu

Pliki:

- `core.c`, `core.h`
- `scheduler.c`, `scheduler.h`
- `zlecenia.c`, `zlecenia.h`
- `konfig.c`
- `konfig.h`
- `blank/sys_dekl.h`

Odpowiedzialność:

- inicjalizacja usług,
- utrzymanie tablicy `SysA`,
- kolejka zadań gotowych do wykonania,
- wybór zadania do uruchomienia,
- wspólne operacje na rekordach `agenda`.

### 2. Silnik formularzy i raportów

Pliki:

- `blank/wewy*.c` (`wewy.c`, `wewy_pola.c`, `wewy_raporty.c`, `wewy_dane.c`, `wewy_blankiet.c`, `wewy_liczby.c`)
- `rap_bl.c`
- `blank/term_ncurses.c`

Odpowiedzialność:

- rysowanie okien i kontrolek,
- obsługa klawiatury,
- raporty i blankiety,
- wspólna logika Enter/Esc/decyzji.

### 3. Moduły funkcjonalne

Pliki:

- `budz.c` - budziki i lista odliczania
- `sys_rap.c` - raport stanu systemu
- `sprawdz.c` - zadanie nadzorcze
- `mqtt_pub.c` - publikacja danych do MQTT
- `sensor_sim.c` - prosty symulator czujnika
- `admin.c` - ekran informacji o systemie

### 4. Warstwa terminala

Pliki:

- `blank/term_ncurses.c`
- `blank/term_ncurses.h`

Odpowiedzialność:

- inicjalizacja `ncurses`,
- mapowanie klawiszy,
- operacje na ekranie,
- tryb tekstowy dla macOS/Linux/Unix.

## Jak zbudowany jest rekord RT

Każde aktywne zadanie jest osadzone w strukturze `agenda` zdefiniowanej w `blank/sys_dekl.h`.

Najważniejsze pola:

- `name` - nazwa zadania,
- `mode` - typ pracy,
- `Interval` - okres uruchamiania,
- `delay` - czas do najbliższego uruchomienia,
- `prior` - priorytet bazowy,
- `prior_plus` - wzrost priorytetu przy oczekiwaniu,
- `number_of_calls` - licznik wywołań,
- `S` - wskaźnik do definicji usługi.

Na tej strukturze opierają się:

- scheduler,
- lista usług,
- raport `Stan systemu`,
- moduły takie jak `Budzik` i `MQTT Publisher`.

## Budowanie

Wymagania:

- kompilator `gcc`
- biblioteka `ncurses` z obsługą szerokich znaków (`ncursesw`; Debian/Ubuntu: `libncurses-dev`, macOS: systemowa albo `brew install ncurses`)

### CMake (Linux i macOS)

Zalecany sposób budowania wraz z testami:

```bash
cmake -S . -B build -DSTUDSYS_LANG=PL
cmake --build build
ctest --test-dir build --output-on-failure
```

Dostępne opcje:

- `-DSTUDSYS_LANG=PL` lub `-DSTUDSYS_LANG=EN`,
- `-DSTUDSYS_MQTT=ON` — wymaga biblioteki Eclipse Paho MQTT C,
- `-DBUILD_TESTING=OFF` — pomija budowanie testów,
- `-DSTUDSYS_UI_TESTS=AUTO|ON|OFF` — smoke test UI (domyślnie `AUTO`: uruchamiany, gdy jest Python 3 z pakietem `pyte`; `ON` wymaga go, jak w CI).
- `-DSTUDSYS_TS_GUARD=ON|OFF` — odczekanie 1 s na końcu builda. Domyślnie włączone, gdy generator Makefiles używa GNU Make 3.x (systemowy `make` na macOS). Taki make porównuje czasy plików z dokładnością do sekundy, więc nagłówek zmieniony w tej samej sekundzie, w której skończył się build, nie wymuszał przebudowy. Generator Ninja (`cmake -G Ninja`) i GNU Make 4.x nie potrzebują tej przerwy. Ręczny `makefile` robi to samo po linkowaniu.

Plik wykonywalny powstaje jako `build/stud_sys`.

Testy (`tests/`, uruchamiane przez `ctest`):

- `scheduler`, `terminal` — harmonogram RT i warstwa terminala,
- `test_budz`, `test_mqtt` — Budzik (czas alarmu, format odliczania, zapis budzików do JSON i migracja starego `.dat`) i konfiguracja MQTT; plik testu włącza testowany `.c`, więc sprawdza też funkcje `static`,
- `test_wewy` — funkcje tekstowe silnika formularzy (podział na słowa, kontrola liczb i znaków),
- `test_tv` — znaczniki klawiszy `~X~`, dopasowanie paska klawiszy do szerokości ekranu i klawisze rozwijanego menu (`tv_menu.c`),
- `test_zadania` — zadania z pliku JSON: parser, ścisła walidacja z miejscem błędu, locale z przecinkiem, wstawianie do agendy,
- `zadania_sprawdz_*` — `stud_sys --sprawdz` na poprawnym przykładzie i na pliku z błędami (kod wyjścia, miejsca błędów),
- `ui_smoke` — program uruchamiany w pseudoterminalu, ekran czytany przez `pyte`: menu, dodanie i usunięcie budzika, odliczanie, Stan systemu, wyjście `Esc`,
- `ui_tn` — pytanie `<t/n>?` silnika formularzy (`potwierdz_tn()`) w pseudoterminalu: tekst, obcięcie, odtworzenie tła, odpowiedzi `t`/`n`/`Esc`.
- `ui_mscanf` — `mscanf()` silnika formularzy w pseudoterminalu: format jako literał napisu (bez zapisu do pamięci tylko do odczytu) i `%s` kopiowane w całości z `EOS`.
- `ui_klawisz` — `GET_char()` w pseudoterminalu: strzałki (`ESC [ A`, SS3 `ESC O B`) wysłane w kilku kawałkach z przerwą dłuższą niż `ESCDELAY` dają kod strzałki, a nie `Esc` i zwykłe znaki; samo `Esc` nadal daje 27.

Testy używają tymczasowego `HOME`, więc nie dotykają plików `~/.stud_sys_*`. Lokalnie `pyte` najprościej zainstalować w venv:

```bash
python3 -m venv .venv && .venv/bin/pip install pyte
cmake -S . -B build -DPython3_EXECUTABLE=$PWD/.venv/bin/python
```

### Makefile

Budowanie podstawowe:

```bash
make
```

Budowanie z obsługą MQTT:

```bash
make MQTT=1
```

Wybór języka interfejsu TUI (domyślnie `PL`, aktualnie obsługiwany jest też `EN`):

```bash
make TUI_LANG=EN
```

Flagi można łączyć, np. `make MQTT=1 TUI_LANG=EN`. Stringi zlokalizowane są w `loc.h` — nowy język dodaje się przez kolejny blok `#if defined(LANG_XX)`.

Uruchomienie:

```bash
./stud_sys
```

## MQTT

Moduł `MQTT Publisher` pozostaje w projekcie i może publikować stan aktywnych usług do brokera MQTT. W trybie prezentacyjnym nie jest pokazany na pulpicie, ale kod i konfiguracja nadal są obecne.

Aby budować z obsługą MQTT, potrzebna jest biblioteka `paho-mqtt-c`.

Przykład:

```bash
# macOS
brew install paho-mqtt-c

# Debian/Ubuntu
sudo apt-get install libpaho-mqtt-dev
```

## Najważniejsze pliki

- `core.c` - start systemu, pętla pulpitu
- `desktop.c` - pulpit (ekran startowy): kafelki stanu i dialog aplikacji
- `zadania.c` - zadania agendy z pliku JSON (parser cJSON w `third_party/cjson/`), dopisywanie zadań do pliku
- `reguly.c` - reguły na wartościach zadań (warunek → powiadom / zatrzymaj)
- `zad_dialog.c` - builder zadań: dialog „Nowe zadanie” (`J` na pulpicie)
- `tv.c` - wygląd w stylu Turbo Vision: pulpit, pasek informacyjny, pasek menu, pasek klawiszy, okna, dialogi, panel, przyciski
- `tv_menu.c` - rozwijane menu (F10, Alt+litera, strzałki) i dialogi z przyciskami (`tvd_pytanie()`, Tab); `Alt+litera` przychodzi z `GET_char()` jako `SPEC` + kod skaningowy jak w DOS
- `sparkline.c` - historia pomiarów i wykres ASCII w kafelku czujnika
- `powiadom.c` - dziennik zdarzeń systemu (powiadomienia na pulpicie)
- `rtlog.c` - dziennik harmonogramu RT (zdarzenia agendy i kolejki)
- `login.c`, `konta.c` - ekran logowania, konta operatorów i bieżąca sesja
- `core.h` - wspólny stan aplikacji dla modułów (usługa, kolory, pasek statusu)
- `scheduler.c` - scheduler RT (agenda, kolejka)
- `zlecenia.c` - wspólne formularze i decyzje modułów usług
- `konfig.c` - rejestracja usług
- `budz.c` - główny moduł demonstracyjny
- `sys_rap.c` - raport diagnostyczny
- `docs/presentation_budzik.md` - scenariusz prezentacji
- `docs/user_guide.md` - instrukcja obsługi dla użytkownika
- `docs/architecture.md` - dokumentacja techniczna

## Ograniczenia

- interfejs jest terminalowy i oparty na starym modelu formularzy,
- tryb graficzny jest historyczny i ma ograniczone znaczenie w wersji `ncurses`,
- projekt nie jest nowoczesnym frameworkiem RT; to lekki system demonstracyjny z własnym schedulerem i formularzami.

## Dokumentacja

- `docs/index.md` - strona startowa dokumentacji
- `docs/quick_start.md` - szybkie uruchomienie
- `docs/user_guide.md` - instrukcja użytkownika
- `docs/operator_cheatsheet.md` - skrócona ściąga do prezentacji
- `docs/presentation_budzik.md` - scenariusz demo
- `docs/architecture.md` - opis techniczny
- `docs/zadania_json.md` - format pliku zadań JSON
