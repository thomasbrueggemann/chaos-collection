#!/usr/bin/env python3
"""A game without the game: starts phone/start.sh, speaks the control protocol, and rings the phone.

    python3 phone/tests/server/fake_game.py --fake              stand-in voice
    python3 phone/tests/server/fake_game.py                     real voice (downloads the model)
    ... --script "wait ready; sleep 2; ring 1; wait result; outcome 1 The duck is fine; sleep 3; quit"

Without --script it reads commands from the keyboard:
    ring [1-3]   cancel   outcome TEXT   quit
Needs nothing but Python. The QR code is drawn in the terminal.
"""
import argparse
import json
import os
import pathlib
import queue
import shlex
import socket
import subprocess
import sys
import threading
import time

START = pathlib.Path(__file__).resolve().parents[2] / "start.sh"

SITUATIONS = [
    {"character": "neighbor_bin", "name": "Mister Morning", "color": "#fadc9c", "situation": "stuck_in_bin",
     "opening": {"en": "Hello? It is me. I am in a bin. Head first. Shall we call an ambulance?"},
     "options": [
         {"id": "ambulance", "icon": "🚑", "label": {"en": "Ambulance!"},
          "hints": {"en": ["yes", "ambulance", "doctor"]}},
         {"id": "pull", "icon": "💪", "label": {"en": "Pull him out"},
          "hints": {"en": ["pull", "no"]}},
         {"id": "straw", "icon": "🥤", "label": {"en": "Give him a straw"},
          "hints": {"en": ["straw", "drink"]}}],
     "facts": "A neighbour is stuck in a bin. He is fine, only embarrassed.", "ring_seconds": 20},
    {"character": "gary", "name": "GARY-9000", "color": "#8cffdc", "situation": "gary_bored",
     "opening": {"en": "This is Gary. The truck. I want a nickname. Duck or king?"},
     "options": [
         {"id": "duck", "icon": "🦆", "label": {"en": "Duck"}, "hints": {"en": ["duck"]}},
         {"id": "king", "icon": "👑", "label": {"en": "King"}, "hints": {"en": ["king"]}}],
     "facts": "Gary is the truck's autopilot.", "ring_seconds": 20},
    {"character": "raccoon", "name": "???", "color": "#9696a5", "situation": "raccoon_pizza",
     "opening": {"en": "Chrrr? Chitter chrrr?"},
     "options": [
         {"id": "pizza", "icon": "🍕", "label": {"en": "Pizza"}, "hints": {"en": ["pizza"]}},
         {"id": "sock", "icon": "🧦", "label": {"en": "Old sock"}, "hints": {"en": ["sock"]}},
         {"id": "party", "icon": "🎉", "label": {"en": "Party"}, "hints": {"en": ["party"]}}],
     "facts": "A raccoon has a phone. Nobody knows why.", "ring_seconds": 20},
]


class Game:
    """Also used by the tests."""

    def __init__(self, arguments=(), environment=None, quiet=True, on_message=None, command=None):
        self.process = subprocess.Popen([str(START), *arguments] if command is None else command,
                                        stdout=subprocess.PIPE, stdin=subprocess.DEVNULL,
                                        stderr=subprocess.DEVNULL if quiet else None, text=True,
                                        env={**os.environ, **(environment or {})})
        line = self.process.stdout.readline().split()
        if len(line) != 3 or line[0] != "CONTROL":
            raise RuntimeError(f"server did not start (exit code {self.process.wait(5)})")
        self.port, self.secret = int(line[1]), line[2]
        self.log, self.inbox, self.number = [], queue.Queue(), 0
        self.on_message = on_message
        self.socket = socket.create_connection(("127.0.0.1", self.port))
        self.send(t="hello", secret=self.secret)
        threading.Thread(target=self._read, daemon=True).start()

    def send(self, **message):
        self.socket.sendall(json.dumps(message).encode() + b"\n")

    def _read(self):
        try:
            for line in self.socket.makefile(encoding="utf-8"):
                message = json.loads(line)
                self.log.append((time.monotonic(), message))
                self.inbox.put(message)
                if self.on_message:
                    self.on_message(message)
        except (OSError, ValueError):
            pass
        self.inbox.put(None)

    def wait(self, kind, seconds=10, **fields):
        """The next message of this kind (others are dropped)."""
        end = time.monotonic() + seconds
        while True:
            try:
                message = self.inbox.get(timeout=max(0.001, end - time.monotonic()))
            except queue.Empty:
                raise TimeoutError(f"no {kind} {fields}; last: {[m for _, m in self.log[-4:]]}") from None
            if message is None:
                raise ConnectionError("the server closed the connection")
            if message["t"] == kind and all(message.get(k) == v for k, v in fields.items()):
                return message

    def ring(self, which=0, **changes):
        self.number += 1
        self.send(t="ring", id=self.number, **{**SITUATIONS[which], **changes})
        return self.number

    def close(self):
        try:
            self.socket.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.socket.close()
        try:
            return self.process.wait(8)
        except subprocess.TimeoutExpired:
            self.process.kill()
            raise


def draw_qr(rows):
    rows = ["0" * (len(rows) + 4)] * 2 + [f"00{r}00" for r in rows] + ["0" * (len(rows) + 4)] * 2
    if len(rows) % 2:
        rows.append("0" * len(rows[0]))
    glyph = {"00": "█", "01": "▀", "10": "▄", "11": " "}        # dark modules are left empty: white on black
    for top, bottom in zip(rows[::2], rows[1::2]):
        print("\033[97;40m" + "".join(glyph[a + b] for a, b in zip(top, bottom)) + "\033[0m")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--fake", action="store_true")
    parser.add_argument("--port", default="8765")
    parser.add_argument("--script")
    options = parser.parse_args()
    mouth = [0]

    def show(message):
        kind = message["t"]
        if kind == "mouth":
            mouth[0] += 1
        elif kind == "qr":
            draw_qr(message["rows"])
            print(message["url"])
        elif kind == "setup":
            print(f"setup: {message['stage']} {message['fraction']:.0%} {message['detail']}")
        else:
            print(json.dumps(message, ensure_ascii=False))

    game = Game([*(["--fake"] if options.fake else []), "--port", options.port], quiet=False, on_message=show)
    commands = options.script.split(";") if options.script else sys.stdin
    if not options.script:
        print("commands: ring [1-3], cancel, outcome TEXT, quit")
    try:
        for command in commands:
            words = shlex.split(command)
            if not words:
                continue
            verb, rest = words[0], words[1:]
            if verb == "ring":
                game.ring((int(rest[0]) - 1) % len(SITUATIONS) if rest else 0)
            elif verb == "cancel":
                game.send(t="cancel", id=game.number)
            elif verb == "outcome":
                text = " ".join(rest) or "Everybody is fine."
                game.send(t="outcome", id=game.number, text={"en": text})
            elif verb == "sleep":
                time.sleep(float(rest[0]))
            elif verb == "wait":
                game.wait(rest[0], 3600)
            elif verb == "quit":
                game.send(t="quit")
                break
            else:
                print("unknown command:", verb)
    except (KeyboardInterrupt, ConnectionError):
        pass
    print(f"({mouth[0]} mouth messages) server exit code:", game.close())


if __name__ == "__main__":
    main()
