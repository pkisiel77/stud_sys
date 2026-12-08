"""mscanf() i bscanf() silnika formularzy w pseudoterminalu.

usage: ui_scanf.py <scanf_probe> [PL|EN] [--pokaz]

Testy przed refaktoringiem (issue #88): kazdy przypadek uruchamia
scanf_probe z formatem (i tekstem poczatkowym bscanf), wysyla klawisze
i porownuje niepuste wiersze ekranu (monit, pole, komunikaty, wynik
w wierszu 20) z zapisanym zachowaniem. --pokaz wypisuje faktyczne wyniki
zamiast sprawdzania.

Utrwalone jest obecne zachowanie, takze bledy (oznaczone "BLAD:") -
poprawki osobno, przed wspolnym rdzeniem mscanf/bscanf.
"""
import os
import re
import shutil
import sys
import tempfile
import time

from ui_smoke import Program, fail
from ui_czytaj import KLAWISZE

# locale z kropka dziesietna: atof() w silniku zalezy od LC_NUMERIC
os.environ["LC_ALL"] = "C.UTF-8" if sys.platform.startswith("linux") else "en_US.UTF-8"

# (nazwa, argumenty probe, klawisze, niepuste wiersze ekranu "y:tekst")
PRZYPADKI = [
    # --- mscanf: tekst zawsze od pustego ---
    ('m d', ['m', '%d'], ['1', '2', 'ENT'],
     ['2:12', '20:R=1 d=12']),
    ('m d s', ['m', '%d%s'], ['5', ' ', 'a', 'b', 'ENT'],
     ['2:5 ab', '20:R=2 d=5 s=[ab]']),
    # %s bierze caly tekst (ze spacjami)
    ('m s ze spacjami', ['m', '%s'], ['A', 'l', 'a', ' ', 'm', 'a', 'ENT'],
     ['2:Ala ma', '20:R=1 s=[Ala ma]']),
    ('m monit', ['m', 'Ile? %d'], ['3', 'ENT'],
     ['2:Ile? 3', '20:R=1 d=3']),
    ('m monit nowa linia', ['m', '\nIle? %d'], ['3', 'ENT'],
     ['3:Ile? 3', '20:R=1 d=3']),
    ('m f g e', ['m', '%f%g%e'], ['1', '.', '5', ' ', '3', 'e', '2', ' ', '4', 'ENT'],
     ['2:1.5 3e2 4', '20:R=3 f=1.5 f=300 e=4']),
    # bez #: pusty tekst = wartosci bez zmian, zwrot 0
    ('m pusty = domyslne', ['m', '%d%f'], ['ENT'],
     ['20:R=0 d=7 f=1.5']),
    ('m za malo danych', ['m', '%d%d'], ['5', 'ENT'],
     ['2:5', '20:R=1 d=5 d=7']),
    ('m # pusty i ponownie', ['m', '#%d'], ['ENT', '4', 'ENT'],
     ['2:4', '20:R=1 d=4']),
    # BLAD: przy ponownym pytaniu l_danych nie jest zerowane (R=3), stary tekst zostaje na ekranie
    ('m # za malo danych', ['m', '#%d%d'], ['1', 'ENT', '1', ' ', '2', 'ENT'],
     ['2:11 2', '20:R=3 d=1 d=2']),
    ('m #* prefiks', ['m', '#*%d'], ['6', 'ENT'],
     ['2:6', '20:R=1 d=6']),
    ('m + nowa linia po', ['m', '+A %d'], ['2', 'ENT'],
     ['2:A 2', '20:R=1 d=2']),
    # BLAD: pole ponownego pytania od konca komunikatu (czytaj_we z pustym monitem bierze x_pocz = m_wherex())
    ('m zla dana BLAD=1', ['m', '%d', '', '1'], ['x', 'ENT', '8', 'ENT'],
     ['2:x', '3:Bledna dana (x) typu d', '4:                      8', '20:R=1 d=8']),
    # BLAD: jak wyzej - tekst przesuniety o kolumne, na ekranie zostaje "x"
    ('m zla dana BLAD=0', ['m', '%d', '', '0'], ['x', 'ENT', 'BS', '9', 'ENT'],
     ['2:x9', '20:R=1 d=9']),
    ('m zla dana f BLAD=1', ['m', '%f', '', '1'], ['q', 'ENT', '2', 'ENT'],
     ['2:q', '3:Bledna dana (q) typu f', '4:                      2', '20:R=1 f=2']),
    # BLAD: %e - komunikat w ostatnim wierszu, x_akt nie wraca, pole przy prawej krawedzi
    ('m zla dana e BLAD=1', ['m', '%e', '', '1'], ['q', 'ENT', '2', 'ENT'],
     ['2:q', '3:                                                           2', '20:R=1 e=2', '35:Bledna dana (q) typu e']),
    ('m Esc', ['m', 'Ile? %d'], ['1', 'ESC'],
     ['2:Ile? 1', '20:R=-1 d=7']),
    # --- bscanf: tekst poczatkowy od wywolujacego, monit w attrtx ---
    ('b Ent bez zmian', ['b', '%d', '12'], ['ENT'],
     ['2:12', '20:R=1 d=12 T=[12]']),
    ('b monit wpis', ['b', 'Ile: %d', '12'], ['5', 'ENT'],
     ['2:Ile: 152', '20:R=1 d=152 T=[152]']),
    ('b liczba z prawej', ['b', '%d', '  15'], ['9', 'ENT'],
     ['2:  915', '20:R=1 d=915 T=[  915]']),
    ('b c', ['b', '%c', 'x'], ['ENT'],
     ['2:x', '20:R=1 c=x T=[x]']),
    ('b s', ['b', '%s', 'abc'], ['END', 'd', 'ENT'],
     ['2:abcd', '20:R=1 s=[abcd] T=[abcd]']),
    # BLAD: podwojne szukaj_konca() - czytana tylko pierwsza wartosc, tekst wywolujacego uciety
    ('b d f', ['b', '%d%f', '1 2.5'], ['ENT'],
     ['2:1 2.5', '20:R=1 d=1 f=1.5 T=[1]']),
    # pusty tekst bez #: Ent nic nie daje (inaczej niz mscanf), pytanie dalej
    ('b pusty def', ['b', '%d', ''], ['ENT', '5', 'ENT'],
     ['2:5', '20:R=1 d=5 T=[5]']),
    ('b # pusty i ponownie', ['b', '#%d', ''], ['ENT', '4', 'ENT'],
     ['2:4', '20:R=1 d=4 T=[4]']),
    ('b * prefiks', ['b', '*%d', '3'], ['ENT'],
     ['2:3', '20:R=1 d=3 T=[3]']),
    ('b zla dana BLAD=1', ['b', '%d', 'x', '1'], ['ENT', 'BS', '7', 'ENT'],
     ['2:x', '4:7', '20:R=1 d=7 T=[7]', '35:Bledna dana (x) typu d']),
    # BLAD: jak w mscanf - na ekranie zostaje "x"
    ('b zla dana BLAD=0', ['b', '%d', 'x', '0'], ['ENT', 'BS', '7', 'ENT'],
     ['2:x7', '20:R=1 d=7 T=[7]']),
    # Esc: zwrot -1 (czytaj_we: -2), tekst wyczyszczony
    ('b Esc', ['b', '%d', '12'], ['ESC'],
     ['2:12', '20:R=-1 d=7 T=[]']),
]


