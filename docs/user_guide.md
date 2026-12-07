# Instrukcja użytkownika

## 1. Do czego służy system

`stud_sys` służy do prezentacji i obsługi prostego systemu czasu rzeczywistego w terminalu. W obecnej konfiguracji głównym zadaniem użytkowym jest `Budzik`.

System pozwala:

- tworzyć wpisy budzików,
- obserwować odliczanie do alarmu,
- przeglądać stan schedulera RT,
- pokazać działanie zadań czasowych podczas prezentacji.

## 2. Co widzi użytkownik po uruchomieniu

Najpierw **ekran logowania**. Konta demonstracyjne:

| Operator  | Hasło   | Rola          |
|-----------|---------|---------------|
| `student` | `st`    | operator      |
| `admin`   | `admin` | administrator |

Operator `student` jest wpisany od razu, a kursor stoi w polu hasła. `Tab`
(albo strzałka w dół) przechodzi kolejno: operator → hasło → `OK` → `Anuluj`,
`Shift+Tab` (strzałka w górę) - wstecz; pierwszy wpisany znak zastępuje
podpowiedź. `Enter` w polu operatora przechodzi do hasła, w polu hasła i na
`OK` loguje, na `Anuluj` kończy pracę. Po błędnym
haśle pojawia się komunikat z numerem próby; po 3 nieudanych próbach system
kończy pracę. `Esc` kończy pracę od razu. Logowania i wylogowania są zapisywane
w `/tmp/stud_sys.log`.

Ekrany wyglądają jak programy DOS-owe w stylu Turbo Vision: jednolity
niebieski pulpit, cyjanowy pasek informacyjny u góry (program, ekran,
operator, data i zegar), pod nim szary pasek menu (aktywna pozycja na
czarnym tle, klawisze na czerwono), u dołu pasek klawiszy (klawisz biały
na czarnym, opis na cyjanowym, np. `Esc Koniec`). Okna mają podwójną
ramkę, tytuł `[ TYTUŁ ]` i czarny cień; pola wpisu są cyjanowe, przyciski
szare. Zaznaczony przycisk jest czarny i oznaczony `▶`.

![Ekran logowania](screenshots/logowanie.png)

![Pulpit](screenshots/pulpit.png)

![Okno zdarzeń nad pulpitem (Z)](screenshots/zdarzenia.png)

Po zalogowaniu widoczny jest **pulpit** - ekran główny systemu:

- górny pasek: nazwa systemu, operator, dzień tygodnia, data i zegar,
- pasek menu z rozwijanymi listami (opis niżej): `System`, `Aplikacje`,
  `Widok`, `Pomoc`,
- cztery kafelki (okna na pulpicie) odświeżane co sekundę:
  - `BUDZIKI` - liczba aktywnych budzików i najbliższy z nich z odliczaniem,
  - `HARMONOGRAM RT` - aktywne zadania, kolejka i alarmy (alarm na czerwono),
  - `CZUJNIK IoT` - bieżąca wartość i stan alarmu, wykres ostatnich pomiarów
    (znaki ` .:-=+*#`, próbki poza progami na czerwono), min/max i progi alarmu,
  - `SYSTEM` - zalogowany operator i jego rola, czas pracy, numer węzła,
    liczba usług, bloki pamięci; `W` wylogowuje (powrót do ekranu logowania),
- czerwony panel `APLIKACJE` z przyciskami:
  - `1 Budzik` - lista budzików i formularz budzika,
  - `2 Demo IoT` - uruchamia symulowany czujnik i pokazuje jego pomiary w Stanie systemu,
  - `3 Stan systemu` - podgląd na żywo wszystkich zadań schedulera RT,
  - tylko dla administratora (nagłówek `APLIKACJE (+ moduly administratora)`):
    - `4 O systemie` - menu: podgląd ostatnich wpisów logu systemu
      (`/tmp/stud_sys.log`: logowania, koniec pracy) albo informacje o systemie
      (węzeł, usługi, zlecenia w agendzie, bloki pamięci); `Esc` zamyka podgląd,
      kolejny `Esc` wraca na pulpit,
    - `5 MQTT` - konfiguracja i połączenie publikacji pomiarów do brokera,
