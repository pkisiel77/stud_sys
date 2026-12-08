"""Linia wpisu silnika formularzy (czytaj_we, czytaj_has) w pseudoterminalu.

usage: ui_czytaj.py <czytaj_probe> [--pokaz]

Testy charakteryzujace przed refaktoringiem (issue #88): kazdy przypadek
uruchamia czytaj_probe z tekstem poczatkowym, wysyla klawisze i porownuje
pole na ekranie (wiersz 3) oraz wynik (wiersz 6: zwrot, tekst, x_akt,
y_akt, x_kursor, HELP) z zapisanym zachowaniem. --pokaz wypisuje faktyczne
wyniki zamiast sprawdzania.

Utrwalone jest obecne zachowanie, takze bledy ekranu w czytaj_we (Home,
Prawo, Del, zmiana cyfry: tekst w buforze poprawny, ale znak rysowany na
starej pozycji) - oznaczone komentarzami; poprawki osobno, po refaktoringu.
"""
import os
import shutil
import sys
import tempfile
import time

from ui_smoke import Program, fail

KLAWISZE = {"ENT": b"\r", "ESC": b"\x1b", "BS": b"\x7f", "LEFT": b"\x1b[D", "RIGHT": b"\x1b[C",
            "UP": b"\x1b[A", "DOWN": b"\x1b[B", "HOME": b"\x1bOH", "END": b"\x1bOF",
            "DEL": b"\x1b[3~", "INS": b"\x1b[2~"}

# (nazwa, argumenty probe, klawisze, pole w wierszu 3, wiersz 6)
PRZYPADKI = [
    # --- czytaj_we: echo tekstu, monit "M>" ---
    ('we wpis', ['we', '', '0', '10'], ['a', 'b', 'c', 'ENT'],
     '   M>abc', 'R=3 T=[abc] X=8 Y=3 K=-1 H=0'),
    ('we Ent bez zmian', ['we', 'abc', '0', '10'], ['ENT'],
     '   M>abc', 'R=-1 T=[abc] X=8 Y=3 K=-1 H=0'),
    # ekran: lz0=0 + korekta HELP==0 cofa kursor o strlen-1, a lz=0
    ('we Esc', ['we', 'abc', '0', '10'], ['x', 'ESC'],
     '   M>abcxabc', 'R=-2 T=[~] X=9 Y=3 K=-1 H=0'),
    # ekran: Home przesuwa tylko kursor, znak rysowany na starej pozycji (x_cursor=m_wherex())
    ('we wstaw na poczatku', ['we', 'abc', '0', '10'], ['HOME', 'X', 'ENT'],
     '   M>abcXabc', 'R=4 T=[Xabc] X=9 Y=3 K=-1 H=0'),
    ('we lewo+wstaw', ['we', 'abc', '3', '10'], ['LEFT', 'X', 'ENT'],
     '   M>Xabc', 'R=4 T=[Xabc] X=6 Y=3 K=-1 H=0'),
    ('we BS', ['we', 'abcd', '4', '10'], ['END', 'BS', 'BS', 'ENT'],
     '   M>abcd', 'R=2 T=[ab] X=9 Y=3 K=-1 H=0'),
    # ekran: jak wyzej, Del przepisuje ogon od starej pozycji
    ('we Del', ['we', 'abcd', '0', '10'], ['HOME', 'DEL', 'ENT'],
     '   M>abcdbcd', 'R=3 T=[bcd] X=12 Y=3 K=-1 H=0'),
    ('we End+dopisz', ['we', 'ab', '0', '10'], ['END', 'Z', 'ENT'],
     '   M>abZ', 'R=3 T=[abZ] X=8 Y=3 K=-1 H=0'),
    # ekran: jak wyzej
    ('we prawo', ['we', 'abcd', '0', '10'], ['HOME', 'RIGHT', 'RIGHT', 'X', 'ENT'],
     '   M>abcdXcd', 'R=5 T=[abXcd] X=10 Y=3 K=-1 H=0'),
    ('we limit', ['we', '', '0', '4'], ['1', '2', '3', '4', '5', '6', 'ENT'],
     '   M>1234', 'R=4 T=[1234] X=9 Y=3 K=-1 H=0'),
    # ekran: jak wyzej
    ('we nadpisywanie', ['we', 'abcd', '0', '10'], ['INS', 'HOME', 'X', 'Y', 'ENT'],
     '   M>abcdXY', 'R=4 T=[XYcd] X=11 Y=3 K=-1 H=0'),
    # ekran: jak wyzej
    ('we nadpisywanie INSERT=1', ['we', 'abcd', '0', '10', '0', '0', '1'], ['HOME', 'X', 'ENT'],
     '   M>abcdX', 'R=4 T=[Xbcd] X=10 Y=3 K=-1 H=0'),
    # wstawianie do pelnego pola: bip, znak odrzucony, start=0 -> -1
    ('we pelne pole wstaw', ['we', 'abcd', '0', '4'], ['HOME', 'X', 'ENT'],
     '   M>abcd', 'R=-1 T=[abcd] X=9 Y=3 K=-1 H=0'),
    # HELP=1: zmiana cyfry konczy wpis z HELP=2; ekran: cyfra na starej pozycji
    ('we gora cyfra HELP=1', ['we', '15', '0', '10', '0', '1', '-1'], ['HOME', 'UP'],
     '   M>152', 'R=2 T=[25] X=7 Y=3 K=8 H=2'),
    # ekran: jak wyzej
    ('we dol cyfra HELP=0', ['we', '15', '0', '10', '0', '0', '-1'], ['HOME', 'DOWN', 'DOWN', 'ENT'],
     '   M>1509', 'R=2 T=[95] X=9 Y=3 K=-1 H=0'),
    ('we gora EDIT=1', ['we', 'abc', '0', '10', '1', '0', '-1'], ['UP'],
     '   M>abc', 'R=3 T=[abc] X=8 Y=2 K=8 H=0'),
    ('we dol EDIT=1', ['we', 'abc', '0', '10', '1', '0', '-1'], ['DOWN'],
     '   M>abc', 'R=3 T=[abc] X=8 Y=4 K=8 H=0'),
    ('we Esc EDIT=1', ['we', 'abc', '0', '10', '1', '0', '-1'], ['ESC'],
     '   M>abc', 'R=-2 T=[abc] X=8 Y=3 K=-1 H=0'),
    ('we BS na poczatku', ['we', 'a', '0', '10'], ['HOME', 'BS', 'ENT'],
     '   M>a', 'R=0 T=[] X=6 Y=3 K=-1 H=0'),
    # --- czytaj_has: echo '*', bez monitu i tekstu poczatkowego ---
    ('has wpis', ['has', '', '0', '10'], ['s', 't', 'ENT'],
     'M>   **', 'R=2 T=[st] X=7 Y=3 K=-1 H=0'),
    ('has Ent bez zmian', ['has', '', '0', '10'], ['ENT'],
     'M>', 'R=-1 T=[] X=5 Y=3 K=-1 H=0'),
    ('has Esc', ['has', 'abc', '0', '10'], ['x', 'ESC'],
     'M>   ****', 'R=-2 T=[~] X=6 Y=3 K=-1 H=0'),
    ('has BS', ['has', '', '0', '10'], ['a', 'b', 'c', 'BS', 'ENT'],
     'M>   **', 'R=2 T=[ab] X=7 Y=3 K=-1 H=0'),
    ('has wstaw', ['has', '', '0', '10'], ['a', 'b', 'HOME', 'X', 'ENT'],
     'M>   ***', 'R=3 T=[Xab] X=6 Y=3 K=-1 H=0'),
    ('has Del', ['has', '', '0', '10'], ['a', 'b', 'c', 'HOME', 'DEL', 'ENT'],
     'M>   **', 'R=2 T=[bc] X=5 Y=3 K=-1 H=0'),
    ('has End', ['has', 'abc', '0', '10'], ['END', 'd', 'ENT'],
     'M>   ****', 'R=4 T=[abcd] X=9 Y=3 K=-1 H=0'),
    ('has limit', ['has', '', '0', '3'], ['1', '2', '3', '4', '5', 'ENT'],
     'M>   ***', 'R=3 T=[123] X=8 Y=3 K=-1 H=0'),
    ('has nadpisywanie', ['has', '', '0', '10'], ['a', 'b', 'INS', 'HOME', 'X', 'ENT'],
     'M>   **', 'R=2 T=[Xb] X=6 Y=3 K=-1 H=0'),
    ('has gora HELP=1', ['has', '15', '0', '10', '0', '1', '-1'], ['UP'],
     'M>   *', 'R=2 T=[25] X=5 Y=3 K=5 H=2'),
    ('has gora EDIT=1', ['has', '15', '0', '10', '1', '0', '-1'], ['UP', 'ENT'],
     'M>   *', 'R=2 T=[25] X=5 Y=3 K=-1 H=0'),
]


