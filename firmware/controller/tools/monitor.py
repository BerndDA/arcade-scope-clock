#!/usr/bin/env python3
"""Serial monitor for the controller (make monitor): the Pico's USB serial
in this terminal, keys straight through (arrows included). Ctrl+C stops it.
When the Pico restarts (make flash, a reset), it waits and connects again.
The Mac viewer's packets (src/system/viewer.h) don't belong here: it turns them off
when it connects (0x03) and drops any that still come.
Standard library only.  Usage: monitor.py [port]  (default: /dev/cu.usbmodem*)
"""
import glob
import os
import select
import sys
import termios
import time
import tty

from port_loan import Loan


def find_port(want):
    if want:
        return want if os.path.exists(want) else None
    ports = sorted(glob.glob('/dev/cu.usbmodem*'))
    return ports[0] if ports else None


def others(path):
    return [p for p in sorted(glob.glob('/dev/cu.usbmodem*')) if p != path]


def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    tty.setraw(fd)
    attr = termios.tcgetattr(fd)
    attr[4] = attr[5] = termios.B115200   # the Pico's USB ignores it, a real UART wouldn't
    termios.tcsetattr(fd, termios.TCSANOW, attr)
    return fd


def unescape(buf, at):
    """One byte of a packet's body from buf[at] (0xFD n stands for 0xFD + n):
    (byte, next position); byte None if not all here yet, -1 if broken"""
    if at >= len(buf):
        return None, at
    c = buf[at]
    if c < 0xFD:
        return c, at + 1
    if c != 0xFD:
        return -1, at + 1
    if at + 1 >= len(buf):
        return None, at
    d = buf[at + 1]
    return (0xFD + d if d <= 2 else -1), at + 2


def strip_packets(buf):
    """The text in buf around the viewer's packets (src/system/viewer.h: 0xFE 'V' type, then escaped
    len16 payload sum): a list of pieces, a packet between each two; and the rest, the start
    of a packet still incomplete"""
    pieces = [bytearray()]
    i = 0
    while True:
        j = buf.find(b'\xfe', i)
        if j < 0:
            pieces[-1] += buf[i:]
            return pieces, b''
        pieces[-1] += buf[i:j]
        if len(buf) - j < 3:
            return pieces, buf[j:]
        if buf[j + 1] != 0x56 or buf[j + 2] not in b'FSR':
            pieces[-1].append(0xFE)   # not a packet: Lines drops the line
            i = j + 1
            continue
        at, n, broken = j + 3, None, False
        for k in range(3):   # the length, then the payload and the sum
            if k < 2:
                c, at = unescape(buf, at)
                if c is None:
                    return pieces, buf[j:]
                if c < 0:
                    broken = True
                    break
                n = c if k == 0 else n | c << 8
                continue
            for _ in range(n + 1):
                c, at = unescape(buf, at)
                if c is None:
                    return pieces, buf[j:]
                if c < 0:
                    broken = True
                    break
        if broken:
            pieces[-1].append(0xFE)
            i = j + 1
            continue
        pieces.append(bytearray())
        i = at


class Lines:
    """Plain ASCII only, as the Pico logs: a line with any other byte is the end of a
    packet read out of step (connected in the middle of one) and is dropped from there"""
    def __init__(self):
        self.bad = True   # joined in the middle: the first line's start is unknown

    def packet(self):
        """A packet came: it is never inside a log line, so a dropped line ends there"""
        if self.bad:
            self.bad = False

    def feed(self, data):
        out = bytearray()
        for b in data:
            if b == 0x0A:
                if not self.bad:
                    out += b'\r\n'
                self.bad = False
            elif b == 0x0D:
                continue
            elif self.bad:
                continue
            elif 0x20 <= b < 0x7F or b in (0x08, 0x09):
                out.append(b)
            else:
                self.bad = True
        return bytes(out)


def main():
    want = sys.argv[1] if len(sys.argv) > 1 else None
    stdin = sys.stdin.fileno()
    saved = termios.tcgetattr(stdin)
    tty.setraw(stdin)   # Ctrl+C arrives as a byte: we stop on it instead of sending it
    out = sys.stdout.buffer
    say = lambda s: (out.write(('\r\n[monitor] ' + s + '\r\n').encode()), out.flush())
    say('Ctrl+C stops')
    loan = None   # the viewer gives the port away while this runs
    try:
        while True:
            path = find_port(want)
            if not path:
                say('waiting for the Pico ...')
                while not path:
                    r, _, _ = select.select([stdin], [], [], 0.3)
                    if r and b'\x03' in os.read(stdin, 64):
                        return
                    path = find_port(want)
                time.sleep(0.3)   # it shows up a moment before it can be opened
            if not loan:
                loan = Loan(path, say)
                if loan.taken:
                    say(path + ' is in use by ' + ', '.join(loan.taken) + ': waiting for it')
            try:
                fd = open_port(path)
            except OSError:
                time.sleep(0.5)
                continue
            say('connected to ' + path)
            os.write(fd, b'\x03')   # the Mac viewer's stream off, in case the page left it on
            pending = b''
            lines = Lines()
            if not want:
                if others(path):
                    say('also there: ' + ', '.join(others(path)) + ' (PORT=... picks another)')
                want = path   # after a restart, the same port again, not another device's
            try:
                while True:
                    r, _, _ = select.select([fd, stdin], [], [])
                    if stdin in r:
                        keys = os.read(stdin, 64)
                        if b'\x03' in keys:
                            return
                        os.write(fd, keys)
                    if fd in r:
                        data = os.read(fd, 4096)
                        if not data:
                            raise OSError('closed')
                        pieces, pending = strip_packets(pending + data)
                        for k, piece in enumerate(pieces):
                            if k:
                                lines.packet()
                            out.write(lines.feed(piece))
                        out.flush()
            except OSError:
                say('disconnected (restart?)')
            finally:
                try:
                    os.close(fd)
                except OSError:
                    pass
    finally:
        termios.tcsetattr(stdin, termios.TCSADRAIN, saved)
        out.write(b'\r\n')
        out.flush()


if __name__ == '__main__':
    main()
