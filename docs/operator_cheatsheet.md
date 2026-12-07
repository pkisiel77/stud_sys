# Operator Cheatsheet

## Cel

To jest skrócona ściąga do obsługi systemu podczas pokazu lub testu.

## Logowanie

Na starcie ekran logowania. Operator `student` jest podpowiedziany - wpisz hasło
`st` i `Enter`. Administrator: `Tab`, `admin`, `Enter`, hasło `admin`.
3 nieudane próby kończą pracę systemu. `W` na pulpicie wylogowuje.

## Pulpit (ekran startowy)

Wygląd w stylu Turbo Vision. Kafelki: `BUDZIKI`, `HARMONOGRAM RT`,
`CZUJNIK IoT`, `SYSTEM` (na żywo). Menu: `F10` albo `Alt+S`/`A`/`W`/`P`
(System, Aplikacje, Widok, Pomoc), `F1` - klawisze. Skróty: `N` budzik,
`S` czujnik, `Z` zdarzenia, `H` dziennik RT, `W` wyloguj. Czerwony panel `APLIKACJE`:

- `1 Budzik`
- `2 Demo IoT`
- `3 Stan systemu`
- `4 O systemie`, `5 MQTT` - tylko administrator (`admin` / `admin`)

Status line na dole podpowiada klawisze (klawisz na czerwono).

Strzałki / `Tab` - wybór, `Enter` - otwarcie, `1`-`3` - skrót,
`N` - nowy budzik, `J` - nowe zadanie (builder JSON), `S` - czujnik wł./wył., `R` - przerysowanie, `Z` - zdarzenia,
`H` - dziennik harmonogramu RT, `W` - wylogowanie,
`Esc` - zakończenie pracy (potwierdzenie `Tak`/`Nie`).
Okna: `F6` / `Shift+F6` - następne / poprzednie, `Alt+1`..`5` - okno o numerze,
`Alt+F3` - zamknięcie kafelka, `Enter` na kafelku - jego akcja.

## Klawisze

- Strzałka góra/dół - przesunięcie zaznaczenia
- `Enter` - otwarcie pozycji / zatwierdzenie pola
- `Esc` - wyjście z okna / anulowanie wpisu
- cyfry, `Backspace` - pole wpisu na dole ekranu (pierwsza cyfra zastępuje starą wartość)
- w Stanie systemu: `PgUp/PgDn` strona, `R` odświeżenie

## Demo 3 min

1. `Enter` na `Budzik`
2. wybierz `+++ Dodaj nowy budzik +++`
3. ustaw budzik A (wartości niżej)
4. `>>> Wpisz do agendy <<<`
5. pokaż odliczanie na liście
6. `Esc`
7. `Enter` na `-- Stan systemu --`
8. pokaż rekord `Budzik` (`NAST.`, `CYKL`)
9. `Esc`
10. wróć do `Budzik`
11. poczekaj na okno alarmu (ok. 1-2 min od zapisu)

## Demo 5 min

1. dodaj budzik A i budzik B
2. pokaż dwa wpisy na liście z różnym odliczaniem
3. `Esc`, `Enter` na `Demo IoT: czujnik symulowany`
4. pokaż `Czujnik Sim` i zmieniającą się `WARTOSC` obok rekordu `Budzik`
5. `Esc`, wróć do `Budzik`
6. pokaż alarm budzika A
7. pokaż, że budzik B nadal czeka

## Gotowe wartości

Godzinę liczysz od bieżącej (`T` = teraz, z dokładnością do minuty).

### Budzik A

- `Sprawa`: `Demo A`
- `Godzina`: `T + 3 min`
- `Co ile`: `1`, `Wyprzedzenie`: `1`

### Budzik B

- `Sprawa`: `Demo B`
- `Godzina`: `T + 6 min`
- `Co ile`: `1`, `Wyprzedzenie`: `1`

Monity zaczynają się `Wyprzedzenie` minut przed Godziną. Godzina ustawiona zbyt blisko (np. `T + 1`) daje alarm od razu po zapisie.

## Co powiedzieć

- `Budzik` jest zadaniem czasowym.
- System przechowuje je w agendzie RT.
- `Stan systemu` pokazuje wewnętrzny stan schedulera.
- Countdown na liście pokazuje czas do najbliższego monitu.

## Gdy coś pójdzie nie tak

- brak wyjścia z okna: `Esc`
- powrót: `Esc` aż do pulpitu
- chcesz tylko pokazać scheduler: wejdź w `-- Stan systemu --`
