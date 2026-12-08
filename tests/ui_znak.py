"""okno_tabl_znak() silnika formularzy (pole znakowe z/Z) w pseudoterminalu.

usage: ui_znak.py <znak_probe> [PL|EN] [--pokaz] [=fragment nazwy ...]

Testy przed refaktoringiem (issue #88): kazdy przypadek uruchamia
znak_probe z monitem, opcjami, tablica znakow i objasnieniami, wysyla
klawisze i porownuje niepuste wiersze ekranu (pole w wierszu 2, menu pod
nim, wynik w wierszu 20) z zapisanym zachowaniem. --pokaz wypisuje
faktyczne wyniki zamiast sprawdzania, =fragment wybiera przypadki.
"""
import os
import shutil
import sys
import tempfile
import time

from ui_smoke import Program, fail
from ui_czytaj import KLAWISZE

OBJ = ['0 zero', '1 jeden', '2 dwa', '3 trzy', '4 cztery']
# argumenty probe: wpis monit opcje tablica ind_min ind_max format_tabl index bez_potw objasn...
POLE = ['Kod [%s] ?? ', '0-4', '2', '0', '0', '-', '0']
TABL = ['Kody [%d-%d] ', '0-4', '0123', '0', '3', ' k[%d]=', '1']


def pole(wpis, bez='0', obj=OBJ, monit=None, opcje=None, znak=None):
    a = list(POLE)
    if monit is not None: a[0] = monit
    if opcje is not None: a[1] = opcje
    if znak is not None: a[2] = znak
    return [str(wpis), *a, bez, *obj]


def tabl(wpis, bez='0', obj=OBJ, index=None, format_tabl=None):
    a = list(TABL)
    if index is not None: a[6] = index
    if format_tabl is not None: a[5] = format_tabl
    return [str(wpis), *a, bez, *obj]


