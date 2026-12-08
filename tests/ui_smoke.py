"""Smoke test UI stud_sys: program w pseudoterminalu, ekran przez pyte.

usage: ui_smoke.py <binary> <PL|EN>

Scenariusz: pulpit -> Budzik (dodanie, wpis nazwy, zapis) -> kafelek
budzika na pulpicie -> skrot 1 -> usuniecie -> Stan systemu -> szybkie
akcje pulpitu (S czujnik wl/wyl z banerem, Z dziennik, N nowy budzik) -> wyjscie Esc z kodem 0;
zadania z pliku ~/.stud_sys_zadania.json (czujnik w Stanie systemu, bledy w dzienniku). HOME i katalog roboczy to
katalog tymczasowy, wiec test nie dotyka plikow uzytkownika.
"""
import os
import pty
import select
import shutil
import signal
import struct
import sys
import tempfile
import time
from typing import NoReturn

import pyte

COLS, ROWS = 100, 36
TXT_CUR = {}   # teksty biezacego jezyka (dla Program.quit)
KEYS = {"ENTER": b"\r", "ESC": b"\x1b", "TAB": b"\t", "BS": b"\x7f", "DOWN": b"\x1b[B", "UP": b"\x1b[A",
        "RIGHT": b"\x1b[C", "F1": b"\x1bOP", "F10": b"\x1b[21~", "BTAB": b"\x1b[Z",
        "F6": b"\x1b[17~", "ALT_F3": b"\x1b[1;3R"}

TXT = {
    "PL": {"login": "LOGOWANIE", "ikony3": "1-3 Otworz", "ikony5": "1-5 Otworz", "o_systemie": "O systemie", "info": "Zlecenia w agendzie", "mqtt": "MQTT PUBLISHER", "zle_haslo": "Bledny operator lub haslo (proba 1 z 3)", "blokada": "Za duzo nieudanych prob", "operator": "Operator: student (operator)", "menu": "PULPIT", "budzik": "Budzik", "kafel": "Najblizszy: ", "iot_on": "Wartosc:", "iot_off": "Czujnik wylaczony", "pow_on": "Czujnik IoT wlaczony", "pasek": "Esc Koniec", "dziennik": "ZDARZENIA", "rtlog": "DZIENNIK HARMONOGRAMU RT", "rt_dodano": "+ dodano", "lista": "LISTA BUDZIKOW",
           "dodaj": "+++ Dodaj nowy budzik +++", "nowy": "Wpisz do agendy",
           "usun": "Usun budzik", "stan": "STAN SYSTEMU", "zad_ok": "Plik zadan: dodano 2",
           "m_nowy": "Nowy budzik...", "m_widok": "Dziennik RT", "alt_pomoc": "p", "m_o": "o",
           "o_prog": "O PROGRAMIE", "klawisze": "KLAWISZE",
           "koniec": "Zakonczyc prace systemu?", "kafel_budz": "BUDZIKI  [N] NOWY",
           "alt_okno": "o", "m_wszystkie": "w", "zd": "NOWE ZADANIE",
           "zd_nowe": "Nowe zadanie \"Json\" zapisane w ~/.stud_sys_zadania.json"},
    "EN": {"login": "LOGIN", "ikony3": "1-3 Open", "ikony5": "1-5 Open", "o_systemie": "About", "info": "Agenda tasks", "mqtt": "MQTT PUBLISHER", "zle_haslo": "Wrong operator or password (try 1 of 3)", "blokada": "Too many failed attempts", "operator": "Operator: student (operator)", "menu": "DESKTOP", "budzik": "Alarm", "kafel": "Next: ", "iot_on": "Value:", "iot_off": "Sensor is off", "pow_on": "IoT sensor started", "pasek": "Esc Quit", "dziennik": "EVENTS", "rtlog": "RT SCHEDULER LOG", "rt_dodano": "+ added", "lista": "ALARM LIST",
           "dodaj": "+++ Add new alarm +++", "nowy": "Save to agenda",
           "usun": "Delete alarm", "stan": "SYSTEM STATUS", "zad_ok": "Task file: 2 added",
           "m_nowy": "New alarm...", "m_widok": "RT log", "alt_pomoc": "h", "m_o": "a",
           "o_prog": "ABOUT", "klawisze": "KEYS",
           "koniec": "Exit the system?", "kafel_budz": "ALARMS  [N] NEW",
           "alt_okno": "w", "m_wszystkie": "a", "zd": "NEW TASK",
           "zd_nowe": "New task \"Json\" saved to ~/.stud_sys_zadania.json"},
}


