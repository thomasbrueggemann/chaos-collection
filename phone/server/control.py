"""The game's side: newline-delimited JSON on 127.0.0.1. One game, known by the secret on our stdout."""
from __future__ import annotations

import asyncio
import hmac
import json
import secrets

MAX_LINE = 64 * 1024


class Control:
    def __init__(self, on_message, on_hello, on_closed):
        self.secret = secrets.token_urlsafe(24)
        self._on_message, self._on_hello, self._on_closed = on_message, on_hello, on_closed
        self._writer = None
        self._server = None
        self.port = 0

    @property
    def connected(self):
        return self._writer is not None

    async def start(self):
        self._server = await asyncio.start_server(self._serve, "127.0.0.1", 0, limit=MAX_LINE)
        self.port = self._server.sockets[0].getsockname()[1]

    def send(self, message: dict):
        writer = self._writer
        if writer is None or writer.is_closing():
            return
        # A game that stopped reading must not fill our memory.
        if writer.transport.get_write_buffer_size() > 1024 * 1024:
            writer.transport.abort()
            return
        writer.write(json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode() + b"\n")

    async def _read(self, reader):
        """The next message as a dict, None at the end. Broken lines are skipped."""
        while True:
            try:
                line = await reader.readline()
            except ValueError:
                continue                        # longer than MAX_LINE, dropped by the reader
            except (ConnectionError, OSError):
                return None
            if not line:
                return None
            try:
                message = json.loads(line)
            except (ValueError, RecursionError):
                continue
            if isinstance(message, dict):
                return message

    async def _serve(self, reader, writer):
        try:
            try:
                hello = await asyncio.wait_for(self._read(reader), 5)
            except asyncio.TimeoutError:
                return
            given = hello.get("secret") if hello and hello.get("t") == "hello" else None
            if not isinstance(given, str) or not hmac.compare_digest(given.encode(), self.secret.encode()):
                return
            if self._writer is not None:
                return                          # one game only
            self._writer = writer
            self._on_hello()
            while (message := await self._read(reader)) is not None:
                self._on_message(message)
        except asyncio.CancelledError:
            pass
        finally:
            mine = self._writer is writer
            writer.close()
            if mine:
                self._writer = None
                self._on_closed()

    async def stop(self):
        if self._writer:
            try:
                await asyncio.wait_for(self._writer.drain(), 1)
            except (asyncio.TimeoutError, ConnectionError, OSError):
                pass
            self._writer.close()
        if self._server:
            self._server.close()
