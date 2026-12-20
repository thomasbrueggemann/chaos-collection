"""HTTPS and WSS for the phone. Only files found in web/ at start-up are served, from memory.

The page normally talks over one WebSocket. Some Safari versions refuse a WebSocket on a self-signed
certificate although the page itself was accepted; for those the same messages also travel over plain
requests: GET down (one endless response) and POST up (one after the other).
Both directions there use records: 1 byte kind (0 JSON, 1 audio), 4 bytes length (little endian), data.
"""
from __future__ import annotations

import asyncio
import hmac
import json
import secrets
import struct
import time
from pathlib import Path

from aiohttp import WSMsgType, web

WEB = Path(__file__).resolve().parent.parent / "web"
TYPES = {".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".svg": "image/svg+xml",
         ".woff2": "font/woff2", ".png": "image/png", ".webmanifest": "application/manifest+json"}
MAX_MESSAGE = 32 * 1024
MAX_POST = 128 * 1024
MAX_QUEUE = 200                 # about 25 s of audio records; a phone this far behind is gone
HEARTBEAT = 8
HTTP_SILENCE = 8                # an HTTP phone that posted nothing for this long is gone


def load_files():
    files = {}
    for path in sorted(WEB.iterdir()):
        if path.is_file() and not path.is_symlink() and path.suffix in TYPES and not path.name.startswith("."):
            files[path.name] = (TYPES[path.suffix], path.read_bytes())
    return files


class Link:
    """A connected page. Sending never blocks; the queue is bounded."""

    def __init__(self):
        self.queue = asyncio.Queue()
        self.closed = asyncio.Event()
        self.heard_at = time.monotonic()

    def _put(self, kind, data):
        if self.closed.is_set():
            return
        if self.queue.qsize() >= MAX_QUEUE:
            self.close()
            return
        self.queue.put_nowait((kind, data))

    def send_json(self, message):
        self._put(0, json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode())

    def send_audio(self, pcm):
        self._put(1, bytes(pcm))

    def close(self):
        self.closed.set()
        self.queue.put_nowait((None, b""))


def _json(data):
    try:
        message = json.loads(data)
    except (ValueError, RecursionError):
        return None
    return message if isinstance(message, dict) else None