- pod przyciskami opis zaznaczonej aplikacji, na dole pasek klawiszy.

Na pulpicie: strzałki lub `Tab` - wybór przycisku, `Enter` - otwarcie, `1`-`3` (administrator `1`-`5`) -
otwarcie od razu, `Esc` - zakończenie pracy (dialog `Zakonczyc prace systemu?`
z przyciskami `Tak`/`Nie`: `Tab` albo strzałki zmieniają przycisk, `Enter`
wybiera, `T`/`N` od razu, `Esc` wraca na pulpit). Po powrocie z aplikacji
zaznaczenie zostaje na niej, więc `Enter` otwiera ją ponownie.

**Okna.** Kafelki i panel aplikacji to numerowane okna: `1` Budziki,
`2` Harmonogram RT, `3` Czujnik IoT, `4` System, `5` Aplikacje (numer w prawym
górnym rogu ramki). Aktywne okno ma jasną ramkę i ikonę `[■]`. `F6` /
`Shift+F6` - następne / poprzednie okno, `Alt+1`..`Alt+5` - okno o numerze,
`Alt+F3` - zamknięcie kafelka (panelu aplikacji nie da się zamknąć; zamknięte
okna wracają przez `Alt+nr` albo menu `Okno` → `Pokaż wszystkie okna`).
`Enter` na aktywnym kafelku wykonuje jego akcję: Budziki - nowy budzik,
Harmonogram RT - dziennik RT, Czujnik IoT - włączenie/wyłączenie, System -
wylogowanie. `Alt+F3` zamyka także okna aplikacji (jak `Esc`).

![Aktywne okno 2 (Harmonogram RT) z ikoną zamknięcia](screenshots/okna.png)

![Dialog końca pracy](screenshots/dialog_koniec.png)

**Menu.** `F10` otwiera menu `System`, `Alt+litera` - menu z tą literą
(`Alt+S` System, `Alt+A` Aplikacje, `Alt+W` Widok, `Alt+O` Okno, `Alt+P` Pomoc). Strzałki
lewo/prawo zmieniają menu, góra/dół - pozycję, `Enter` albo czerwona litera
pozycji wybiera, `Esc` zamyka. Z prawej strony pozycji widać jej skrót na
pulpicie.

| Menu | Pozycje |
|---|---|
| `System` | Nowy budzik (`N`), Nowe zadanie JSON (`J`), Czujnik IoT wł/wył (`S`), Wyloguj (`W`), Koniec pracy (`Esc`) |
| `Aplikacje` | aplikacje z panelu `APLIKACJE` (`1`-`5`) |
| `Widok` | Zdarzenia (`Z`), Dziennik RT (`H`), Odśwież (`R`) |
| `Okno` | Następne (`F6`), Poprzednie (`Shift+F6`), Zamknij (`Alt+F3`), Pokaż wszystkie, okna 1-5 (`Alt+1`..`Alt+5`) |
| `Pomoc` | Klawisze (`F1`), O programie |

`F1` na pulpicie pokazuje okno z listą klawiszy.

![Rozwinięte menu System](screenshots/menu.png)

Szybkie akcje bez wchodzenia do aplikacji:

- `N` - formularz nowego budzika otwiera się na pulpicie; po zapisie kafelek
  `BUDZIKI` od razu pokazuje go z odliczaniem,