def wiersz(prog, y):
    return prog.screen.display[y].rstrip()


def uruchom(binary, args, klawisze):
    home = tempfile.mkdtemp(prefix="stud_sys_czytaj_")
    prog = Program(binary, home, args)
    try:
        prog.wait_for("WPIS")
        prog.pump(0.3)
        for k in klawisze:
            os.write(prog.fd, KLAWISZE.get(k, k.encode()))
            prog.pump(0.15)
        end = time.time() + 5.0
        while "KONIEC" not in prog.text() and time.time() < end:
            prog.pump(0.1)
        if "KONIEC" not in prog.text():
            fail(f"{args} {klawisze}: czytaj_* nie wrocilo", prog)
        wynik = (wiersz(prog, 3), wiersz(prog, 6))
        prog.type("q")
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"{args}: zly kod wyjscia {status!r}", prog)
        return wynik
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)


def main():
    binary = os.path.abspath(sys.argv[1])
    pokaz = "--pokaz" in sys.argv[2:]
    zle = 0
    for nazwa, args, klawisze, pole, rezultat in PRZYPADKI:
        faktyczne = uruchom(binary, args, klawisze)
        if pokaz:
            print(f"    ({nazwa!r}, {args!r}, {klawisze!r},\n     {faktyczne[0]!r}, {faktyczne[1]!r}),")
        elif faktyczne != (pole, rezultat):
            print(f"FAIL {nazwa}: {faktyczne!r}, oczekiwane {(pole, rezultat)!r}")
            zle += 1
    if zle:
        sys.exit(1)
    print(f"ui czytaj: OK ({len(PRZYPADKI)} przypadkow)")


if __name__ == "__main__":
    main()
