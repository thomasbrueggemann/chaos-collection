#!/usr/bin/env python3
"""Test calls to a real phone, without playing the game.

    ./testcall.sh                 scan the code, then the characters call one after another
    ./testcall.sh --here          no phone: the phone screen opens in a window on this Mac
    ./testcall.sh --who grandma   only calls from one character (part of the name is enough)
    ./testcall.sh --list          who can call

Shows what the character says and which answer was understood. Nothing is recorded or saved."""
import argparse
import base64
import hashlib
import os
import pathlib
import queue
import random
import signal
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE / "tests/server"), str(HERE / "tests/engine")]
sys.dont_write_bytecode = True
from fake_game import Game, draw_qr  # noqa: E402
from game_situations import load  # noqa: E402

CHROME = pathlib.Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
STAGES = {"install": "installing", "download": "fetching the voice", "load": "loading the voice", "warmup": "waking up the voice"}


def picture(rows, path, cell=14):
    """The code as a PNG, because some terminals stretch it."""
    size = len(rows) + 8
    cells = ["0" * size] * 4 + [f"0000{r}0000" for r in rows] + ["0" * size] * 4
    raw = b"".join((b"\0" + b"".join((b"\0" if c == "1" else b"\xff") * cell for c in row)) * cell for row in cells)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    side = size * cell
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 0, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def window(url, profile):
    """The phone screen in a phone-sized Chrome window with a throw-away profile that trusts only our own certificate."""
    parts = urllib.parse.urlsplit(url)
    url = parts._replace(netloc=f"127.0.0.1:{parts.port}").geturl()
    data = pathlib.Path(os.environ.get("CHAOS_PHONE_DATA") or
                        pathlib.Path.home() / "Library/Application Support/ChaosCollection/phone")
    if CHROME.exists():
        key = None
        for cert in (data / "tls").glob("*"):
            public = subprocess.run(["openssl", "x509", "-in", str(cert), "-pubkey", "-noout"], capture_output=True)
            if public.returncode == 0:
                der = subprocess.run(["openssl", "pkey", "-pubin", "-outform", "der"], input=public.stdout, capture_output=True)
                key = base64.b64encode(hashlib.sha256(der.stdout).digest()).decode()
        if key:
            return subprocess.Popen([str(CHROME), f"--app={url}", f"--user-data-dir={profile}", "--window-size=420,900",
                                     "--no-first-run", "--no-default-browser-check", "--disable-sync",
                                     f"--ignore-certificate-errors-spki-list={key}"],
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run(["open", url], check=False)
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--who", default="")
    parser.add_argument("--here", action="store_true", help="no phone: use a window on this Mac")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--fake", action="store_true", help="babbling stand-in voice")
    parser.add_argument("--no-open", action="store_true", help="do not open the code as a picture")
    parser.add_argument("--calls", type=int, default=0, help="stop after so many calls without asking")
    options = parser.parse_args()
    calls = [c for c in load().values() if options.who.lower() in (c["name"] + " " + c["character"]).lower()]
    if options.list or not calls:
        print("Who can call: " + ", ".join(sorted({c["name"] for c in load().values()})))
        return 0 if options.list else 1
    if not options.who:
        random.shuffle(calls)

    events, shown = queue.Queue(), {"setup": "", "phone": False, "window": None}

    def see(message):
        kind = message["t"]
        if kind == "say":
            print(message["text"], end="", flush=True)
        elif kind == "setup":
            text = f"{STAGES.get(message['stage'], message['stage'])} {message['fraction']:.0%}"
            if text != shown["setup"]:
                shown["setup"] = text
                print(f"\r  Getting ready: {text}        ", end="", flush=True)
        elif kind == "qr" and options.here:
            if not shown["window"]:
                print("\nA phone window opens on this Mac. Click the green button and allow the microphone."
                      "\nHeadphones help: otherwise the character may hear itself.\n")
                shown["window"] = window(message["url"], folder / "chrome") or True
        elif kind == "qr":
            print()
            draw_qr(message["rows"])
            print("\nOr type this address on the phone:", message["url"])
            print("\n1. Scan the code (phone and Mac on the same Wi-Fi).\n2. The phone warns you: tap Details or Advanced, then visit"
                  " the page anyway.\n3. Tap the green button and allow the microphone.\n")
            if not options.no_open:
                file = folder / "scan-me.png"
                picture(message["rows"], file)
                subprocess.run(["open", str(file)], check=False)
        elif kind != "mouth":
            events.put(message)

    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    with tempfile.TemporaryDirectory(prefix="chaos-testcall-", ignore_cleanup_errors=True) as name:
        folder = pathlib.Path(name)
        game = Game(["--fake"] if options.fake else [], {"CHAOS_PHONE_STEPS": "1"}, quiet=False, on_message=see)
        ended = threading.Event()

        def wait(*kinds, seconds=3600.0):
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                try:
                    message = events.get(timeout=0.5)
                except queue.Empty:
                    if game.process.poll() is not None:
                        raise ConnectionError("the phone server stopped") from None
                    continue
                if message["t"] == "error":
                    print("\n  Problem:", message.get("message") or message.get("code"))
                elif message["t"] == "phone" and message["connected"] != shown["phone"]:
                    shown["phone"] = message["connected"]
                    print("\n  The phone is connected." if message["connected"] else "\n  The phone is gone. Open the page again.")
                if message["t"] in kinds:
                    return message
            raise TimeoutError
        try:
            wait("ready")
            print("\n  Everything is ready. Your phone rings in 3 seconds.")
            time.sleep(3)
            number = 0
            while not ended.is_set():
                call = calls[number % len(calls)]
                number += 1
                current = game.ring(0, **{k: v for k, v in call.items() if k not in ("t", "id")})
                labels = {o["id"]: o["label"]["en"] for o in call["options"]}
                print(f"\n{call['name']} is calling. Choices: {' / '.join(labels.values())}")
                rung = time.monotonic()
                message = wait("answered", "missed")
                if message["t"] == "missed":
                    why = "The phone is not ready: is the page open and the screen on?" if time.monotonic() - rung < 1 else "Nobody picked up."
                    print("  " + why)
                else:
                    picked = time.monotonic()
                    print("  ", end="")
                    message = wait("result")
                    option = message.get("option")
                    how = {"voice": f"understood by voice, {message.get('confidence', 0):.0%} sure", "button": "tapped on the phone"}
                    print(f"\n  -> {labels[option]} ({how.get(message.get('by'), '')})" if option else "\n  -> No answer was understood.",
                          f"  Call: {time.monotonic() - picked:.0f} s")
                    game.send(t="outcome", id=current, text={"en": labels.get(option, "It was only a test!")})
                if options.calls and number >= options.calls:
                    break
                if not options.calls and input("\nEnter = next call, q = stop: ").strip().lower().startswith("q"):
                    break
                if options.calls:
                    time.sleep(4)
        except (KeyboardInterrupt, EOFError):
            print()
        except (ConnectionError, OSError) as problem:
            print("\n  Stopped:", problem)
            return 1
        finally:
            try:
                game.send(t="quit")
            except OSError:
                pass
            game.close()
            if isinstance(shown["window"], subprocess.Popen):
                shown["window"].terminate()
                try:
                    shown["window"].wait(5)
                except subprocess.TimeoutExpired:
                    shown["window"].kill()
                time.sleep(0.5)
    return 0


if __name__ == "__main__":
    sys.exit(main())
