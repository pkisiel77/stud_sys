"""Test mscanf() z %s (silnik formularzy) w pseudoterminalu.

usage: ui_mscanf.py <mscanf_probe>

mscanf_probe czyta "%d%s" do bufora wypelnionego '#'. Tekst dluzszy niz
wskaznik (8 bajtow) musi trafic do bufora caly i z EOS (issue #85:
kopiowano sizeof(wskaznika) bajtow).
"""
import os
import shutil
import sys
import tempfile
import time

from ui_smoke import Program, fail


def czekaj_wiersz(prog, y, oczekiwany, timeout=5.0):
    end = time.time() + timeout
    while time.time() < end:
        if prog.screen.display[y].rstrip() == oczekiwany:
            return
        prog.pump(0.1)
    fail(f"wiersz {y}: {prog.screen.display[y].rstrip()!r}, oczekiwany {oczekiwany!r}", prog)


def main():
    binary = os.path.abspath(sys.argv[1])
    home = tempfile.mkdtemp(prefix="stud_sys_mscanf_")
    prog = Program(binary, home)
    try:
        prog.wait_for("PYTANIE")
        prog.pump(0.5)                       # czytaj_we czeka na klawisz
        prog.type("7 Ala ma kota")
        prog.key("ENTER")
        prog.wait_for("KONIEC")
        czekaj_wiersz(prog, 4, "N=7 S=[Ala ma kota]")
        prog.type("q")
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"zly koniec mscanf_probe: {status}", prog)
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)
    print("ui mscanf: OK")


if __name__ == "__main__":
    main()
