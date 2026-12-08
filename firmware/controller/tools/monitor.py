#!/usr/bin/env python3
"""Serial monitor for the controller (make monitor): the Pico's USB serial
in this terminal, keys straight through (arrows included). Ctrl+C stops it.
When the Pico restarts (make flash, a reset), it waits and connects again.
Standard library only.  Usage: monitor.py [port]  (default: /dev/cu.usbmodem*)
"""
import glob
import os
import select
import sys
import termios
import time
import tty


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


def main():
    want = sys.argv[1] if len(sys.argv) > 1 else None
    stdin = sys.stdin.fileno()
    saved = termios.tcgetattr(stdin)
    tty.setraw(stdin)   # Ctrl+C arrives as a byte: we stop on it instead of sending it
    out = sys.stdout.buffer
    say = lambda s: (out.write(('\r\n[monitor] ' + s + '\r\n').encode()), out.flush())
    say('Ctrl+C stops')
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
            try:
                fd = open_port(path)
            except OSError:
                time.sleep(0.5)
                continue
            say('connected to ' + path)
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
                        out.write(data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'))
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
