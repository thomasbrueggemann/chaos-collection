"""python -m server [--fake] [--port N] [--host IP]   (normally through phone/start.sh)"""
from __future__ import annotations

import argparse
import asyncio
import logging
import os
import signal
import sys
from pathlib import Path

from aiohttp import web

from . import net
from .control import Control
from .session import Session
from .voice import Voice
from .web import Web

HELLO_TIMEOUT = 30             # no game within this time: quit


def log(text):
    print(f"[phone] {text}", file=sys.stderr, flush=True)


async def serve(options):
    loop = asyncio.get_running_loop()
    stop = asyncio.Event()
    for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        loop.add_signal_handler(number, stop.set)

    data = Path(os.environ.get("CHAOS_PHONE_DATA") or
                Path.home() / "Library/Application Support/ChaosCollection/phone")
    data.mkdir(parents=True, exist_ok=True)

    address = options.host or net.lan_address()
    listener = net.open_port(address, options.port)
    if listener is None:
        log("no free port")
        return 4
    port = listener.getsockname()[1]
    cert, key = await asyncio.to_thread(net.ensure_certificate, data / "tls", address or "127.0.0.1")
    tls = net.tls_context(cert, key)

    voice = Voice(options.fake, data, None)
    session = Session(voice, lambda message: control.send(message))
    site = Web(session)
    site.set_address(address, port)

    def qr():
        if not address:
            return {"t": "error", "code": "no_network", "message": "This computer is not on a network"}
        url = site.url(address, port)
        rows = net.qr_rows(url)
        return {"t": "qr", "url": url, "size": len(rows), "rows": rows}

    def on_hello():
        control.send(qr())
        session.game_connected()

    def on_message(message):
        if message.get("t") == "quit":
            stop.set()
        else:
            session.from_game(message)

    control = Control(on_message, on_hello, stop.set)
    await control.start()

    if os.environ.get("CHAOS_PHONE_STEPS"):     # testcall.py: which step did the phone reach? No addresses, no content.
        told = set()

        def step(text):
            if text not in told:
                told.add(text)
                log(text)
        tls.sni_callback = lambda *_: step("step 1: a device reached this Mac (it now shows the certificate warning)")
        site.on_step = step

    # access_log=None: the address contains the token, and nobody needs a list of requests
    runner = web.AppRunner(site.app, access_log=None, handle_signals=False)
    await runner.setup()
    await web.SockSite(runner, listener, ssl_context=tls).start()

    print(f"CONTROL {control.port} {control.secret}", flush=True)
    log(f"listening on port {port}" + (" (fake voice)" if options.fake else ""))

    async def watch():
        """Quits with the game, whatever way it went; follows the computer to another network."""
        nonlocal address
        parent = int(os.environ.get("CHAOS_PHONE_PARENT") or os.getppid())
        waited = 0
        while True:
            await asyncio.sleep(1)
            waited += 1
            if os.getppid() != parent:
                log("the game is gone")
                break
            if not control.connected and waited > HELLO_TIMEOUT:
                log("no game connected")
                break
            if waited % 5 == 0 and not options.host:
                current = await asyncio.to_thread(net.lan_address)
                if current != address and session.link is None:
                    address = current
                    if address:
                        files = await asyncio.to_thread(net.ensure_certificate, data / "tls", address)
                        tls.load_cert_chain(*files)
                        site.set_address(address, port)
                    control.send(qr())
        stop.set()

    watcher = asyncio.create_task(watch())
    await stop.wait()
    watcher.cancel()
    await session.stop()
    await control.stop()
    try:
        await asyncio.wait_for(runner.cleanup(), 2)
    except asyncio.TimeoutError:
        pass
    return 0


def main():
    parser = argparse.ArgumentParser(prog="phone")
    parser.add_argument("--fake", action="store_true", help="use the stand-in voice, no downloads")
    parser.add_argument("--port", type=int, default=net.DEFAULT_PORT)
    parser.add_argument("--host", help="address to show in the QR code (default: found automatically)")
    options = parser.parse_args()
    # asyncio and aiohttp would otherwise print request lines and data in error reports
    logging.basicConfig(stream=sys.stderr, level=logging.ERROR, format="[phone] %(name)s: %(levelname)s")
    # not asyncio.run(): it would wait for a model's worker threads, and so would a normal exit
    code = asyncio.new_event_loop().run_until_complete(serve(options))
    sys.stdout.flush()
    sys.stderr.flush()
    os._exit(code)


if __name__ == "__main__":
    main()