class Program:
    def __init__(self, binary, home, args=()):
        self.screen = pyte.Screen(COLS, ROWS)
        self.stream = pyte.ByteStream(self.screen)
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.chdir(home)
            env = dict(os.environ, HOME=home, TERM="xterm",
                       LINES=str(ROWS), COLUMNS=str(COLS))
            os.execve(binary, [binary, *args], env)
        import fcntl
        import termios
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ,
                    struct.pack("HHHH", ROWS, COLS, 0, 0))
        self.status = None

    def pump(self, sec):
        end = time.time() + sec
        while time.time() < end:
            r, _, _ = select.select([self.fd], [], [], 0.05)
            if not r:
                continue
            try:
                data = os.read(self.fd, 65536)
            except OSError:
                return
            if not data:
                return
            self.stream.feed(data)

    def text(self):
        return "\n".join(line.rstrip() for line in self.screen.display)

    def wait_for(self, needle, timeout=5.0):
        end = time.time() + timeout
        while time.time() < end:
            if needle in self.text():
                return
            self.pump(0.1)
        fail(f"nie pojawilo sie na ekranie: {needle!r}", self)

    def wait_gone(self, needle, timeout=5.0):
        end = time.time() + timeout
        while time.time() < end:
            if needle not in self.text():
                return
            self.pump(0.1)
        fail(f"nadal na ekranie: {needle!r}", self)

    def key(self, name, settle=0.3):
        os.write(self.fd, KEYS[name])
        self.pump(settle)

    def alt(self, letter, settle=0.3):
        os.write(self.fd, b"\x1b" + letter.encode())  # Esc i litera naraz
        self.pump(settle)

    def seen(self, needle, timeout):
        end = time.time() + timeout
        while time.time() < end:
            if needle in self.text():
                return True
            self.pump(0.1)
        return False

    def quit_dialog(self):
        """Esc na pulpicie az do dialogu potwierdzenia. Baner nowego
        zdarzenia (np. alarm czujnika) zjada pierwszy Esc - wtedy kolejny."""
        for _ in range(3):
            self.key("ESC")
            if self.seen(TXT_CUR["koniec"], 1.5):
                return
        fail(f"nie pojawilo sie na ekranie: {TXT_CUR['koniec']!r}", self)

    def quit(self):
        """Koniec pracy: dialog potwierdzenia, Enter - Tak."""
        self.quit_dialog()
        self.key("ENTER")

    def type(self, text):
        for ch in text:
            os.write(self.fd, ch.encode())
            self.pump(0.05)

    def wait_exit(self, timeout=5.0):
        end = time.time() + timeout
        while time.time() < end:
            self.pump(0.1)
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            if pid:
                self.status = status
                return status
        return None

    def kill(self):
        if self.status is None:
            try:
                os.kill(self.pid, signal.SIGKILL)
                os.waitpid(self.pid, 0)
            except (ProcessLookupError, ChildProcessError):
                pass


def fail(msg, prog=None) -> NoReturn:
    print(f"FAIL: {msg}")
    if prog is not None:
        print("----- ekran -----")
        print(prog.text())
        prog.kill()
    sys.exit(1)


