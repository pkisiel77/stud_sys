"""Test GET_char(): sekwencje klawiszy rozbite na kilka odczytow (pty).

usage: ui_klawisz.py <klawisz_probe>

Strzalka "ESC [ A" wyslana w dwoch kawalkach (przerwa dluzsza niz ESCDELAY
ncurses) musi dac strzalke, a nie Esc i znaki "[A" (issue #84). Tak samo
SS3 "ESC O B". Samo Esc nadal daje 27.
"""
import os
import shutil
import sys
import tempfile
import time

from ui_smoke import Program, fail

PRZERWA = 0.06   # > ESCDELAY (25 ms), < ESC_SEKW_MS (100 ms)


def rozbity(prog, *kawalki):
    for i, k in enumerate(kawalki):
        if i:
            time.sleep(PRZERWA)
        os.write(prog.fd, k)
    prog.pump(0.4)


def czekaj_wiersz(prog, y, oczekiwany, timeout=5.0):
    end = time.time() + timeout
    while time.time() < end:
        if prog.screen.display[y].rstrip() == oczekiwany:
            return
        prog.pump(0.1)
    fail(f"wiersz {y}: {prog.screen.display[y].rstrip()!r}, oczekiwany {oczekiwany!r}", prog)


def main():
    binary = os.path.abspath(sys.argv[1])
    home = tempfile.mkdtemp(prefix="stud_sys_klawisz_")
    prog = Program(binary, home)
    try:
        prog.wait_for("KLAWISZE")
        prog.pump(0.3)
        rozbity(prog, b"\x1b", b"[A")        # strzalka w gore
        rozbity(prog, b"\x1b", b"OB")        # SS3: strzalka w dol
        rozbity(prog, b"\x1b[", b"C")        # w prawo, przerwa po "["
        rozbity(prog, b"\x1b")               # samo Esc
        rozbity(prog, b"a")
        czekaj_wiersz(prog, 4, "0:72 0:80 0:77 27 97")
        prog.type("q")
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"zly koniec klawisz_probe: {status}", prog)
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)
    print("ui klawisz: OK")


if __name__ == "__main__":
    main()
