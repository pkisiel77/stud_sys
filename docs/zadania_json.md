# Zadania z pliku JSON

Plik JSON opisuje zadania, które system wstawia do agendy RT przy starcie.
Kod usług zostaje w C (`budz.c`, `sensor_sim.c`, `mqtt_pub.c`), a plik mówi
tylko, **które zadania uruchomić i z jakimi parametrami**. W tym samym pliku
aplikacja Budzik zapisuje swoje budziki.

## Gdzie jest plik

- domyślnie `~/.stud_sys_zadania.json` (brak pliku nie jest błędem),
- albo wskazany przy starcie: `./stud_sys --zadania examples/zadania.json`.

Wynik trafia do dziennika zdarzeń (`Z` na pulpicie), np.
`Plik zadan: dodano 3, juz byly 0, bledy 0`. Każdy błąd jest osobnym
wpisem z miejscem w pliku, np. `JSON: zadania[1].godzina: oczekiwano godziny HH:MM`.

## Builder w programie (`J`)

Zadanie można dopisać do pliku bez edytora: na pulpicie `J` (albo menu
`System` → `Nowe zadanie (JSON)...`) otwiera dialog **Nowe zadanie**:

- `Typ` - `budzik` albo `czujnik` (strzałki lewo/prawo albo spacja),
- pola parametrów wybranego typu; `Wywolan` pojawia się tylko w trybie `seria`,
- `Tab` / strzałka w dół - następne pole, `Shift+Tab` / w górę - poprzednie,
  pierwszy wpisany znak zastępuje wartość pola, liczby z kropką albo przecinkiem,
- `Zapisz` - zadanie przechodzi tę samą walidację co plik (błąd pokazuje się
  w dialogu, np. `co_ile_min: wartosc spoza zakresu 1..1440`), jest dopisywane
  na koniec tablicy `zadania` i od razu wstawiane do agendy; w dzienniku
  zdarzeń pojawia się `Nowe zadanie "..." zapisane w ...`,
- `Anuluj`, `Esc` albo `Alt+F3` - bez zapisu.

Builder zapisuje do pliku tej sesji: podanego w `--zadania` albo domyślnego
(brak pliku - tworzy nowy). Plik jest zapisywany od nowa (wcięcia cJSON) przez
plik tymczasowy; pliku, który nie jest poprawnym JSON-em zadań, nie nadpisuje.

![Dialog Nowe zadanie (czujnik, tryb seria)](screenshots/builder.png)

![Błąd walidacji w dialogu](screenshots/builder_blad.png)

## Sprawdzenie pliku bez uruchamiania

```bash
./stud_sys --sprawdz examples/zadania.json
```

Program nie otwiera terminala: wypisuje poprawne zadania i błędy z miejscem
w pliku, po czym kończy pracę. Kod wyjścia: `0` - plik poprawny, `1` - są
błędy, `2` - nie można przeczytać pliku (nadaje się do skryptów i CI).

```text
  zadania[2]  czujnik  Dobry                    staly, co 1 s, priorytet 100
tests/data/zadania_zle.json: zadania[0].godzina: oczekiwano godziny HH:MM
tests/data/zadania_zle.json: zadania[1].interwal: nieznany klucz
tests/data/zadania_zle.json: bledy: 2, poprawne zadania: 1
```

## Przykład

Pełny przykład: [`examples/zadania.json`](../examples/zadania.json).

```json
{
  "wersja": 1,
  "zadania": [
    { "typ": "budzik", "nazwa": "Przerwa na kawe", "godzina": "10:30",
      "co_ile_min": 5, "wyprzedzenie_min": 15 },
    { "typ": "czujnik", "nazwa": "Temp hala", "progi": [12, 28],
      "harmonogram": { "tryb": "staly", "interwal_s": 1 } },
    { "typ": "regula", "nazwa": "Za goraco", "zadanie": "Temp hala",
      "warunek": ">", "prog": 29, "akcja": "powiadom" }
  ]
}
```

## Format

Korzeń: obiekt z polami `wersja` (zawsze `1`) i `zadania` (tablica, najwyżej
32 zadania). Każde zadanie ma pole `typ` i `nazwa`.

### `budzik`