- `J` - builder zadań: dialog `Nowe zadanie` (budzik albo czujnik z
  harmonogramem) dopisuje zadanie do pliku JSON i od razu je uruchamia
  ([opis](zadania_json.md#builder-w-programie-j)),
- `S` - włącza lub wyłącza symulowany czujnik IoT (kafelek `CZUJNIK IoT`),
- `R` - pełne przerysowanie ekranu (np. po zmianie rozmiaru terminala),
- `Z` - dziennik ostatnich zdarzeń,
- `H` - dziennik harmonogramu RT: kiedy zlecenie trafiło do agendy (`+`),
  stało się gotowe i weszło do kolejki (`>`), zostało usunięte (`-`) albo
  zabrakło miejsca (`!`). Kolejne aktywacje tego samego zlecenia są zliczane
  (`x12`), w nagłówku są sumy od startu. Zlecenie systemowe (zegar) jest
  pomijane.

Powiadomienia: zdarzenia systemu (budzik zadzwonił, zapisano budzik, czujnik
włączony/wyłączony, czujnik wszedł w alarm lub wrócił do normy) pokazują się
przez kilka sekund jako baner na dolnym pasku - alarmy na czerwono, informacje
na żółto. Dowolny klawisz chowa baner (`Esc` wtedy tylko chowa baner, nie
kończy pracy). Liczba nieprzeczytanych zdarzeń jest na górnym pasku
(`[Z] nowe: N`); `Z` otwiera listę ostatnich 16 zdarzeń i zeruje licznik.

## 3. Sterowanie

Podstawowe klawisze:

- Strzałki góra/dół - zmiana zaznaczenia
- `Enter` - wejście do pozycji lub akceptacja pola
- `Esc` - wyjście z bieżącego okna (w polu wpisu: anulowanie zmiany)
- cyfry i `Backspace` - wpisywanie wartości w polu wpisu na dole ekranu

## 4. Moduł Budzik

### Co pokazuje lista

Każdy wiersz listy budzików zawiera:

- godzinę budzika (`HH:MM`),
- w nawiasie czas pozostały do najbliższego monitu,
- nazwę budzika (pole `Sprawa`).

Pod budzikami są pozycje `+++ Dodaj nowy budzik +++` i `Wyjdz`.

Odliczanie na liście odświeża się na żywo.

### Co można zrobić

W module `Budzik` można:

- dodać nowy budzik,
- edytować istniejący budzik,
- usunąć budzik,
- obserwować ile czasu zostało do alarmu.

### Formularz budzika

Formularz ma trzy pola:

| Pole | Znaczenie |
|---|---|
| `Sprawa` | nazwa budzika |
| `Godzina` | godzina i minuta budzika |
| `Co ile` / `wyprzedz` | od ilu minut przed godziną budzika zaczynają się monity (`Wyprzedzenie`, min. 1) i co ile minut się powtarzają (`Co ile`) |

Aby zmienić pole, ustaw na nim kursor i naciśnij `Enter`. Na dole ekranu pojawi się pole wpisu:
wpisz wartość, `Enter` zatwierdza, `Esc` anuluje. Pierwszy wpisany znak zastępuje starą wartość;
żeby ją poprawić, zacznij od `Backspace`. `Godzina` pyta kolejno o godzinę i minutę,
a `Co ile` - o odstęp monitów i o wyprzedzenie.

### Dodawanie budzika

1. Wejdź w `Budzik`.
2. Wybierz `+++ Dodaj nowy budzik +++`.
3. Ustaw `Sprawa`, `Godzina` oraz `Co ile` / `wyprzedz`.
4. Wybierz `>>> Wpisz do agendy <<<`.
5. Na liście obserwuj odliczanie do pierwszego monitu.

Budzik jest zapisywany w pliku zadań `~/.stud_sys_zadania.json` (albo w pliku
podanym w `--zadania`) i wraca po ponownym uruchomieniu programu. Budziki ze
starego pliku `~/.stud_sys_budz.dat` są przy pierwszym starcie przenoszone do
pliku zadań (opis: [zadania_json.md](zadania_json.md)).

### Edycja i usuwanie

Wybierz budzik na liście i naciśnij `Enter`. Formularz ma wtedy pozycje
`>>> Zatwierdz zmiany <<<`, `>>> Usun budzik <<<` i `Wyjdz (bez zmian)`.

### Alarm

Gdy zaczyna się okno wyprzedzenia, pojawia się okno `BUDZIK` z nazwą budzika, godziną
i czasem do następnego monitu. `Enter` wyłącza sygnał, `Esc` zamyka monit.

### Co oznacza czas pozostały

Pole czasu pozostałego pokazuje, ile czasu zostało do najbliższego uruchomienia danego rekordu.

Format:

- `MM:SS` dla krótszych czasów,
- `HH:MM:SS` dla dłuższych czasów.

## 5. Raport Stan systemu

Ekran `-- Stan systemu --` pokazuje na żywo wszystkie zadania w agendzie schedulera RT.
W nagłówku jest liczba aktywnych zadań, długość kolejki i liczba alarmów, a w tabeli:

| Kolumna | Znaczenie |
|---|---|
| `USLUGA` | nazwa usługi (np. `Sprawdz.otoczenia`, `Budzik`, `Czujnik Sim`) |
| `STAN` | stan zadania, np. `CZEKA` |
| `NAST.` | sekundy do następnego wywołania |
| `CYKL` | okres wywołań w sekundach |
| `PRIOR` | priorytet |
| `WARTOSC` | ostatni pomiar zadania (np. czujnika) |
| `ALARM` | stan alarmu pomiaru |

Pod tabelą są szczegóły zaznaczonego zadania. Klawisze: Góra/Dół - wybór zadania,
`PgUp/PgDn` - strona, `R` - odświeżenie, `Esc` - powrót na pulpit.

Najlepiej wejść tu po dodaniu budzika: rekord `Budzik` pokazuje, że wpis trafił do schedulera.

## 6. Demo IoT

`Demo IoT: czujnik symulowany` dodaje do agendy zadanie `Czujnik Sim` (symulowany pomiar co sekundę)
i od razu otwiera `Stan systemu`, gdzie w kolumnie `WARTOSC` widać zmieniający się pomiar.

## 6a. Zadania z pliku JSON

Budziki i symulowane czujniki można przygotować wcześniej w pliku
`~/.stud_sys_zadania.json` (albo uruchomić `./stud_sys --zadania plik.json`).
System wstawia je do agendy przy starcie, a wynik (ile dodano, błędy z
miejscem w pliku) pokazuje w dzienniku zdarzeń - klawisz `Z` na pulpicie.
Gotowy plik: `examples/zadania.json`, opis pól: `docs/zadania_json.md`.

## 7. Przykładowy scenariusz prezentacji

Najprostszy pokaz (ok. 3 min):

1. Uruchom program.
2. Wejdź w `Budzik` i wybierz `+++ Dodaj nowy budzik +++`.
3. Ustaw: `Sprawa` = `Demo`, `Godzina` = bieżąca godzina i minuta **+3 min**, `Co ile` = `1`, `Wyprzedzenie` = `1`.
4. Wybierz `>>> Wpisz do agendy <<<` - na liście widać odliczanie do pierwszego monitu (ok. 1-2 min).
5. `Esc` na pulpit i otwórz `Stan systemu` (klawisz `3`).
6. Pokaż rekord `Budzik`: `NAST.` (sekundy do wywołania) i `CYKL`.
7. `Esc` i wróć do `Budzik`.
8. Poczekaj na okno alarmu.

Budzik nie może zadzwonić "za 10 sekund": czas ustawia się z dokładnością do minuty, a monity zaczynają się
na początku okna wyprzedzenia (min. 1 min przed godziną budzika).

## 8. Jak interpretować system podczas demo

Warto tłumaczyć system w trzech punktach:

1. `Budzik` jest zadaniem czasowym.
2. Scheduler RT przechowuje je w agendzie i odlicza czas do uruchomienia.
3. `Stan systemu` pokazuje wewnętrzny stan tego mechanizmu.

## 9. Typowe problemy

### Lista budzików odświeża się

Lista odświeża countdown na żywo. System został ograniczony do odświeżania przy zmianie sekundy lub zmiany zaznaczenia, ale przy pracy terminalowej może być nadal widoczne lekkie przepisywanie tekstu.

### Nie mogę wyjść z okna

Użyj `Esc`.

### Nie widzę innych modułów

To jest zamierzone. Program działa w trybie prezentacyjnym: pulpit pokazuje przyciski `Budzik`, `Demo IoT` i `Stan systemu`, a pozostałe moduły (np. `MQTT Publisher`) zostają w kodzie.

### Alarm pojawił się od razu po zapisaniu budzika

Godzina budzika minus wyprzedzenie wypadła w bieżącej minucie lub wcześniej, więc monit startuje natychmiast. Ustaw godzinę co najmniej 2-3 minuty do przodu.

## 10. Dla kogo jest ten system

System jest przeznaczony do:

- prezentacji prostego schedulera RT,
- pokazu formularzy tekstowych,
- demonstracji zadania czasowego na żywo,
- testów terminalowego interfejsu `ncurses`.