class Web:
    def __init__(self, session):
        self.session = session
        self.token = secrets.token_urlsafe(12)      # 96 random bits, new for every start
        self.hosts = set()
        self.files = load_files()
        self.http_links = {}
        self.on_step = lambda text: None
        self.sockets = set()
        self.app = web.Application(middlewares=[self._guard], client_max_size=MAX_POST)
        base = "/p/{token}"
        self.app.router.add_get(base + "/ws", self._ws)
        self.app.router.add_get(base + "/ping", self._ping)
        self.app.router.add_get(base + "/down", self._down)
        self.app.router.add_post(base + "/up", self._up)
        self.app.router.add_get(base + "/{name:[A-Za-z0-9_.-]*}", self._file)

    def set_address(self, address, port):
        self.hosts = {f"{h}:{port}" for h in (address, "127.0.0.1", "localhost") if h}

    def url(self, address, port):
        return f"https://{address}:{port}/p/{self.token}/"

    @web.middleware
    async def _guard(self, request, handler):
        host = request.headers.get("Host", "")
        given = request.match_info.get("token", "")
        allowed = (host in self.hosts and request.match_info.http_exception is None
                   and hmac.compare_digest(given.encode(errors="replace"), self.token.encode()))
        origin = request.headers.get("Origin")
        if origin is not None and origin != f"https://{host}":
            allowed = False
        if not allowed:
            self.on_step("a device asked for a wrong or old address: scan the newest code")
            return self._dress(web.Response(status=404, text="Nothing here. Scan the code in the game.\n"), host)
        response = await handler(request)
        if not response.prepared:
            self._dress(response, host)
        return response

    @staticmethod
    def _dress(response, host):
        response.headers.update({
            "Cache-Control": "no-store",
            "X-Content-Type-Options": "nosniff",
            "Referrer-Policy": "no-referrer",
            "X-Frame-Options": "DENY",
            "Cross-Origin-Resource-Policy": "same-origin",
            "Permissions-Policy": "microphone=(self), screen-wake-lock=(self), camera=(self), geolocation=()",
            "Server": "phone",
        })
        if "\n" not in host and " " not in host and ";" not in host:
            response.headers["Content-Security-Policy"] = (
                f"default-src 'none'; script-src 'self'; style-src 'self'; font-src 'self'; "
                f"img-src 'self' data:; media-src 'self' blob:; connect-src 'self' wss://{host}; "
                f"worker-src 'self'; manifest-src 'self'; base-uri 'none'; form-action 'none'; frame-ancestors 'none'")
        return response

    async def _file(self, request):
        found = self.files.get(request.match_info["name"] or "index.html")
        if not found:
            return web.Response(status=404, text="Nothing here.\n")
        kind, body = found
        self.on_step("step 2: the page was opened")
        return web.Response(body=body, content_type=kind, charset="utf-8" if kind.startswith("text/") else None)

    async def _ping(self, request):
        return web.json_response({"ok": True})

    # ------------------------------------------------------------ WebSocket
    async def _ws(self, request):
        ws = web.WebSocketResponse(heartbeat=HEARTBEAT, max_msg_size=MAX_MESSAGE, compress=False, timeout=2)
        await ws.prepare(request)
        link = Link()
        self.sockets.add(link)
        writer = asyncio.create_task(self._ws_writer(ws, link))
        try:
            first = await ws.receive(timeout=10)
            hello = _json(first.data) if first.type == WSMsgType.TEXT else None
            if not hello or hello.get("t") != "hello":
                return ws
            if not self.session.attach(link, hello):
                link.send_json({"t": "busy"})
                await asyncio.sleep(0.5)
                return ws
            async for message in ws:
                if message.type == WSMsgType.BINARY:
                    self.session.audio_from_page(link, message.data)
                elif message.type == WSMsgType.TEXT:
                    parsed = _json(message.data)
                    if parsed:
                        self.session.from_page(link, parsed)
        except asyncio.TimeoutError:
            pass
        finally:
            link.close()
            self.sockets.discard(link)
            self.session.detach(link)
            writer.cancel()
            await ws.close()
        return ws

    @staticmethod
    async def _ws_writer(ws, link):
        try:
            while True:
                kind, data = await link.queue.get()
                if kind is None:
                    await ws.close()
                    return
                if kind == 1:
                    await ws.send_bytes(data)
                else:
                    await ws.send_str(data.decode())
        except (ConnectionError, RuntimeError):
            link.close()

    # ------------------------------------------------------------ plain requests
    async def _down(self, request):
        key = request.query.get("k", "")
        hello = _json(request.headers.get("X-Hello", ""))
        if not 16 <= len(key) <= 64 or not hello or len(self.http_links) >= 4:
            return web.Response(status=400)
        link = Link()
        response = web.StreamResponse()
        response.content_type = "application/octet-stream"
        self._dress(response, request.headers.get("Host", ""))
        await response.prepare(request)
        self.http_links[key] = link

        async def record(kind, data):
            await response.write(struct.pack("<BI", kind, len(data)) + data)

        try:
            if not self.session.attach(link, hello):
                await record(0, b'{"t":"busy"}')
                return response
            while True:
                try:
                    kind, data = await asyncio.wait_for(link.queue.get(), 2)
                except asyncio.TimeoutError:
                    if time.monotonic() - link.heard_at > HTTP_SILENCE:
                        break
                    kind, data = 0, b'{"t":"beat"}'
                if kind is None:
                    break
                await record(kind, data)
        except (ConnectionError, RuntimeError):
            pass
        finally:
            link.close()
            self.http_links.pop(key, None)
            self.session.detach(link)
        return response

    async def _up(self, request):
        link = self.http_links.get(request.query.get("k", ""))
        if link is None:
            return web.Response(status=410)
        body = memoryview(await request.read())
        at = 0
        while at + 5 <= len(body):
            kind, size = struct.unpack_from("<BI", body, at)
            at += 5
            if size > MAX_MESSAGE or at + size > len(body):
                return web.Response(status=400)
            if kind == 1:
                self.session.audio_from_page(link, body[at:at + size])
            elif kind == 0:
                parsed = _json(bytes(body[at:at + size]))
                if parsed:
                    self.session.from_page(link, parsed)
            at += size
        link.heard_at = time.monotonic()
        return web.Response(status=204)
