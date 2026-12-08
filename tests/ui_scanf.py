"""mscanf() i bscanf() silnika formularzy w pseudoterminalu.

usage: ui_scanf.py <scanf_probe> [PL|EN] [--pokaz]

Testy przed refaktoringiem (issue #88): kazdy przypadek uruchamia
scanf_probe z formatem (i tekstem poczatkowym bscanf), wysyla klawisze
i porownuje niepuste wiersze ekranu (monit, pole, komunikaty, wynik
w wierszu 20) z zapisanym zachowaniem. --pokaz wypisuje faktyczne wyniki
zamiast sprawdzania.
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
    # #: ponowne pytanie od nowa - l_danych zerowane, stary wpis czyszczony (#131)
    ('m # za malo danych', ['m', '#%d%d'], ['1', 'ENT', '1', ' ', '2', 'ENT'],
     ['2:1 2', '20:R=2 d=1 d=2']),
    ('m #* prefiks', ['m', '#*%d'], ['6', 'ENT'],
     ['2:6', '20:R=1 d=6']),
    ('m + nowa linia po', ['m', '+A %d'], ['2', 'ENT'],
     ['2:A 2', '20:R=1 d=2']),
    # BLAD=1: komunikat pod polem, ponowne pytanie od x_akt0 (#131)
    ('m zla dana BLAD=1', ['m', '%d', '', '1'], ['x', 'ENT', '8', 'ENT'],
     ['2:x', '3:Bledna dana (x) typu d', '4:8', '20:R=1 d=8']),
    # BLAD=0: bip, wpis dalej w tym samym polu
    ('m zla dana BLAD=0', ['m', '%d', '', '0'], ['x', 'ENT', 'BS', '9', 'ENT'],
     ['2:9', '20:R=1 d=9']),
    ('m zla dana f BLAD=1', ['m', '%f', '', '1'], ['q', 'ENT', '2', 'ENT'],
     ['2:q', '3:Bledna dana (q) typu f', '4:2', '20:R=1 f=2']),
    # %e jak %d/%f: komunikat pod polem (#131)
    ('m zla dana e BLAD=1', ['m', '%e', '', '1'], ['q', 'ENT', '2', 'ENT'],
     ['2:q', '3:Bledna dana (q) typu e', '4:2', '20:R=1 e=2']),
    ('m Esc', ['m', 'Ile? %d'], ['1', 'ESC'],
     ['2:Ile? 1', '20:R=-1 d=7']),
    ('m # krotszy drugi wpis', ['m', '#%d%d'], ['1', '2', '3', 'ENT', '4', ' ', '5', 'ENT'],
     ['2:4 5', '20:R=2 d=4 d=5']),
    # bez % w formacie: komunikat, klawisz, zwrot 0 (dawniej NULL, #131)
    ('m bez specyfikacji', ['m', 'Tekst'], ['x'],
     ['3:mscanf(Tekst)', '4:Brak specyfikacji formatu <Ent>', '20:R=0']),
    # %c - pierwszy znak slowa (mscanf i bscanf)
    ('m c', ['m', '%c%d'], ['z', ' ', '4', 'ENT'],
     ['2:z 4', '20:R=2 c=z d=4']),
    # nieznana specyfikacja: komunikat, klawisz (q - koniec, zwrot 0)
    ('m zla specyfikacja', ['m', '%x'], ['1', 'ENT', 'q'],
     ['2:1', '20:R=0 s=[]', '35:Bledna specyfikacja x formatu. Koniec ?? <q>']),
    # po poprawie (BLAD=0) ponowne pytanie # znow z monitem
    ('m BLAD=0 potem #', ['m', '#Ile %d%d', '', '0'], ['x', 'ENT', 'BS', '5', 'ENT', '5', ' ', '6', 'ENT'],
     ['2:Ile 5 6', '20:R=2 d=5 d=6']),
    # pole do prawej krawedzi okna (x_maxOkna=59)
    ('m dlugie pole', ['m', 'A %s'], list('x' * 70) + ['ENT'],
     ['2:A xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx', '20:R=1 s=[xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx]']),
    # --- bscanf: tekst poczatkowy od wywolujacego, monit w attrtx ---
    ('b Ent bez zmian', ['b', '%d', '12'], ['ENT'],
     ['2:12', '20:R=1 d=12 T=[12]']),
    # kursor na poczatku tresci (#143: bylo za pierwszym znakiem - 152)
    ('b monit wpis', ['b', 'Ile: %d', '12'], ['5', 'ENT'],
     ['2:Ile: 512', '20:R=1 d=512 T=[512]']),
    ('b liczba z prawej', ['b', '%d', '  15'], ['9', 'ENT'],
     ['2:  915', '20:R=1 d=915 T=[  915]']),
    ('b c', ['b', '%c', 'x'], ['ENT'],
     ['2:x', '20:R=1 c=x T=[x]']),
    ('b s', ['b', '%s', 'abc'], ['END', 'd', 'ENT'],
     ['2:abcd', '20:R=1 s=[abcd] T=[abcd]']),
    # kilka wartosci; tekst wywolujacego caly (#131: podwojne szukaj_konca)
    ('b d f', ['b', '%d%f', '1 2.5'], ['ENT'],
     ['2:1 2.5', '20:R=2 d=1 f=2.5 T=[1 2.5]']),
    # pusty tekst bez #: Ent nic nie daje (inaczej niz mscanf), pytanie dalej
    ('b pusty def', ['b', '%d', ''], ['ENT', '5', 'ENT'],
     ['2:5', '20:R=1 d=5 T=[5]']),
    ('b # pusty i ponownie', ['b', '#%d', ''], ['ENT', '4', 'ENT'],
     ['2:4', '20:R=1 d=4 T=[4]']),
    ('b * prefiks', ['b', '*%d', '3'], ['ENT'],
     ['2:3', '20:R=1 d=3 T=[3]']),
    ('b zla dana BLAD=1', ['b', '%d', 'x', '1'], ['ENT', 'BS', '7', 'ENT'],
     ['2:x', '4:7', '20:R=1 d=7 T=[7]', '35:Bledna dana (x) typu d']),
    ('b zla dana BLAD=0', ['b', '%d', 'x', '0'], ['ENT', 'BS', '7', 'ENT'],
     ['2:7', '20:R=1 d=7 T=[7]']),
    # Esc: zwrot -1 (czytaj_we: -2), tekst wyczyszczony
    ('b Esc', ['b', '%d', '12'], ['ESC'],
     ['2:12', '20:R=-1 d=7 T=[]']),
    ('b d f e', ['b', '%d%f%e', '3 1.25 4e1'], ['ENT'],
     ['2:3 1.25 4e1', '20:R=3 d=3 f=1.25 e=40 T=[3 1.25 4e1]']),
    ('b bez specyfikacji', ['b', 'Tekst', 'abc'], ['x'],
     ['3:bscanf(Tekst)', '4:Brak specyfikacji formatu <Ent>', '20:R=0 T=[abc]']),
    # bscanf: komunikat o blednej danej zawsze w ostatnim wierszu
    ('b zla dana f BLAD=1', ['b', '%f', 'q', '1'], ['ENT', 'BS', '2', 'ENT'],
     ['2:q', '4:2', '20:R=1 f=2 T=[2]', '35:Bledna dana (q) typu f']),
    ('b zla dana e BLAD=1', ['b', '%e', 'q', '1'], ['ENT', 'BS', '2', 'ENT'],
     ['2:q', '4:2', '20:R=1 e=2 T=[2]', '35:Bledna dana (q) typu e']),
    ('b monit nowa linia', ['b', '\nIle: %d', '3'], ['ENT'],
     ['3:Ile: 3', '20:R=1 d=3 T=[3]']),
    ('b dlugie pole', ['b', 'A %s', ''], list('x' * 70) + ['ENT'],
     ['2:A xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx', '20:R=1 s=[xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx] T=[xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx']),
]


def po_angielsku(wiersz):
    """Oczekiwania sa po polsku; komunikat L_WEWY_BAD_DATA w buildzie EN."""
    wiersz = wiersz.replace("Brak specyfikacji formatu <Ent>", "No format specification <Ent>")
    wiersz = re.sub(r"Bledna specyfikacja (.) formatu\. Koniec \?\? <q>",
                    r"Bad format specification \1. Quit ?? <q>", wiersz)
    wiersz = re.sub(r"Bledna specyfikacja (.) formatu. Koniec \?\? <q>", r"Bad format specification \1. Quit ?? <q>", wiersz)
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
    zle += locale_z_przecinkiem(binary, pokaz)
    if zle:
        sys.exit(1)
    print(f"ui scanf: OK ({len(PRZYPADKI)} przypadkow)")


# locale z przecinkiem dziesietnym (#132): program ma czytac i pisac kropke
PRZYPADKI_PL = [
    (['m', '%f%g%e'], ['1', '.', '5', ' ', '3', 'e', '2', ' ', '4', 'ENT'],
     '20:R=3 f=1.5 f=300 e=4'),
    (['b', '%d%f', '1 2.5'], ['ENT'], '20:R=2 d=1 f=2.5 T=[1 2.5]'),
]


def locale_z_przecinkiem(binary, pokaz):
    import locale
    for nazwa in ("pl_PL.UTF-8", "pl_PL.utf8"):
        try:
            locale.setlocale(locale.LC_NUMERIC, nazwa)
        except locale.Error:
            continue
        locale.setlocale(locale.LC_NUMERIC, "C")
        break
    else:
        print("ui scanf: brak locale pl_PL - pomijam test LC_NUMERIC")
        return 0
    stare = os.environ["LC_ALL"]
    os.environ["LC_ALL"] = nazwa
    zle = 0
    try:
        for args, klawisze, oczekiwany in PRZYPADKI_PL:
            wynik = [w for w in uruchom(binary, args, klawisze) if w.startswith("20:")]
            if pokaz:
                print(f"    {nazwa} {args!r}: {wynik!r}")
            elif wynik != [oczekiwany]:
                print(f"FAIL {nazwa} {args!r}: {wynik!r}, oczekiwane {oczekiwany!r}")
                zle += 1
    finally:
        os.environ["LC_ALL"] = stare
    return zle


if __name__ == "__main__":
    main()
