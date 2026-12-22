"""Server tests with the stand-in voice: python -m unittest test_server   (in the private venv, from this directory)"""
import asyncio
import contextlib
import io
import json
import os
import pathlib
import signal
import socket
import ssl
import stat
import struct
import subprocess
import sys
import tempfile
import time
import unittest

import aiohttp

from fake_game import Game, START

sys.path.insert(0, str(START.parent))
from server import net                                      # noqa: E402
from server.session import Session                          # noqa: E402

FAST = {"CHAOS_PHONE_FAKE_DELAY": "0.4", "CHAOS_PHONE_FAKE_SPEED": "1"}
CLIENT = "a" * 32
DATA = pathlib.Path(os.environ.get("CHAOS_PHONE_DATA") or pathlib.Path.home() / "Library/Application Support/ChaosCollection/phone")


def alive(pid):
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False


class Phone:
    """A page without a browser."""

    def __init__(self, http, url, socket):
        self.http, self.url, self.socket, self.audio, self.texts = http, url, socket, b"", []

    async def send(self, **message):
        await self.socket.send_json(message)

    async def wait(self, kind, seconds=8):
        async with asyncio.timeout(seconds):
            async for message in self.socket:
                if message.type == aiohttp.WSMsgType.BINARY:
                    self.audio += message.data
                elif message.type == aiohttp.WSMsgType.TEXT:
                    data = json.loads(message.data)
                    self.texts.append(data)
                    if data["t"] == kind:
                        return data
        raise ConnectionError(f"closed while waiting for {kind}: {self.texts[-5:]}")


class PlannedCallTest(unittest.IsolatedAsyncioTestCase):
    """prepare/unprepare on their way to the engine, without any network."""

    class Voice:
        engine = None

        async def prepare(self):
            self.engine = self.next

    def session(self, engine):
        voice = self.Voice()
        voice.next, self.told = engine, []
        return Session(voice, self.told.append)

    class Plain:
        def __init__(self):
            self.heard = []

        def prepare_call(self, message):
            self.heard.append(("prepare", message))

        def cancel_prepared(self, number):
            self.heard.append(("cancel", number))

    class Async(Plain):
        async def prepare_call(self, message):
            await asyncio.sleep(0)
            self.heard.append(("prepare", message))

    class Broken:
        def prepare_call(self, message):
            raise ValueError("secret line")

    @staticmethod
    def plan(number=5, **more):
        return {"t": "prepare", "id": number, "character": "gary", "options": [], "context": {"facts": ["a", 3, "b" * 999] + ["c"] * 20}, **more}

    async def test_forwarded(self):
        for engine in (self.Plain(), self.Async()):
            session = self.session(engine)
            await session._prepare()
            session.from_game(self.plan())
            session.from_game({"t": "unprepare", "id": 4})          # not the one that is planned
            await asyncio.sleep(0.02)
            session.from_game({"t": "unprepare", "id": 5})
            await asyncio.sleep(0.02)
            self.assertEqual([kind for kind, _ in engine.heard], ["prepare", "cancel"])
            facts = engine.heard[0][1]["context"]["facts"]
            self.assertEqual((len(facts), len(facts[1]), engine.heard[1][1]), (12, 200, 5))

    async def test_planned_before_the_voice_is_ready(self):
        engine = self.Plain()
        session = self.session(engine)
        session.from_game(self.plan())
        await session._prepare()
        await asyncio.sleep(0.02)
        self.assertEqual([kind for kind, _ in engine.heard], ["prepare"])

    async def test_engine_without_or_with_broken_methods(self):
        for engine in (object(), self.Broken()):
            session = self.session(engine)
            await session._prepare()
            noise = io.StringIO()
            with contextlib.redirect_stderr(noise):
                for message in (self.plan(), self.plan(context=7), {"t": "prepare", "id": "x"}, {"t": "unprepare"}, {"t": "unprepare", "id": 5}):
                    session.from_game(message)
                await asyncio.sleep(0.02)
            self.assertNotIn("secret", noise.getvalue())