| Pole | Wymagane | Wartość | Domyślnie |
|---|---|---|---|
| `nazwa` | tak | tekst 1-77 znaków | |
| `godzina` | tak | `"HH:MM"` (np. `"07:05"`) | |
| `co_ile_min` | nie | 1-1440 - odstęp monitów | 2 |
| `wyprzedzenie_min` | nie | 1-1440 - od ilu minut przed godziną | 15 |

Czas wywołań budzika liczy sam moduł (jak w formularzu), więc budzik nie ma
bloku `harmonogram`. Budzik o tej samej nazwie i godzinie, który już jest
w agendzie, nie jest dodawany drugi raz.

Aplikacja Budzik zapisuje budziki w pliku zadań sesji (domyślny albo
`--zadania`): po dodaniu, zmianie lub usunięciu budzika poprawne zadania
`budzik` w pliku są zastępowane budzikami z agendy. Pozostałe zadania i
budziki z błędem (do poprawienia) zostają bez zmian.

**Migracja starego pliku.** Budziki były wcześniej zapisywane binarnie
w `~/.stud_sys_budz.dat`. Przy pierwszym starcie z nową wersją system
dopisuje je do pliku zadań (bez dubli: budzik o tej samej nazwie i godzinie
jest pomijany), a stary plik dostaje nazwę `~/.stud_sys_budz.dat.migrated`
(kopia, nie jest już wczytywana). Wynik trafia do dziennika zdarzeń.
Uszkodzonego starego pliku system nie rusza - zgłasza błąd.

### `czujnik`

Symulowany czujnik IoT (jak `Demo IoT`).

| Pole | Wymagane | Wartość | Domyślnie |
|---|---|---|---|
| `nazwa` | tak | tekst 1-23 znaki (widać ją w Stanie systemu i dzienniku RT) | |
| `przebieg` | nie | `sinus`, `prostokat`, `pila`, `szum` | `sinus` |
| `amplituda` | nie | 0-1000000 | 10 |
| `czestotliwosc_hz` | nie | 0.001-100 | 0.1 |
| `offset` | nie | liczba | 20 |
| `progi` | nie | `[min, max]`, min < max - poza nimi alarm | `[12, 28]` |
| `harmonogram` | nie | patrz niżej | stały, co 1 s |

### `mqtt`

Publikacja wartości zadań do brokera MQTT (jak formularz `Publikacja MQTT`).
Wymaga kompilacji z Paho (`-DSTUDSYS_MQTT=ON` / `make MQTT=1`); bez niej
zadanie trafia do agendy, ale dziennik zdarzeń ostrzega, że MQTT jest
niedostępne.

| Pole | Wymagane | Wartość | Domyślnie |
|---|---|---|---|
| `nazwa` | tak | tekst 1-23 znaki | |
| `broker` | nie | host albo IP, 1-127 znaków | `localhost` |
| `port` | nie | 1-65535 | 1883 |
| `topic` | nie | temat bazowy, 1-63 znaki, bez `+` i `#` | `stud_sys` |
| `qos` | nie | 0-2 | 0 |
| `zrodlo` | nie | nazwa zadania, którego wartości publikować | wszystkie zadania |
| `harmonogram` | nie | patrz niżej | stały, co 30 s |

Komunikaty idą na temat `<topic>/<węzeł>/<nazwa zadania>` (JSON z wartością,
min/max i alarmem). Proces ma jedno połączenie MQTT, więc w agendzie jest
najwyżej jedno zadanie `mqtt`: kolejne jest pomijane (liczy się jako „już
były”), a zadanie z pliku ma pierwszeństwo przed konfiguracją
`~/.stud_sys_mqtt.cfg`. Logowanie do brokera (użytkownik, hasło) ustawia
się w formularzu MQTT.

```json
{"typ": "mqtt", "nazwa": "Do brokera", "broker": "localhost",
 "topic": "stud_sys", "zrodlo": "Temp hala", "harmonogram": {"interwal_s": 10}}
```

### `regula`

Prosta reguła: warunek na wartości innego zadania (wartość pomiaru, jak
w Stanie systemu) i akcja.

