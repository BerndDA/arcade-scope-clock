"""The clock's USB port, lent by the Mac viewer (simulator/pico.html) to a tool while that runs.

Only one program can have the port. While a tool here has a Loan, this listens on 127.0.0.1:8764; the viewer's page
asks there about once a second (js/pico.js, askLoan), lets go of the port, and takes it again as soon as the answer,
which stays open, ends: with the tool, however that ends. Standard library only.
"""
import socket
import subprocess
import threading
import time

ADDRESS = ("127.0.0.1", 8764)
WAIT = 5   # s; a page in the background may be slow


def users(path):
    """The programs that have the port open: their names"""
    try:
        out = subprocess.run(["lsof", "-Fc", path], capture_output=True, text=True, timeout=10).stdout
    except (OSError, subprocess.SubprocessError):
        return []
    return sorted({s[1:] for s in out.splitlines() if s.startswith("c")})


class Loan:
    """Before the port is opened. say: told when the viewer is asked. If the port stays taken: .taken names by whom"""
    def __init__(self, path, say=print):
        self.pages, self.server, self.taken = [], None, []
        if not path.startswith("/dev/cu."):   # a test's
            return
        s = socket.socket()
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            s.bind(ADDRESS)
            s.listen()
            self.server = s
            threading.Thread(target=self._serve, daemon=True).start()
        except OSError:   # another tool has it, and so the port
            s.close()
        self.taken = users(path)
        if self.taken and self.server:
            say(f"the port is in use ({', '.join(self.taken)}): asking the viewer for it")
            end = time.time() + WAIT
            while self.taken and time.time() < end:
                time.sleep(0.1)
                self.taken = users(path)

    def _serve(self):
        while True:
            try:
                c, _ = self.server.accept()
                c.settimeout(2)
                c.recv(4096)
                c.sendall(b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\n"
                          b"Access-Control-Allow-Origin: *\r\nConnection: close\r\n\r\nlend\n")
                self.pages.append(c)   # stays open until the port is given back
            except OSError:
                if self.server.fileno() < 0:
                    return
