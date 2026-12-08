"""okno_menu() i okno_text_menu() silnika formularzy w pseudoterminalu.

usage: ui_menu.py <menu_probe> [PL|EN] [--pokaz] [=fragment nazwy ...]

Testy przed refaktoringiem (issue #88): menu_probe m - menu opcji
(wynik w wierszu 20, opcje po powrocie w wierszu 21), menu_probe t - pole
tekstowe w wierszu 2 (wynik: zwrot, tekst, monit). Porownuje niepuste
wiersze ekranu (z migawkami 'EKRAN' w trakcie; '*' - wiersz z wybrana
pozycja albo polem na bialym tle) z zapisanym zachowaniem.
"""
from ui_znak import wykonaj

OPC = ['Jeden', 'Dwa', 'Trzy']


def menu(opcja0=0, yp=3, xp=5, xm=-1, tytul='-', ramka=0, opcje=OPC):
    return ['m', str(opcja0), str(yp), str(xp), str(xm), tytul, str(ramka), *opcje]


def tekst(wpis, tekst='Ala', monit='Imie ?? ', size=10, bez=0, opcje=()):
    return ['t', str(wpis), monit, str(size), tekst, str(bez), *opcje]


# (nazwa, argumenty probe, klawisze, niepuste wiersze ekranu "y:tekst")
PRZYPADKI = [
    # --- okno_menu: wybor strzalkami/Home/End/BS, ostatnia pozycja <Esc> = -1 ---
    ('m Enter', menu(), ['EKRAN', 'ENT'],
     ['>*3:      Jeden', '>4:      Dwa', '>5:      Trzy', '>6:      <Esc>', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    ('m dol Enter', menu(), ['DOWN', 'ENT'],
     ['20:R=1', '21:Jeden|Dwa|Trzy|']),
    ('m gora na poczatku', menu(), ['UP', 'ENT'],
     ['20:R=0', '21:Jeden|Dwa|Trzy|']),
    ('m BS', menu(opcja0=2), ['BS', 'ENT'],
     ['20:R=1', '21:Jeden|Dwa|Trzy|']),
    ('m opcja0', menu(opcja0=2), ['ENT'],
     ['20:R=2', '21:Jeden|Dwa|Trzy|']),
    ('m opcja0 modulo', menu(opcja0=5), ['ENT'],
     ['20:R=2', '21:Jeden|Dwa|Trzy|']),
    ('m Esc', menu(), ['ESC'],
     ['20:R=-1', '21:Jeden|Dwa|Trzy|']),
    ('m pozycja Esc', menu(), ['DOWN', 'DOWN', 'DOWN', 'DOWN', 'EKRAN', 'ENT'],
     ['>3:      Jeden', '>4:      Dwa', '>5:      Trzy', '>*6:      <Esc>', '20:R=-1', '21:Jeden|Dwa|Trzy|']),
    ('m End Home', menu(), ['END', 'HOME', 'DOWN', 'ENT'],
     ['20:R=1', '21:Jeden|Dwa|Trzy|']),
    ('m inny klawisz', menu(), ['x', 'DOWN', 'ENT'],
     ['20:R=1', '21:Jeden|Dwa|Trzy|']),
    ('m tytul ramka', menu(tytul='WYBOR', ramka=1), ['EKRAN', 'ENT'],
     ['>3:     ╔═WYBOR═╗', '>*4:     ║ Jeden ║', '>5:     ║ Dwa   ║', '>6:     ║ Trzy  ║', '>7:     ║ <Esc> ║', '>8:     ╚═══════╝', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    ('m ramka bez tytulu', menu(ramka=1), ['EKRAN', 'ENT'],
     ['>3:     ╔═══════╗', '>*4:     ║ Jeden ║', '>5:     ║ Dwa   ║', '>6:     ║ Trzy  ║', '>7:     ║ <Esc> ║', '>8:     ╚═══════╝', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    ('m tytul bez ramki', menu(tytul='WYBOR'), ['EKRAN', 'ENT'],
     ['>3:      WYBOR', '>*4:      Jeden', '>5:      Dwa', '>6:      Trzy', '>7:      <Esc>', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    ('m szerokosc Xm', menu(xm=20), ['EKRAN', 'ENT'],
     ['>*3:      Jeden', '>4:      Dwa', '>5:      Trzy', '>6:      <Esc>', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    # opcja dluzsza niz okno: obcieta na ekranie, napis wywolujacego bez zmian
    ('m dluga opcja obcieta', menu(xm=12, opcje=['Bardzo dluga opcja', 'B']), ['EKRAN', 'ENT'],
     ['>*3:      Bardzo', '>4:      B', '>5:      <Esc>', '20:R=0', '21:Bardzo dluga opcja|B|']),
    ('m przy prawej krawedzi', menu(xp=95), ['EKRAN', 'ENT'],
     ['>*3:                                                                                              Jeden', '>4:                                                                                              Dwa', '>5:                                                                                              Trzy', '>6:                                                                                              <Esc>', '20:R=0', '21:Jeden|Dwa|Trzy|']),
    # opcja jako napis staly: wczesniej zapis EOS w nim (#142)
    ('m dluga opcja stala', menu(xm=12, opcje=['@', 'B']), ['EKRAN', 'ENT'],
     ['>*3:      Bardzo', '>4:      B', '>5:      <Esc>', '20:R=0', '21:Bardzo dluga opcja stala|B|']),
    # wiecej opcji niz wierszy do MYR_MAX: przewijanie
    ('m przewijanie', menu(yp=28, opcje=[f'Opcja {i}' for i in range(12)]),
     ['EKRAN'] + ['DOWN'] * 10 + ['EKRAN', 'ENT'],
     ['>*28:      Opcja 0', '>29:      Opcja 1', '>30:      Opcja 2', '>31:      Opcja 3', '>32:      Opcja 4', '>33:      Opcja 5', '>34:      Opcja 6', '>28:      Opcja 4', '>29:      Opcja 5', '>30:      Opcja 6', '>31:      Opcja 7', '>32:      Opcja 8', '>33:      Opcja 9', '>*34:      Opcja 10', '20:R=10', '21:Opcja 0|Opcja 1|Opcja 2|Opcja 3|Opcja 4|Opcja 5|Opcja 6|Opcja 7|Opcja 8|Opcja 9|Opcja 10|Opcja 11|']),
    # --- okno_text_menu: wpis 0 wydruk, 2 bez ' ??', 1 bscanf (nadpisywanie) ---
    ('t wpis 0', tekst(0), [],
     ['2:ImieAla        ??', '20:R=18 S=[Ala] M=[Imie ?? ]']),
    ('t wpis 2', tekst(2), [],
     ['2:ImieAla', '20:R=18 S=[Ala] M=[Imie ?? ]']),
    # kursor na poczatku tekstu (#143); BS na poczatku nic nie robi
    ('t wpis 1 zmiana', tekst(1), ['EKRAN', 'BS', 'BS', 'BS', 'O', 'l', 'a', 'ENT', 'EKRAN', 't'],
     ['>*2:ImieAla        ??', '>*2:ImieOla       <t/n>?', '2:ImieOla        ??', '20:R=18 S=[Ola] M=[Imie ?? ]']),
    ('t wpis 1 bez zmian', tekst(1), ['ENT'],
     ['2:ImieAla        ??', '20:R=0 S=[Ala] M=[Imie ?? ]']),
    ('t wpis 1 n', tekst(1), ['BS', 'x', 'ENT', 'n', 'BS', 'y', 'ENT', 't'],
     ['2:Imieyla        ??', '20:R=18 S=[yla] M=[Imie ?? ]']),
    ('t wpis 1 bez potw', tekst(1, bez=1), ['BS', 'x', 'ENT'],
     ['2:Imiexla        ??', '20:R=18 S=[xla] M=[Imie ?? ]']),
    ('t wpis 1 Esc', tekst(1), ['x', 'ESC'],
     ['2:Imiexla        ??', '20:R=-5 S=[Ala] M=[Imie ?? ]']),
    # Esc w <t/n>: wartosc bez zmian i pole tez (#142); zwrot jak po zapisie
    ('t wpis 1 t/n Esc', tekst(1), ['BS', 'x', 'ENT', 'ESC'],
     ['2:ImieAla        ??', '20:R=18 S=[Ala] M=[Imie ?? ]']),
    ('t # pusty', tekst(1, monit='#Imie ?? '), ['EKRAN', 'K', 'a', 'ENT', 't'],
     ['>*2:Imie           ??', '2:ImieKa         ??', '20:R=18 S=[Ka] M=[#Imie ?? ]']),
    ('t za dlugi tekst', tekst(0, tekst='abcdefghijkl'), [],
     ['2:Imieabcdefghij ??', '20:R=18 S=[abcdefghij] M=[Imie ?? ]']),
    ('t monit bez ??', tekst(0, monit='Imie: '), [],
     ['2:Imie: Ala', '20:R=16 S=[Ala] M=[Imie: ]']),
    # prefiks 2-znakowy i pelny tekst: bufor o bajt za maly (ASan, #142)
    ('t prefiks *+ pelny', tekst(1, monit='*+Imie ?? ', tekst='abcdefghij'), ['ENT'],
     ['2:Imieabcdefghij ??', '20:R=0 S=[abcdefghij] M=[*+Imie ?? ]']),
    # tekst NULL: wydruk ' NULL ' (bylo strlen(NULL), #142)
    ('t NULL', tekst(0, tekst='-'), [],
     ['2:Imie NULL', '20:R=10 S=[(null)] M=[Imie ?? ]']),
    # pole nie miesci sie w blankiecie: 0 bez wydruku
    ('t za szerokie', tekst(1, size=75), [],
     ['20:R=0 S=[Ala] M=[Imie ?? ]']),
    # wpis 3: menu opcji dopisuje wybrana do tekstu; pole odswiezone (#142)
    ('t wpis 3 menu', tekst(3, tekst='', opcje=['Kot', 'Pies']), ['EKRAN', 'DOWN', 'ENT'],
     ['>*2:Imie           ??', '>*3:    Kot', '>4:    Pies', '>5:    <Esc>', '2:ImiePies       ??', '20:R=18 S=[Pies] M=[Imie ?? ]']),
    ('t wpis 3 menu dopisuje', tekst(3, opcje=['Kot', 'Pies']), ['ENT'],
     ['2:ImieAlaKot     ??', '20:R=18 S=[AlaKot] M=[Imie ?? ]']),
    ('t wpis 3 menu Esc', tekst(3, opcje=['Kot', 'Pies']), ['ESC'],
     ['2:ImieAla        ??', '20:R=18 S=[Ala] M=[Imie ?? ]']),
    ('t wpis 3 bez opcji', tekst(3), [],
     ['2:ImieAla        ??', '20:R=18 S=[Ala] M=[Imie ?? ]']),
    ('t wpis -3 blok', tekst(-3, opcje=['Kot', 'Pies']), ['ENT'],
     ['2:ImieAla        ??', '20:R=18 S=[Ala] M=[Imie ?? ]']),
]


if __name__ == "__main__":
    wykonaj(PRZYPADKI, "ui menu", podswietl=True)