def po_angielsku(wiersz):
    """Oczekiwania sa po polsku; komunikat L_WEWY_BAD_DATA w buildzie EN."""
    return re.sub(r"Bledna dana \((.*)\) typu (.)", r"Bad data (\1) of type \2", wiersz)


def ekran(prog):
    return [f"{y}:{line.rstrip()}" for y, line in enumerate(prog.screen.display)
            if y > 0 and line.strip()]


def uruchom(binary, args, klawisze):
    home = tempfile.mkdtemp(prefix="stud_sys_scanf_")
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
            fail(f"{args} {klawisze}: scanf nie wrocilo", prog)
        wynik = ekran(prog)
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
    en = "EN" in (a.upper() for a in sys.argv[2:])
    zle = 0
    for nazwa, args, klawisze, oczekiwane in PRZYPADKI:
        faktyczne = uruchom(binary, args, klawisze)
        if pokaz:
            print(f"    ({nazwa!r}, {args!r}, {klawisze!r},\n     {faktyczne!r}),")
            continue
        if en:
            oczekiwane = [po_angielsku(w) for w in oczekiwane]
        if faktyczne != oczekiwane:
            print(f"FAIL {nazwa}: {faktyczne!r}, oczekiwane {oczekiwane!r}")
            zle += 1
    if zle:
        sys.exit(1)
    print(f"ui scanf: OK ({len(PRZYPADKI)} przypadkow)")


if __name__ == "__main__":
    main()