| Pole | Wymagane | Wartość | Domyślnie |
|---|---|---|---|
| `nazwa` | tak | tekst 1-23 znaki | |
| `zadanie` | tak | nazwa zadania w agendzie, np. `"Temp hala"` | |
| `warunek` | tak | `>`, `>=`, `<`, `<=` | |
| `prog` | tak | liczba | |
| `akcja` | nie | `powiadom` (wpis w dzienniku zdarzeń), `zatrzymaj` (koniec zadania + wpis) | `powiadom` |

Reguły sprawdza planista co sekundę (bez bloku `harmonogram`). Akcja jest
wykonywana przy **przejściu** warunku z fałszu na prawdę, a nie co sekundę;
dla `powiadom` dziennik dostaje też wpis, gdy wartość wróci do normy.
Zadanie bez żadnego pomiaru nie jest oceniane. Jeśli przy starcie w agendzie
nie ma zadania o nazwie z pola `zadanie` (np. literówka), dziennik zdarzeń
to zgłasza. Reguła o nazwie już istniejącej reguły jest pomijana.

```json
{"typ": "regula", "nazwa": "Awaria", "zadanie": "Temp hala",
 "warunek": "<", "prog": 0, "akcja": "zatrzymaj"}
```

### `harmonogram`

Pola rekordu agendy (`struct agenda`).

| Pole | Wartość | Domyślnie |
|---|---|---|
| `tryb` | `staly` (bez końca), `seria` (`wywolan` razy), `jednorazowe` | `staly` |
| `interwal_s` | 1-86400 - okres wywołań | 1 (`mqtt`: 30) |
| `wywolan` | 1-1000000 - **tylko i obowiązkowo** dla `seria` | |
| `priorytet` | 1-255 | 100 |
| `opoznienie_s` | 0-86400 - do pierwszego wywołania | 0 |

## Walidacja

Walidacja jest ścisła, żeby literówka nie przeszła po cichu:

- nieznany klucz (np. `co_ile` zamiast `co_ile_min`) to błąd,
- liczba całkowita musi być całkowita (`1.5` w `interwal_s` to błąd),
- wartości spoza zakresu, zły typ i brak wymaganego pola to błędy.

Zadanie z błędem jest pomijane, pozostałe się wczytują. Błąd składni JSON
odrzuca cały plik - komunikat podaje linię i kolumnę. Liczby zapisuje się
z kropką (`0.25`) niezależnie od ustawień regionalnych systemu.

## Implementacja

- `zad_dialog.c` / `zad_dialog.h` - builder: dialog „Nowe zadanie” (logika pól
  `zd_klawisz()`, `zd_do_def()` bez rysowania - testy w `tests/test_zadania.c`),
- `zadania.c` - zapis: `zadania_sprawdz_def()` (walidacja zadania przez JSON),
  `zadania_dopisz()` (dopisanie do pliku), `zadania_zapisz_budziki()`
  (budziki aplikacji Budzik), `zadania_plik_sesji()`,
- `budz.c` - `budz_zapisz_do_pliku()` i migracja `budz_migruj_dat()`,
- `mqtt_pub.c` - `mqtt_wstaw()` (zadanie `mqtt` w agendzie, filtr `zrodlo`),
- `reguly.c` / `reguly.h` - reguły: ocena co sekundę (`scheduler_po_sekundzie`
  w `scheduler.c`), akcja przy zmianie warunku,
- `zadania.c` / `zadania.h` - parser (`zadania_parsuj()`, `zadania_wczytaj()`),
  wstawianie do agendy (`zadania_uruchom()`) i start systemu (`zadania_start()`),
- parser JSON: [cJSON](https://github.com/DaveGamble/cJSON) 1.7.18 w
  `third_party/cjson/` (licencja MIT, pliki bez zmian),
- testy: `tests/test_zadania.c` (parser, błędy, locale z przecinkiem,
  wstawianie do agendy), scenariusz w `tests/ui_smoke.py` oraz testy ctest
  `zadania_sprawdz_*` (`--sprawdz` na `examples/zadania.json` i
  `tests/data/zadania_zle.json`).

Nowy typ zadania: funkcja `parsuj_xxx()` (dozwolone klucze + pola) i
`uruchom_xxx()` (rekord przez `service_default()` + `insert_to_agenda()`)
w `zadania.c`, wpis w tablicy typów w `zadania_parsuj()`.