# (nazwa, argumenty probe, klawisze, niepuste wiersze ekranu "y:tekst")
PRZYPADKI = [
    # wpis 0: tylko wydruk pola (monit, znak, objasnienie, '??'), zwrot x konca
    ('z wpis 0 wydruk', pole(0), [],
     ['2:Kod [0-4]2 dwa    ??', '20:R=21 T=[2] I=0']),
    ('z wpis 2 wydruk', pole(2), [],
     ['2:Kod [0-4]2 dwa', '20:R=21 T=[2] I=0']),
    ('z wpis 1 Esc', pole(1), ['3', 'ESC'],
     ['2:Kod [0-4]3 trzy   ??', '20:R=-21 T=[2] I=0']),
    # wpis 1: znak, Enter, potwierdzenie t/n (#138: wczesniej Enter nie konczyl)
    ('z wpis 1 znak t', pole(1), ['3', 'ENT', 'EKRAN', 't'],
     ['>2:Kod [0-4]3 trzy  <t/n>?', '2:Kod [0-4]3 trzy   ??', '20:R=21 T=[3] I=0']),
    ('z wpis 1 znak n', pole(1), ['3', 'ENT', 'n', '4', 'ENT', 't'],
     ['2:Kod [0-4]4 cztery ??', '20:R=21 T=[4] I=0']),
    ('z wpis 1 bez potw', pole(1, bez='1'), ['3', 'ENT'],
     ['2:Kod [0-4]3 trzy   ??', '20:R=21 T=[3] I=0']),
    ('z wpis 1 bez zmiany', pole(1), ['ENT'],
     ['2:Kod [0-4]2 dwa    ??', '20:R=0 T=[2] I=0']),
    ('z wpis 1 zly znak', pole(1), ['9', '1', 'ENT', 't'],
     ['2:Kod [0-4]1 jeden  ??', '20:R=21 T=[1] I=0']),
    # zly klawisz i Enter: przyjmuje widoczny znak (bez zmiany = 0); wczesniej Enter nic nie dawal
    ('z zly znak Enter', pole(1), ['9', 'ENT'],
     ['2:Kod [0-4]2 dwa    ??', '20:R=0 T=[2] I=0']),
    ('z pusty znak Enter', pole(1, znak=''), ['ENT', '1', 'ENT', 't'],
     ['2:Kod [0-4]1 jeden  !?', '20:R=21 T=[1] I=0']),
    ('z wpis 1 gora', pole(1), ['UP', 'UP', 'ENT', 't'],
     ['2:Kod [0-4]4 cztery ??', '20:R=21 T=[4] I=0']),
    ('z wpis 1 gora zawija', pole(1, znak='4'), ['UP', 'ENT', 't'],
     ['2:Kod [0-4]0 zero   ??', '20:R=21 T=[0] I=0']),
    ('z wpis 1 dol', pole(1), ['DOWN', 'ENT', 't'],
     ['2:Kod [0-4]1 jeden  ??', '20:R=21 T=[1] I=0']),
    ('z wpis 1 dol zawija', pole(1, znak='0'), ['DOWN', 'ENT', 't'],
     ['2:Kod [0-4]4 cztery ??', '20:R=21 T=[4] I=0']),
    ('z znak spoza opcji', pole(1, znak='7'), ['ENT', '1', 'ENT', 't'],
     ['2:Kod [0-4]1 jeden  !?', '20:R=21 T=[1] I=0']),
    ('z # pytajnik', pole(1, monit='#Kod [%s] ?? '), ['ENT', '1', 'ENT', 't'],
     ['2:Kod [0-4]1 jeden  !?', '20:R=21 T=[1] I=0']),
    ('z brak objasnien', pole(1, obj=[]), ['3', 'ENT', 't'],
     ['2:Kod [0-4]3 !?', '20:R=14 T=[3] I=0']),
    ('z objasnienie brak', pole(1, obj=['0 zero', '1 jeden']), ['3', 'ENT', 't'],
     ['2:Kod [0-4]3  ???  !?', '20:R=20 T=[3] I=0']),
    ('Z wpis 1', tabl(1), ['3', 'ENT', 't'],
     ['2:Kody [0-3]  k[1]=3 trzy', '20:R=25 T=[0323] I=1']),
    ('Z wpis -1 indeks', tabl(-1), ['2', 'ENT', 'EKRAN', '4', 'ENT', 't'],
     ['>2:Kody [0-3]  k[2]=2 dwa', '2:Kody [0-3]  k[2]=4 cztery', '20:R=25 T=[0143] I=2']),
    ('z lista opcji', pole(1, opcje='a,b,x-z', znak='b', obj=['a A', 'b B', 'x X', 'y Y', 'z Z']),
     ['UP', 'UP', 'ENT', 't'],
     ['2:Kod [a,b,x-z]y Y     ??', '20:R=24 T=[y] I=0']),
    # znak bez objasnienia po zmianie: " ??? " zamiast starego objasnienia
    ('z zmiana bez objasnienia', pole(1, opcje='a,b,x-z', znak='b', obj=['a A', 'b B']),
     ['x', 'ENT', 't'],
     ['2:Kod [a,b,x-z]x  ???  ??', '20:R=24 T=[x] I=0']),
    # indeks spoza zakresu: poprawiony przez formaty_tabl() - pole pokazuje ten element
    ('Z indeks poza zakresem', tabl(1, index='7'), ['ESC'],
     ['2:Kody [0-3]  k[3]=3 trzy', '20:R=-25 T=[0123] I=3']),
    # Esc przy znaku spoza opcji (lub '#'): wartosc zmieniana na '?'
    ('z spoza opcji Esc', pole(1, znak='7'), ['ESC'],
     ['2:Kod [0-4]7  ???   !?', '20:R=-21 T=[?] I=0']),
    ('z # Esc', pole(1, monit='#Kod [%s] ?? '), ['ESC'],
     ['2:Kod [0-4]?  ???   !?', '20:R=-21 T=[?] I=0']),
    ('z wpis 1 t/n Esc', pole(1), ['3', 'ENT', 'ESC'],
     ['2:Kod [0-4]3 trzy   ??', '20:R=-21 T=[2] I=0']),
    # wpis 3: menu objasnien pod polem; zaczyna od pierwszej pozycji, nie od biezacej
    ('z wpis 3 menu', pole(3), ['EKRAN', 'DOWN', 'ENT'],
     ['>2:Kod [0-4]2 dwa    ??', '>3:         0 zero', '>4:         1 jeden', '>5:         2 dwa', '>6:         3 trzy', '>7:         4 cztery', '>8:         <Esc>', '2:Kod [0-4]2 dwa    ??', '20:R=21 T=[1] I=0']),
    ('z wpis 3 menu Esc', pole(3), ['ESC'],
     ['2:Kod [0-4]2 dwa    ??', '20:R=-1 T=[2] I=0']),
    ('z wpis 3 menu ten sam', pole(3), ['ENT'],
     ['2:Kod [0-4]2 dwa    ??', '20:R=21 T=[0] I=0']),
    # wpis < -2: menu zablokowane - zawsze -1
    ('z wpis -3 blok', pole(-3), ['ENT'],
     ['2:Kod [0-4]2 dwa    ??', '20:R=-1 T=[2] I=0']),
    ('Z wpis 0', tabl(0), [],
     ['2:Kody [0-3]  k[1]=1 jeden', '20:R=25 T=[0123] I=1']),
    # wpis -1: najpierw indeks, Esc w indeksie przechodzi do znaku, drugi Esc wychodzi
    ('Z wpis -1 Esc', tabl(-1), ['ESC', 'ESC'],
     ['2:Kody [0-3]  k[1]=1 jeden', '20:R=-25 T=[0123] I=1']),
    # wpis 4: menu indeksow (od ind_min); wybor biezacego = zwrot 0
    ('Z wpis 4 menu', tabl(4), ['EKRAN', 'DOWN', 'ENT'],
     ['>2:Kody [0-3]  k[1]=1 jeden', '>3:            k[0]=0 zero', '>4:            k[1]=1 jeden', '>5:            k[2]=2 dwa', '>6:            k[3]=3 trzy', '>7:           <Esc>', '2:Kody [0-3]  k[1]=1 jeden', '20:R=0 T=[0123] I=1']),
    ('Z wpis 4 menu Esc', tabl(4), ['ESC'],
     ['2:Kody [0-3]  k[1]=1 jeden', '20:R=-1 T=[0123] I=1']),
]