def main():
    binary, lang = os.path.abspath(sys.argv[1]), sys.argv[2].upper()
    t = TXT[lang]
    TXT_CUR.update(t)
    home = tempfile.mkdtemp(prefix="stud_sys_ui_")
    plik = os.path.join(home, ".stud_sys_zadania.json")   # budziki tez tu
    prog = Program(binary, home)
    try:
        # ekran logowania: operator "student" podpowiedziany, kursor w hasle
        prog.wait_for(t["login"])
        prog.type("zle")
        prog.key("ENTER")
        prog.wait_for(t["zle_haslo"])
        prog.type("st")
        prog.key("ENTER")

        # pulpit (ekran startowy) z zalogowanym operatorem
        prog.wait_for(t["menu"])
        prog.wait_for(t["budzik"])
        prog.wait_for(t["operator"])
        prog.wait_for(t["ikony3"])    # student: bez modulow administratora

        # Budzik: pusta lista
        prog.key("ENTER")
        prog.wait_for(t["lista"])
        prog.wait_for(t["dodaj"])

        # nowy budzik: nazwa przez linie wpisu, zapis do agendy
        prog.key("ENTER")
        prog.wait_for(t["nowy"])
        prog.key("ENTER")             # pole Sprawa
        prog.type("Smoke")            # pierwszy znak zastepuje stara wartosc
        prog.key("ENTER")
        prog.wait_for("Smoke")
        for _ in range(3):
            prog.key("DOWN", 0.15)    # >>> Wpisz do agendy <<<
        prog.key("ENTER")
        prog.wait_gone(t["nowy"])
        prog.wait_for("Smoke")        # wpis na liscie
        if not os.path.exists(plik) or "Smoke" not in open(plik, encoding="utf-8").read():
            fail("brak budzika w pliku zadan po zapisie", prog)

        # odliczanie na liscie: scheduler dziala, gdy program czeka na klawisz
        before = prog.text()
        prog.pump(2.2)
        if prog.text() == before:
            fail("lista budzikow nie odswieza sie (odliczanie stoi)", prog)

        # pulpit: kafelek z najblizszym budzikiem, powrot skrotem 1
        prog.key("ESC")
        prog.wait_for(t["menu"])
        prog.wait_for(t["kafel"])
        prog.wait_for("Smoke")
        prog.type("1")
        prog.wait_for(t["lista"])

        # usuniecie budzika
        prog.key("ENTER")             # Smoke (pozycja 0)
        prog.wait_for(t["usun"])
        for _ in range(4):
            prog.key("DOWN", 0.15)    # >>> Usun budzik <<<
        prog.key("ENTER")
        prog.wait_gone("Smoke")

        # Stan systemu
        prog.key("ESC")
        prog.wait_for(t["menu"])
        prog.key("DOWN", 0.15)
        prog.key("DOWN", 0.15)
        prog.key("ENTER")
        prog.wait_for(t["stan"])
        prog.key("ESC")
        prog.wait_for(t["menu"])

        # szybkie akcje pulpitu: S - czujnik wl/wyl, N - nowy budzik
        prog.type("s")
        prog.wait_for(t["iot_on"])
        prog.wait_for(t["pow_on"])    # baner powiadomienia na pasku zadan

        # Z: dziennik zdarzen, Esc zamyka
        prog.type("z")
        prog.wait_for(t["dziennik"])
        prog.key("ESC")
        prog.wait_gone(t["dziennik"])

        # H: dziennik harmonogramu RT - wlaczenie czujnika dodalo zlecenie
        prog.type("h")
        prog.wait_for(t["rtlog"])
        prog.wait_for(t["rt_dodano"])
        prog.key("ESC")
        prog.wait_gone(t["rtlog"])

        prog.type("s")
        prog.wait_for(t["iot_off"])
        prog.type("n")
        prog.wait_for(t["nowy"])
        prog.key("ENTER")             # pole Sprawa
        prog.type("Szybki")
        prog.key("ENTER")
        for _ in range(3):
            prog.key("DOWN", 0.15)    # >>> Wpisz do agendy <<<
        prog.key("ENTER")
        prog.wait_gone(t["nowy"])
        prog.wait_for("Szybki")       # kafelek BUDZIKI na pulpicie

        # baner "ustawiono budzik": pierwszy Esc tylko go chowa
        prog.key("ESC")
        prog.wait_for(t["pasek"])

        # W: wylogowanie - z powrotem ekran logowania; Esc tam konczy prace
        prog.type("w")
        prog.wait_for(t["login"])
        prog.key("ESC")
        status = prog.wait_exit()
        if status is None:
            fail("program nie zakonczyl sie po Esc na ekranie logowania", prog)
        if not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"zly kod wyjscia: {status}", prog)
    finally:
        prog.kill()

    # admin: ikony O systemie i MQTT
    prog = Program(binary, home)
    try:
        prog.wait_for(t["login"])
        prog.key("BTAB")              # Shift+Tab: z hasla do pola operatora
        prog.type("admin")            # pierwszy znak zastepuje "student"
        prog.key("ENTER")
        prog.type("admin")
        prog.key("ENTER")
        prog.wait_for(t["ikony5"])
        prog.wait_for(t["o_systemie"])
        prog.type("4")                # O systemie -> Informacje o systemie
        prog.key("DOWN")
        prog.key("ENTER")
        prog.wait_for(t["info"])
        prog.key("ESC")               # zamyka podglad
        prog.wait_gone(t["info"])
        prog.key("ESC")               # zamyka menu -> pulpit
        prog.wait_for(t["ikony5"])
        prog.type("5")                # MQTT
        prog.wait_for(t["mqtt"])
        prog.key("ESC")
        prog.wait_for(t["ikony5"])
        # rozwijane menu: F10, strzalki, Esc, Alt+litera, F1
        prog.key("F10")
        prog.wait_for(t["m_nowy"])
        prog.key("RIGHT")
        prog.key("RIGHT")             # System -> Aplikacje -> Widok
        prog.wait_for(t["m_widok"])
        prog.key("ESC")
        prog.wait_gone(t["m_widok"])
        prog.alt(t["alt_pomoc"])
        prog.type(t["m_o"])           # Pomoc -> O programie
        prog.wait_for(t["o_prog"])
        prog.key("ESC")
        prog.wait_gone(t["o_prog"])
        prog.key("F1")
        prog.wait_for(t["klawisze"])
        prog.key("ESC")
        prog.wait_gone(t["klawisze"])
        prog.alt("a")
        prog.type("3")                # Aplikacje -> Stan systemu
        prog.wait_for(t["stan"])
        prog.key("ESC")
        prog.wait_for(t["ikony5"])
        # okna: Alt+1 - kafelek budzikow, Alt+F3 zamyka, Okno -> Pokaz wszystkie
        prog.wait_for(t["kafel_budz"])
        prog.alt("1")
        prog.key("ALT_F3")
        prog.wait_gone(t["kafel_budz"])
        prog.key("F6")
        prog.alt(t["alt_okno"])
        prog.type(t["m_wszystkie"])
        prog.wait_for(t["kafel_budz"])
        # Esc: dialog Tak/Nie - Tab na Nie, Enter zostaje na pulpicie
        prog.quit_dialog()
        prog.key("TAB")
        prog.key("ENTER")
        prog.wait_gone(t["koniec"])
        prog.quit()
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"admin: zly kod wyjscia: {status}", prog)
    finally:
        prog.kill()

    # admin: strzalka w gore do pola operatora, 3 bledne hasla -> koniec pracy
    prog = Program(binary, home)
    try:
        prog.wait_for(t["login"])
        prog.key("UP")
        prog.type("admin")
        prog.key("ENTER")
        for _ in range(3):
            prog.type("x")
            prog.key("ENTER")
        prog.wait_for(t["blokada"])
        status = prog.wait_exit()
        if status is None:
            fail("program nie zakonczyl sie po 3 nieudanych logowaniach", prog)
        if not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"zly kod wyjscia po blokadzie: {status}", prog)
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)

    # zadania z ~/.stud_sys_zadania.json: czujnik w Stanie systemu, blad
    # drugiego zadania, regula i podsumowanie w dzienniku zdarzen (Z)
    home = tempfile.mkdtemp(prefix="stud_sys_ui_")
    with open(os.path.join(home, ".stud_sys_zadania.json"), "w") as f:
        f.write('{"wersja": 1, "zadania": ['
                '{"typ": "czujnik", "nazwa": "Temp hala"},'
                '{"typ": "budzik", "nazwa": "Zly", "godzina": "25:00"},'
                '{"typ": "regula", "nazwa": "Smoke R", "zadanie": "Temp hala",'
                ' "warunek": ">", "prog": -1000}]}')
    prog = Program(binary, home)
    try:
        prog.wait_for(t["login"])
        prog.type("st")
        prog.key("ENTER")
        prog.wait_for(t["menu"])
        prog.type("3")
        prog.wait_for("Temp hala")
        prog.key("ESC")
        prog.wait_for(t["menu"])
        prog.type("Z")
        prog.wait_for(t["zad_ok"])
        prog.wait_for("zadania[1].godzina")
        prog.wait_for("Smoke R: Temp hala")   # regula: pierwszy pomiar > -1000
        prog.key("ESC")
        # builder (J): budzik "Json" dopisany do pliku, zdarzenie w dzienniku
        prog.type("j")
        prog.wait_for(t["zd"])
        prog.type("Json")             # fokus na polu Nazwa
        for _ in range(4):
            prog.key("TAB", 0.15)     # Godzina, Co ile, Wyprzedzenie, Zapisz
        prog.key("ENTER")
        prog.wait_gone(t["zd"])
        with open(os.path.join(home, ".stud_sys_zadania.json")) as f:
            zapis = f.read()
        if '"Json"' not in zapis or '"Temp hala"' not in zapis:
            fail(f"builder: zly plik zadan: {zapis!r}", prog)
        prog.type("z")
        prog.wait_for(t["zd_nowe"])
        prog.key("ESC")
        prog.quit()
        status = prog.wait_exit()
        if status is None or not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            fail(f"zadania: zly kod wyjscia: {status}", prog)
    finally:
        prog.kill()
        shutil.rmtree(home, ignore_errors=True)
    print(f"ui smoke ({lang}): OK")


if __name__ == "__main__":
    main()
