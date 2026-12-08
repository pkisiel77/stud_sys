"""Pasek pomocy silnika formularzy ze strzalkami w pseudoterminalu.

usage: ui_pomoc.py <pomoc_probe>

Strzalki z DOS (kody 24-27) musza zajac po jednej komorce (Unicode albo
ACS), a nie ^X ^Y ^Z ^[ po dwie, inaczej druga czesc paska wypisywana od
m_wherex() nadpisuje koniec pierwszej (issue #83). Sprawdzane w locale
UTF-8 (strzalki Unicode) i C (ACS, w xterm zamienniki ASCII).
"""
import os
import shutil
import sys
import tempfile

from ui_smoke import Program, fail

STRZALKI = ["↑^", "↓v", "→>", "←<"]   # Unicode albo zamiennik ACS
# C.UTF-8 jest w Linuksie, en_US.UTF-8 w macOS
UTF8 = "C.UTF-8" if sys.platform.startswith("linux") else "en_US.UTF-8"


def sprawdz(binary, locale):
    os.environ["LC_ALL"] = locale
    home = tempfile.mkdtemp(prefix="stud_sys_pomoc_")
    prog = Program(binary, home)
    try:
        prog.wait_for("PASEK")
        prog.pump(0.3)
        pasek = prog.screen.display[3].rstrip()
        x = prog.screen.display[5].rstrip()
        koniec = prog.screen.display[6].rstrip()
        if "^X" in pasek or "^[" in pasek:
            fail(f"[{locale}] strzalki jako znaki sterujace: {pasek!r}", prog)
        i = pasek.find("<") + 1
        for k, dozwolone in enumerate(STRZALKI):
            if pasek[i + 2 * k] not in dozwolone:
                fail(f"[{locale}] strzalka {k}: {pasek[i + 2 * k]!r} w {pasek!r}", prog)
        if not pasek.endswith(koniec):
            fail(f"[{locale}] druga czesc paska nadpisuje pierwsza: {pasek!r}", prog)
        if x != f"X={len(pasek)}":
            fail(f"[{locale}] m_wherex po pasku: {x!r}, dlugosc paska {len(pasek)}", prog)
        prog.type("q")
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"[{locale}] zly kod wyjscia: {status!r}", prog)
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)


def main():
    binary = os.path.abspath(sys.argv[1])
    for locale in (UTF8, "C"):
        sprawdz(binary, locale)
    print("ui_pomoc: OK")


if __name__ == "__main__":
    main()