def ekran(prog, podswietl=False):
    """Niepuste wiersze "y:tekst"; podswietl - '*' przed wierszem z bialym
    tlem (wybrana pozycja menu, pole w kolorze attr_o)."""
    wynik = []
    for y, line in enumerate(prog.screen.display):
        if y == 0 or not line.strip():
            continue
        jasny = podswietl and any(c.bg == "white" for c in prog.screen.buffer[y].values())
        wynik.append(f"{'*' if jasny else ''}{y}:{line.rstrip()}")
    return wynik


def uruchom(binary, args, klawisze, podswietl=False):
    home = tempfile.mkdtemp(prefix="stud_sys_znak_")
    prog = Program(binary, home, args)
    try:
        prog.wait_for("WPIS")
        prog.pump(0.3)
        migawki = []
        for k in klawisze:
            if k == 'EKRAN':  # stan ekranu w trakcie (menu, pytanie t/n)
                prog.pump(0.2)
                migawki += ['>' + w for w in ekran(prog, podswietl)]
                continue
            os.write(prog.fd, KLAWISZE.get(k, k.encode()))
            prog.pump(0.15)
        end = time.time() + 5.0
        while "KONIEC" not in prog.text() and time.time() < end:
            prog.pump(0.1)
        if "KONIEC" not in prog.text():
            fail(f"{args} {klawisze}: funkcja nie wrocila", prog)
        # ncurses moze wyslac wiersz 0 przed reszta odswiezenia - doczytaj
        prog.pump(0.5)
        wynik = migawki + ekran(prog)
        prog.type("q")
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"{args}: zly kod wyjscia {status!r}", prog)
        return wynik
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)


def wykonaj(przypadki, opis, podswietl=False):
    """Wspolny przebieg testow z probe: argv[1] probe, --pokaz, =fragment."""
    binary = os.path.abspath(sys.argv[1])
    pokaz = "--pokaz" in sys.argv[2:]
    zle = 0
    tylko = [a for a in sys.argv[2:] if a.startswith("=")]
    for nazwa, args, klawisze, oczekiwane in przypadki:
        if tylko and not any(t[1:] in nazwa for t in tylko):
            continue
        try:
            faktyczne = uruchom(binary, args, klawisze, podswietl)
        except (SystemExit, OSError):
            if not pokaz:
                raise
            print(f"    # {nazwa}: NIE WROCILO")
            continue
        if pokaz:
            print(f"    ({nazwa!r}, {args!r}, {klawisze!r},\n     {faktyczne!r}),")
            continue
        if faktyczne != oczekiwane:
            print(f"FAIL {nazwa}: {faktyczne!r}, oczekiwane {oczekiwane!r}")
            zle += 1
    if zle:
        sys.exit(1)
    print(f"{opis}: OK ({len(przypadki)} przypadkow)")


def main():
    wykonaj(PRZYPADKI, "ui znak")


if __name__ == "__main__":
    main()