class ServerTest(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.games, self.http = [], aiohttp.ClientSession(connector=aiohttp.TCPConnector(ssl=False))

    async def asyncTearDown(self):
        await self.http.close()
        for game in self.games:
            with contextlib.suppress(Exception):
                game.close()

    async def game(self, *arguments, **environment):
        game = await asyncio.to_thread(Game, ["--fake", *arguments], {**FAST, **environment})
        self.games.append(game)
        game.url = (await self.hear(game, "qr"))["url"]
        return game

    @staticmethod
    async def hear(game, kind, seconds=10, **fields):
        return await asyncio.to_thread(game.wait, kind, seconds, **fields)

    async def phone(self, game, client=CLIENT, **hello):
        ws = await self.http.ws_connect(game.url.replace("https:", "wss:") + "ws")
        phone = Phone(self.http, game.url, ws)
        await phone.send(t="hello", client=client, **{"lang": "de", "armed": True, **hello})
        return phone

    async def ready(self, **environment):
        game = await self.game(**environment)
        phone = await self.phone(game)
        await self.hear(game, "ready")
        return game, phone

    # ------------------------------------------------------------ protocol
    async def test_qr_matches_url(self):
        game = await self.game()
        qr = next(m for _, m in game.log if m["t"] == "qr")
        self.assertEqual(len(qr["rows"]), qr["size"])
        self.assertTrue(all(len(r) == qr["size"] and set(r) <= {"0", "1"} for r in qr["rows"]))
        self.assertEqual(qr["rows"], net.qr_rows(qr["url"]))

    async def test_setup_then_ready_needs_a_tap(self):
        game = await self.game()
        phone = await self.phone(game, armed=False)
        self.assertEqual((await self.hear(game, "phone", connected=True))["lang"], "en")
        await self.hear(game, "setup", stage="warmup")
        await phone.wait("ready")
        await asyncio.sleep(0.3)
        self.assertFalse([m for _, m in game.log if m["t"] == "ready"])
        await phone.send(t="armed", mic=True)
        await self.hear(game, "ready")

    async def test_whole_call(self):
        game, phone = await self.ready()
        number = game.ring(0)
        ring = await phone.wait("ring")
        self.assertEqual((ring["id"], ring["character"], len(ring["options"])), (number, "neighbor_bin", 3))
        self.assertNotIn("facts", ring)
        self.assertNotIn("hints", ring["options"][0])
        await phone.send(t="answer", id=number)
        await self.hear(game, "answered", id=number)
        await phone.socket.send_bytes(b"\0\0" * 480)
        await phone.wait("decision")
        self.assertEqual((await phone.wait("ended"))["why"], "end")
        result = await self.hear(game, "result")
        self.assertEqual((result["option"], result["by"]), ("ambulance", "voice"))
        self.assertGreater(result["confidence"], 0.5)
        self.assertGreater(len(phone.audio), 48000)
        self.assertTrue([m for _, m in game.log if m["t"] == "say"])
        mouths = [at for at, m in game.log if m["t"] == "mouth"]
        self.assertLess(len(mouths) / max(0.5, mouths[-1] - mouths[0]), 20)
        await asyncio.sleep(0.5)
        self.assertEqual(sum(m["t"] == "result" for _, m in game.log), 1)
        game.send(t="outcome", id=number, text={"en": "ok"})
        self.assertEqual((await phone.wait("outcome"))["text"], "ok")

    async def test_gadgets_and_mini_games(self):
        game, phone = await self.ready()
        await phone.send(t="gadget", id="honk")                         # the game has not asked for help yet
        game.send(t="play", mode="street", energy=3, wait=False, secret="x")
        self.assertEqual(await phone.wait("play"), {"t": "play", "mode": "street", "energy": 3, "wait": False})
        for name in ("explode", 7, None, "rain", "rain", "rain"):
            await phone.send(t="gadget", id=name)
        await phone.send(t="pad", x=1, y=1, a=True)                     # no mini game
        self.assertEqual((await self.hear(game, "gadget"))["id"], "rain")
        await asyncio.sleep(0.3)
        self.assertEqual([m["id"] for _, m in game.log if m["t"] == "gadget"], ["rain"])      # one at a time
        self.assertFalse([m for _, m in game.log if m["t"] == "pad"])
        game.send(t="play", mode="mini", game=1, name="N" * 99, rule=5, button="GO", phase="nonsense", place=77, score="x", item="bomb")
        play = await phone.wait("play")
        self.assertEqual((len(play["name"]), play["rule"], play["phase"], play["place"], play["score"], play["item"], play["hot"]), (40, "", "play", 4, -1, "", False))
        await phone.send(t="pad", x=5, y="up", a="yes")
        self.assertEqual(await self.hear(game, "pad"), {"t": "pad", "x": 1.0, "y": 0.0, "a": False})
        for _ in range(200):
            await phone.send(t="pad", x=0.5, y=-0.5, a=True)
        await asyncio.sleep(0.5)
        self.assertLess(sum(m["t"] == "pad" for _, m in game.log), 60)  # a wild page can't flood the game
        await phone.send(t="gadget", id="honk")
        await asyncio.sleep(0.2)
        self.assertEqual(sum(m["t"] == "gadget" for _, m in game.log), 1)
        game.send(t="play", mode="off")
        self.assertEqual(await phone.wait("play"), {"t": "play", "mode": "off"})

    async def test_announced_call(self):
        game, phone = await self.ready()
        game.send(t="prepare", id=1, character="gary", options=[], context={"facts": ["A goose honked."]})
        game.send(t="unprepare", id=1)
        number = game.ring(0, context={"facts": ["A goose honked."]})
        self.assertNotIn("context", await phone.wait("ring"))
        await phone.send(t="decline", id=number)
        await self.hear(game, "missed", id=number)

    async def test_button_choice_wins(self):
        game, phone = await self.ready(CHAOS_PHONE_FAKE_DELAY="30")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await phone.wait("say")
        await phone.send(t="choose", id=number, option="nonsense")
        await phone.send(t="choose", id=number, option="straw")
        result = await self.hear(game, "result")
        self.assertEqual((result["option"], result["by"], result["confidence"]), ("straw", "button", 1.0))

    async def test_hangup_without_decision(self):
        game, phone = await self.ready(CHAOS_PHONE_FAKE_DELAY="30")
        number = game.ring(1)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await phone.wait("say")
        await phone.send(t="hangup", id=number)
        result = await self.hear(game, "result", 3)
        self.assertEqual((result["option"], result["by"], result["confidence"]), (None, "none", 0.0))

    async def test_missed_declined_cancelled(self):
        game, phone = await self.ready()
        number = game.ring(0, ring_seconds=1)
        await self.hear(game, "missed", 3, id=number)
        self.assertEqual((await phone.wait("ringstop"))["why"], "timeout")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="decline", id=number)
        await self.hear(game, "missed", 3, id=number)
        number = game.ring(0)
        await phone.wait("ring")
        other = game.ring(1)                                # busy with the first one
        await self.hear(game, "missed", 3, id=other)
        game.send(t="cancel", id=number)
        await self.hear(game, "missed", 3, id=number)
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await self.hear(game, "answered")
        game.send(t="cancel", id=number)
        await self.hear(game, "result", 3, id=number)

    async def test_ring_without_phone_is_missed(self):
        game = await self.game()
        await self.hear(game, "missed", 2, id=game.ring(0))

    async def test_lost_phone_decides_nothing(self):
        game, phone = await self.ready(CHAOS_PHONE_FAKE_DELAY="30")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await phone.wait("say")
        await phone.socket.close()
        await self.hear(game, "phone", connected=False)
        result = await self.hear(game, "result", 8)
        self.assertEqual((result["option"], result["by"]), (None, "none"))

    async def test_phone_goes_away_while_ringing(self):
        game, phone = await self.ready()
        number = game.ring(0)
        await phone.wait("ring")
        await phone.socket.close()
        await self.hear(game, "missed", 3, id=number)

    async def test_short_dropout_keeps_the_call(self):
        game, phone = await self.ready(CHAOS_PHONE_FAKE_DELAY="4")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await phone.wait("say")
        await phone.socket.close()
        await self.hear(game, "phone", connected=False)
        phone = await self.phone(game)
        welcome = await phone.wait("welcome")
        self.assertEqual((welcome["call"]["id"], welcome["call"]["state"]), (number, "live"))
        self.assertEqual((await self.hear(game, "result"))["option"], "ambulance")

    async def test_silent_phone_is_dropped(self):
        game, phone = await self.ready(CHAOS_PHONE_FAKE_DELAY="60")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)             # and then nothing more, as if the phone slept
        self.assertEqual((await self.hear(game, "result", 14))["option"], None)

    async def test_odd_input_is_survived(self):
        game, phone = await self.ready()
        game.socket.sendall(b"not json\n[1,2]\n" + b"x" * 200000 + b"\n{\"t\":\"future\"}\n")
        game.send(t="ring")
        game.send(t="ring", id="x")
        game.send(t="ring", id=77, options="no", color="red; url(x)", ring_seconds="soon", name=5)
        ring = await phone.wait("ring")
        self.assertEqual((ring["id"], ring["options"], ring["color"], ring["seconds"]), (77, [], "#ffd93b", 20.0))
        await phone.socket.send_str("{{{")
        await phone.send(t="answer", id=12345)
        await phone.send(t="decline", id=77)
        await self.hear(game, "missed", id=77)

    async def test_english_only(self):
        """Nothing a phone or an older game says changes the language; German texts are dropped, missing ones are no problem."""
        game, phone = await self.ready()                    # says "de" in its hello
        game.send(t="lang", lang="de")
        await phone.send(t="lang", lang="de")
        game.ring(0, options=[{"id": "a", "icon": "x", "label": {"en": "Yes", "de": "Ja"}}, {"id": "b", "label": {"de": "Nein"}},
                              {"id": "c", "label": "Plain"}], opening={"en": "Hi?"})
        ring = await phone.wait("ring")
        self.assertEqual([o["label"] for o in ring["options"]], ["Yes", "", "Plain"])
        self.assertEqual({m["lang"] for _, m in game.log if m["t"] == "phone"}, {"en"})

    # ------------------------------------------------------------ security
    async def test_token_host_origin(self):
        game = await self.game()
        origin = game.url.split("/p/")[0]

        async def status(url, **headers):
            async with self.http.get(url, headers=headers) as answer:
                return answer.status
        self.assertEqual(await status(game.url), 200)
        self.assertEqual(await status(game.url, Origin=origin), 200)
        for url in (origin + "/", origin + "/p/wrong/", origin + "/p/wrong/app.js", origin + "/favicon.ico", game.url[:-2] + "/"):
            self.assertEqual(await status(url), 404, url)
        self.assertEqual(await status(game.url, Host="evil.example"), 404)
        self.assertEqual(await status(game.url, Origin="https://evil.example"), 404)
        for url in (origin + "/p/wrong/ws", game.url + "ws"):
            with self.assertRaises(aiohttp.WSServerHandshakeError):
                await self.http.ws_connect(url, headers={"Origin": "https://evil.example"} if url.startswith(game.url) else {})

    async def test_only_the_page_is_served(self):
        game = await self.game()
        base = game.url.split("/", 3)[2]
        host, port = base.split(":")
        path = "/" + game.url.split("/", 3)[3]
        context = ssl.create_default_context()
        context.check_hostname, context.verify_mode = False, ssl.CERT_NONE
        for name in ("../server/web.py", "..%2fserver%2fweb.py", "%2e%2e/%2e%2e/README.md", "/etc/passwd", "..\\start.sh",
                     "....//start.sh", "index.html%00.js", ".chaos", "tls/key.pem", "__pycache__", "start.sh"):
            reader, writer = await asyncio.open_connection(host, int(port), ssl=context)
            writer.write(f"GET {path}{name} HTTP/1.1\r\nHost: {base}\r\nConnection: close\r\n\r\n".encode())
            answer = await reader.read()
            writer.close()
            self.assertIn(answer.split(b" ")[1], (b"404", b"400"), name)
        async with self.http.get(game.url) as answer:
            self.assertIn("default-src 'none'", answer.headers["Content-Security-Policy"])
            self.assertEqual(answer.headers["Referrer-Policy"], "no-referrer")
            page = await answer.text()
        self.assertNotRegex(page, r"(src|href)=\"(https?:)?//")

    async def test_one_phone_only(self):
        game, phone = await self.ready()
        second = await self.phone(game, client="b" * 32)
        await second.wait("busy")
        again = await self.phone(game)                      # the same phone may come back any time
        await again.wait("welcome")
        number = game.ring(0)
        self.assertEqual((await again.wait("ring"))["id"], number)

    async def test_size_limits(self):
        game = await self.game()
        phone = await self.phone(game)
        await phone.wait("welcome")
        await phone.socket.send_bytes(b"x" * 100000)
        with self.assertRaises(ConnectionError):
            await phone.wait("never", 5)
        async with self.http.post(game.url + "up?k=" + "c" * 32, data=b"x" * 300000) as answer:
            self.assertIn(answer.status, (410, 413))

    async def test_audio_flood_is_dropped(self):
        from server.session import AUDIO_RATE, Session, Call, _clean_ring

        class Voice:
            _on_setup = None

        class Engine:
            got = 0

            def push_audio(self, pcm):
                self.got += len(pcm)

        class FakeLink:
            heard_at = 0
        session = Session(Voice(), lambda m: None)
        session.link = FakeLink()
        session.call = Call({}, _clean_ring({"id": 1}))
        session.call.state, session.call.engine_call = "live", Engine()
        for _ in range(1000):
            session.audio_from_page(session.link, b"\0" * 960)
        self.assertLessEqual(session.call.engine_call.got, 2 * AUDIO_RATE)

    async def test_files_and_logs(self):
        game = await self.game()
        key = DATA / "tls/key.pem"
        self.assertEqual(stat.S_IMODE(key.stat().st_mode), 0o600)
        self.assertEqual(stat.S_IMODE(key.parent.stat().st_mode), 0o700)
        before = {p for p in DATA.rglob("*") if "venv" not in p.parts and "models" not in p.parts and "pycache" not in p.parts}
        phone = await self.phone(game)
        await self.hear(game, "ready")
        number = game.ring(0)
        await phone.wait("ring")
        await phone.send(t="answer", id=number)
        await self.hear(game, "result")
        after = {p for p in DATA.rglob("*") if "venv" not in p.parts and "models" not in p.parts and "pycache" not in p.parts}
        self.assertEqual(before, after)

    async def test_control_needs_the_secret_and_is_local(self):
        process = await asyncio.create_subprocess_exec(str(START), "--fake", stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        try:
            _, port, secret = (await process.stdout.readline()).decode().split()
            for first in (b'{"t":"hello","secret":"wrong"}\n', b'{"t":"ring","id":1}\n', b'{"t":"hello"}\n'):
                reader, writer = await asyncio.open_connection("127.0.0.1", int(port))
                writer.write(first)
                self.assertEqual(await reader.read(), b"")
                writer.close()
            address = net.lan_address()
            if address:
                with socket.socket() as probe:
                    probe.settimeout(1)
                    self.assertNotEqual(probe.connect_ex((address, int(port))), 0)
            reader, writer = await asyncio.open_connection("127.0.0.1", int(port))
            writer.write(json.dumps({"t": "hello", "secret": secret}).encode() + b"\n")
            self.assertEqual(json.loads(await reader.readline())["t"], "qr")
            writer.close()                                  # the game goes: so does the server
            self.assertEqual(await asyncio.wait_for(process.wait(), 8), 0)
        finally:
            if process.returncode is None:
                process.kill()

    # ------------------------------------------------------------ plain requests instead of a WebSocket
    async def test_call_over_plain_requests(self):
        game = await self.game()
        hello = {"X-Hello": json.dumps({"t": "hello", "client": CLIENT, "lang": "en", "armed": True})}
        key = "d" * 32
        record = lambda kind, data: struct.pack("<BI", kind, len(data)) + data

        async def up(*parts):
            async with self.http.post(game.url + "up?k=" + key, data=b"".join(parts)) as answer:
                self.assertEqual(answer.status, 204)
        audio = 0
        async with self.http.get(game.url + "down?k=" + key, headers=hello) as down:
            async def next_record():
                kind, size = struct.unpack("<BI", await down.content.readexactly(5))
                return kind, await down.content.readexactly(size)

            async def until(wanted):
                nonlocal audio
                async with asyncio.timeout(8):
                    while True:
                        kind, data = await next_record()
                        if kind == 1:
                            audio += len(data)
                        elif json.loads(data)["t"] == wanted:
                            return json.loads(data)
            await until("ready")
            number = game.ring(0)
            await until("ring")
            await up(record(0, json.dumps({"t": "answer", "id": number}).encode()), record(1, b"\0\0" * 960))
            await until("decision")
            await until("ended")
        self.assertEqual((await self.hear(game, "result"))["option"], "ambulance")
        self.assertGreater(audio, 24000)

    # ------------------------------------------------------------ lifetime and surroundings
    async def test_quit_message(self):
        game, phone = await self.ready()
        game.send(t="quit")
        await phone.wait("bye")
        self.assertEqual(await asyncio.to_thread(game.process.wait, 5), 0)

    async def test_game_killed(self):
        """A game that dies without saying anything, with the control socket still held open by somebody else."""
        keep = f"import subprocess,sys,time; p=subprocess.Popen([{str(START)!r},'--fake'],stdout=sys.stdout); print('PID',p.pid,flush=True); time.sleep(60)"
        parent = subprocess.Popen([sys.executable, "-c", keep], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        lines = {}
        for _ in range(2):
            words = (await asyncio.to_thread(parent.stdout.readline)).split()
            lines[words[0]] = words[1:]
        pid = int(lines["PID"][0])
        with socket.create_connection(("127.0.0.1", int(lines["CONTROL"][0]))) as control:
            control.sendall(json.dumps({"t": "hello", "secret": lines["CONTROL"][1]}).encode() + b"\n")
            self.assertTrue(alive(pid))
            parent.send_signal(signal.SIGKILL)
            parent.wait()
            end = time.monotonic() + 6
            while alive(pid) and time.monotonic() < end:
                await asyncio.sleep(0.1)
            self.assertFalse(alive(pid))
        parent.stdout.close()

    async def test_port_in_use(self):
        first = await self.game()
        second = await self.game()
        self.assertNotEqual(first.url.split(":")[2].split("/")[0], second.url.split(":")[2].split("/")[0])

    async def test_failed_setup_is_reported_and_can_be_retried(self):
        from server.session import Session

        class Voice:
            fail, _on_setup = True, None

            async def prepare(self):
                if self.fail:
                    problem = RuntimeError("disk is full")
                    problem.code = "disk_full"
                    raise problem
        sent, voice = [], Voice()
        session = Session(voice, sent.append)
        with contextlib.redirect_stderr(None):
            session.start_prepare()
            await session.prepare_task
        self.assertEqual(sent[-1], {"t": "error", "code": "disk_full", "message": "disk is full"})
        voice.fail = False
        session.start_prepare()
        await session.prepare_task
        self.assertTrue(session.ready)
        self.assertIsNone(session.error)


class SmallParts(unittest.TestCase):
    def test_address_choice(self):
        vpn_and_vm = [("bridge100", "192.168.64.1"), ("en0", "192.168.0.52"), ("en5", "169.254.3.3")]
        self.assertEqual(net.pick_address(vpn_and_vm), "192.168.0.52")
        self.assertEqual(net.pick_address([("en7", "169.254.1.1")]), None)
        self.assertEqual(net.pick_address([("bridge100", "192.168.2.1")]), "192.168.2.1")
        self.assertEqual(net.pick_address([]), None)

    def test_certificate(self):
        from cryptography import x509
        with tempfile.TemporaryDirectory() as folder:
            folder = pathlib.Path(folder) / "tls"
            cert, key = net.ensure_certificate(folder, "192.168.1.7")
            first = cert.read_bytes()
            self.assertEqual(stat.S_IMODE(key.stat().st_mode), 0o600)
            net.ensure_certificate(folder, "192.168.1.7")
            self.assertEqual(first, cert.read_bytes())       # kept: the phone already accepted it
            net.ensure_certificate(folder, "10.0.0.3")
            self.assertNotEqual(first, cert.read_bytes())
            names = x509.load_pem_x509_certificate(cert.read_bytes()).extensions.get_extension_for_class(x509.SubjectAlternativeName)
            self.assertIn("10.0.0.3", [str(a) for a in names.value.get_values_for_type(x509.IPAddress)])
            key.write_text("broken")
            net.ensure_certificate(folder, "10.0.0.3")
            net.tls_context(cert, key)


if __name__ == "__main__":
    unittest.main()
