"""One phone, one game, at most one call. Everything runs on the event loop, no locks.

Page messages (JSON text frames; binary frames are s16le mono 24 kHz both ways):
  page -> server  hello{client,armed} armed{mic} answer{id} decline{id} hangup{id} choose{id,option}
                  retry visible{v} stats{buffer} gadget{id} pad{x,y,a}
  server -> page  welcome{ready,setup,error,call,play} play{mode,...} setup ready error ring ringstop{id,why}
                  call{id} say{text} decision{option} wrapup ended{id,why,option} outcome{id,text} busy bye
Audio and words only pass through memory. Nothing here logs them.
"""
from __future__ import annotations

import asyncio
import inspect
import re
import sys
import time

LANG = "en"                # a fixed field of the protocol
HARD_LIMIT = 90            # the engine ends calls itself after 75 s; this is for an engine that doesn't
AFTER_CHOICE = 60          # seconds for the reaction and the chat after a tapped option
LOST_GRACE = 4             # a phone that drops out during a call may come back this fast
SILENT_LIMIT = 5           # the page talks to us every second during a call
TAKEOVER_AFTER = 10        # another phone may take over when the first has been gone this long
AUDIO_RATE = 24000 * 2     # bytes per second
MAX_AUDIO_MESSAGE = 16 * 1024
MOUTH_GAP = 1 / 16
GADGETS = ("honk", "rain", "drop", "disco")
GADGET_GAP = 0.25          # seconds between two buttons
PAD_RATE, PAD_BURST = 40.0, 20.0   # stick messages per second, and in one go


def _text(value, limit=300):
    return value[:limit] if isinstance(value, str) else ""


def _english(value, limit=300):
    """The page gets plain strings: the game is in English only, whatever else a message may carry."""
    return _text(value.get("en") if isinstance(value, dict) else value, limit)


def _clean_ring(message):
    """Only what the page needs, with known types. None if the message is unusable."""
    number = message.get("id")
    if not isinstance(number, int) or isinstance(number, bool):
        return None
    options = []
    raw = message.get("options")
    for option in (raw if isinstance(raw, list) else [])[:4]:
        if isinstance(option, dict) and isinstance(option.get("id"), str) and option["id"]:
            options.append({"id": option["id"][:64], "icon": _text(option.get("icon"), 16),
                            "label": _english(option.get("label"), 80)})
    color = message.get("color")
    if not (isinstance(color, str) and re.fullmatch(r"#[0-9a-fA-F]{6}", color)):
        color = "#ffd93b"
    try:
        seconds = min(120.0, max(1.0, float(message.get("ring_seconds", 20))))
    except (TypeError, ValueError):
        seconds = 20.0
    return {"id": number, "character": _text(message.get("character"), 64), "name": _text(message.get("name"), 64),
            "color": color, "situation": _text(message.get("situation"), 64), "options": options, "seconds": seconds,
            "photo": message.get("photo") is True}


def _clean_play(message):
    """What the phone's buttons are for at the moment: off, helping in the street, or playing along in a mini game."""
    mode = message.get("mode")

    def number(key, low, high):
        value = message.get(key)
        return max(low, min(high, int(value))) if isinstance(value, (int, float)) and value == value and abs(value) < 1e9 else low

    if mode == "street":
        return {"t": "play", "mode": mode, "energy": number("energy", 0, 9), "wait": message.get("wait") is True}
    if mode == "mini":
        phase, item = message.get("phase"), message.get("item")
        return {"t": "play", "mode": mode, "game": number("game", 0, 999), "name": _text(message.get("name"), 40),
                "rule": _text(message.get("rule"), 120), "button": _text(message.get("button"), 24),
                "phase": phase if phase in ("intro", "count", "play", "result") else "play", "place": number("place", 1, 4),
                "score": number("score", -1, 999), "item": item if item in ("turbo", "banana", "horn") else "",
                "hot": message.get("hot") is True, "oops": message.get("oops") is True}
    return {"t": "play", "mode": "off"}


def _axis(value):
    if isinstance(value, bool) or not isinstance(value, (int, float)) or value != value:
        return 0.0
    return round(min(1.0, max(-1.0, float(value))), 3)


def _clean_context(value):
    """At most 12 short facts, whatever arrives."""
    facts = value.get("facts") if isinstance(value, dict) else None
    return {"facts": [fact[:200] for fact in (facts if isinstance(facts, list) else []) if isinstance(fact, str) and fact][:12]}


class Call:
    def __init__(self, message, shown):
        self.message, self.shown, self.id = message, shown, shown["id"]
        self.state = "ringing"                      # ringing -> live -> closing
        self.deadline = time.monotonic() + shown["seconds"]
        self.stop = asyncio.Event()                 # set to end a live call early
        self.why = "end"
        self.engine_call = None
        self.button = None
        self.button_at = 0.0
        self.heard = None                           # option from the engine's decision event
        self.lost = False
        self.started = 0.0
        self.task = None

    def finish(self, why):
        if not self.stop.is_set():
            self.why = why
            self.stop.set()


class Session:
    def __init__(self, voice, to_game):
        self.voice = voice
        voice._on_setup = self._setup_progress
        self._to_game = to_game
        self.link = None
        self.client = None
        self.gone_since = 0.0
        self.armed = False
        self.ready = False
        self.setup = None
        self.error = None
        self.call = None
        self.buffer_ms = 100.0
        self.prepare_task = None
        self.planned = None             # the next call, announced early so that the engine can write its lines
        self._tasks = set()
        self.play = {"t": "play", "mode": "off"}
        self._gadget_at = 0.0
        self._pads, self._pads_at = PAD_BURST, time.monotonic()
        self._mouth_at = 0.0
        self._allowance, self._allowance_at = float(AUDIO_RATE), time.monotonic()

    def _spawn(self, coroutine):
        task = asyncio.create_task(coroutine)
        self._tasks.add(task)
        task.add_done_callback(self._tasks.discard)
        return task

    def _page(self, message):
        if self.link:
            self.link.send_json(message)

    # ------------------------------------------------------------ setup
    def _setup_progress(self, message):
        self.setup = message
        self._to_game(message)
        self._page(message)

    def start_prepare(self):
        if self.ready or (self.prepare_task and not self.prepare_task.done()):
            return
        self.error = None
        self.prepare_task = asyncio.create_task(self._prepare())

    async def _prepare(self):
        try:
            await self.voice.prepare()
        except asyncio.CancelledError:
            raise
        except Exception as problem:
            code = str(getattr(problem, "code", "setup_failed"))[:40]
            print(f"[phone] setup failed: {code}: {problem}", file=sys.stderr)
            self.error = {"t": "error", "code": code, "message": str(problem)[:300]}
            self._to_game(self.error)
            self._page(self.error)
            return
        self.ready = True
        if self.planned:
            self._tell_engine("prepare_call", self.planned)
        self._page({"t": "ready"})
        self._tell_ready()

    def _tell_ready(self):
        # Ready means a call would really work: voice loaded, and the page has been tapped so it can ring.
        if self.ready and self.armed and self.link:
            self._to_game({"t": "ready"})

    def game_connected(self):
        """Everything a game needs to know that arrives late."""
        self._to_game({"t": "phone", "connected": self.link is not None, "lang": LANG})
        if self.error:
            self._to_game(self.error)
        elif self.setup:
            self._to_game(self.setup)
        self._tell_ready()

    # ------------------------------------------------------------ phone connection
    def attach(self, link, hello):
        """Returns False if another phone has the line."""
        client = hello.get("client")
        if not isinstance(client, str) or not 8 <= len(client) <= 64:
            return False
        if self.client and client != self.client:
            if self.link or time.monotonic() - self.gone_since < TAKEOVER_AFTER:
                return False
        if self.link and self.link is not link:
            self.link.close()
        self.client, self.link = client, link
        self.armed = hello.get("armed") is True     # a page that was tapped and only lost the connection
        link.heard_at = time.monotonic()
        call = self.call
        if call and call.lost:
            call.lost = False
        self._page({"t": "welcome", "play": self.play, "ready": self.ready, "setup": self.setup, "error": self.error,
                    "call": None if not call or call.state == "closing" else
                    dict(call.shown, state=call.state, left=max(0, round(call.deadline - time.monotonic(), 1)),
                         elapsed=round(time.monotonic() - call.started, 1) if call.started else 0)})
        self._to_game({"t": "phone", "connected": True, "lang": LANG})
        self._tell_ready()
        self.start_prepare()
        return True

    def detach(self, link):
        if self.link is not link:
            return
        self.link = None
        self.gone_since = time.monotonic()
        self._to_game({"t": "phone", "connected": False, "lang": LANG})
        call = self.call
        if call and call.state == "ringing":
            self._miss(call, "timeout")         # the game gives up on a ringing phone that goes away, so do we
        elif call and call.state == "live":
            call.lost = True
            self._spawn(self._lose(call))

    async def _lose(self, call):
        await asyncio.sleep(LOST_GRACE)
        if call.lost and self.call is call:
            call.finish("lost")

    def from_page(self, link, message):
        if self.link is not link:
            return
        kind, call = message.get("t"), self.call
        link.heard_at = time.monotonic()
        if kind == "armed":
            self.armed = True
            self._tell_ready()
        elif kind == "retry":
            self.start_prepare()
        elif kind == "gadget":
            now = time.monotonic()
            if message.get("id") in GADGETS and self.play["mode"] == "street" and not call and now - self._gadget_at >= GADGET_GAP:
                self._gadget_at = now
                self._to_game({"t": "gadget", "id": message["id"]})
        elif kind == "pad":
            now = time.monotonic()
            self._pads = min(PAD_BURST, self._pads + (now - self._pads_at) * PAD_RATE)
            self._pads_at = now
            if self.play["mode"] == "mini" and self._pads >= 1:
                self._pads -= 1
                self._to_game({"t": "pad", "x": _axis(message.get("x")), "y": _axis(message.get("y")), "a": message.get("a") is True})
        elif kind == "stats":
            value = message.get("buffer")
            if isinstance(value, (int, float)) and 0 <= value < 10000:
                self.buffer_ms = float(value)
        elif call and message.get("id") == call.id:
            if kind == "answer" and call.state == "ringing":
                call.state, call.started = "live", time.monotonic()
                self._to_game({"t": "answered", "id": call.id})
                self._page({"t": "call", "id": call.id})
                self._tell_engine_call(call)
            elif kind == "decline" and call.state == "ringing":
                self._miss(call, "declined")
            elif kind == "hangup" and call.state == "live":
                call.finish("hangup")
            elif kind == "choose" and call.state == "live" and call.button is None:
                option = message.get("option")
                if any(option == o["id"] for o in call.shown["options"]):
                    call.button, call.button_at = option, time.monotonic()
                    if call.engine_call:
                        call.engine_call.choose(option)
                    self._page({"t": "decision", "option": option})

    def audio_from_page(self, link, pcm):
        if self.link is not link or len(pcm) > MAX_AUDIO_MESSAGE:
            return
        now = time.monotonic()
        link.heard_at = now
        # At most 1.5 times real time, two seconds in a burst.
        self._allowance = min(2.0 * AUDIO_RATE, self._allowance + (now - self._allowance_at) * 1.5 * AUDIO_RATE)
        self._allowance_at = now
        if len(pcm) > self._allowance:
            return
        self._allowance -= len(pcm)
        call = self.call
        if call and call.state == "live" and call.engine_call and not call.stop.is_set():
            call.engine_call.push_audio(bytes(pcm[:len(pcm) & ~1]))

    # ------------------------------------------------------------ game
    def from_game(self, message):
        kind, call = message.get("t"), self.call
        if kind == "ring":
            self.planned = None
            self._ring(message)
        elif kind == "play":
            self.play = _clean_play(message)
            self._page(self.play)
        elif kind == "prepare":
            if _clean_ring(message):
                self.planned = dict(message, context=_clean_context(message.get("context")))
                self._tell_engine("prepare_call", self.planned)
        elif kind == "unprepare":
            if self.planned and message.get("id") == self.planned["id"]:
                self.planned = None
                self._tell_engine("cancel_prepared", message["id"])
        elif kind == "cancel" and call and message.get("id") == call.id:
            if call.state == "ringing":
                self._miss(call, "cancelled")
            else:
                call.finish("cancelled")
        elif kind == "outcome" and isinstance(message.get("id"), int):
            self._page({"t": "outcome", "id": message["id"], "text": _english(message.get("text"))})

    def _tell_engine(self, name, argument):
        """Optional methods, plain or async: a problem in there only costs the freshly written lines, never the call."""
        method = getattr(self.voice.engine, name, None)
        if method is None or not self.ready:
            return

        async def run():
            try:
                answer = method(argument)
                if inspect.isawaitable(answer):
                    await answer
            except Exception as problem:
                print(f"[phone] {name} failed: {type(problem).__name__}", file=sys.stderr)    # never what was said

        self._spawn(run())

    def _ring(self, message):
        shown = _clean_ring(message)
        if shown is None:
            return
        message = dict(message, context=_clean_context(message.get("context")))
        if self.call or not self.link or not self.ready:
            self._to_game({"t": "missed", "id": shown["id"]})
            return
        self.call = call = Call(message, shown)
        self._page(dict(shown, t="ring"))
        self._tell_engine("prepare_call", message)      # the voice reads its card while the phone rings
        call.task = self._spawn(self._ring_out(call))

    async def _ring_out(self, call):
        await asyncio.sleep(call.shown["seconds"])
        if call.state == "ringing":
            self._miss(call, "timeout")

    def _miss(self, call, why):
        self.call = None
        if call.task and call.task is not asyncio.current_task():
            call.task.cancel()
        self._page({"t": "ringstop", "id": call.id, "why": why})
        self._to_game({"t": "missed", "id": call.id})
        self._tell_engine("cancel_prepared", call.id)

    # ------------------------------------------------------------ live call
    def _tell_engine_call(self, call):
        if call.task:
            call.task.cancel()
        call.task = self._spawn(self._run(call))

    async def _run(self, call):
        confidence, result = 0.0, None
        pump = None
        try:
            starting = asyncio.ensure_future(self.voice.engine.start_call(call.message, LANG))
            stopping = asyncio.ensure_future(call.stop.wait())
            try:
                await asyncio.wait({starting, stopping}, timeout=15, return_when=asyncio.FIRST_COMPLETED)
                if not starting.done() and call.stop.is_set():
                    await asyncio.wait({starting}, timeout=5)
                if not starting.done():
                    starting.cancel()
                    raise RuntimeError("the voice did not start")
                call.engine_call = starting.result()
                if call.button:
                    call.engine_call.choose(call.button)
                pump = asyncio.create_task(self._pump(call))
                while not pump.done() and not call.stop.is_set():
                    await asyncio.wait({pump, stopping}, timeout=0.5, return_when=asyncio.FIRST_COMPLETED)
                    now = time.monotonic()
                    if now - call.started > HARD_LIMIT or (call.button and now - call.button_at > AFTER_CHOICE):
                        call.finish("end")
                    elif self.link and now - self.link.heard_at > SILENT_LIMIT:
                        link = self.link            # frozen or asleep; this starts the grace period
                        link.close()
                        self.detach(link)
                if pump.done() and not pump.cancelled() and pump.exception():
                    raise pump.exception()
            finally:
                stopping.cancel()
        except asyncio.CancelledError:
            raise
        except Exception as problem:
            # The type only: an engine's message could contain what was said.
            print(f"[phone] call failed: {type(problem).__name__}", file=sys.stderr)
            call.finish("error")
        finally:
            call.state = "closing"
            if pump and not pump.done():
                pump.cancel()
        self._page({"t": "ended", "id": call.id, "why": call.why})
        if call.engine_call:
            try:
                result = await asyncio.wait_for(call.engine_call.close(), 6)
            except Exception as problem:
                print(f"[phone] closing the call failed: {type(problem).__name__}", file=sys.stderr)
        known = {o["id"] for o in call.shown["options"]}
        option, by = None, "none"
        if call.why != "lost":                      # the contract: a lost phone decides nothing
            if call.button:
                option, confidence, by = call.button, 1.0, "button"
            else:
                option = (result or {}).get("option") or call.heard
                confidence = float((result or {}).get("confidence") or 0.0)
                option, by = (option, "voice") if option in known else (None, "none")
        self.call = None
        if option is None:
            confidence = 0.0
        self._page({"t": "result", "id": call.id, "option": option})
        self._to_game({"t": "result", "id": call.id, "option": option, "confidence": round(confidence, 3), "by": by})

    async def _pump(self, call):
        playhead = 0.0                              # when the phone will have played everything sent so far
        async for event in call.engine_call.events():
            kind = event.get("t")
            if kind == "audio":
                pcm = event["pcm"]
                now = time.monotonic()
                playhead = max(playhead, now) + len(pcm) / AUDIO_RATE
                if self.link:
                    self.link.send_audio(pcm)
            elif kind == "mouth":
                self._mouth(event.get("v", 0))
            elif kind == "say":
                text = _text(event.get("text"), 500)
                self._to_game({"t": "say", "text": text})
                self._page({"t": "say", "text": text})
            elif kind == "ear":
                state = event.get("s")
                if state in ("listen", "hear", "think", "talk", "bye"):
                    message = {"t": "ear", "s": state, "v": round(min(1.0, max(0.0, float(event.get("v") or 0))), 2)}
                    self._to_game(message)
                    self._page(message)
            elif kind == "decision":
                call.heard = event.get("option")
                if call.button is None and any(call.heard == o["id"] for o in call.shown["options"]):
                    self._page({"t": "decision", "option": call.heard})
            elif kind == "wrapup":
                self._page({"t": "wrapup"})
            elif kind == "end":
                break
        # Let the goodbye finish before the line goes dead.
        rest = playhead - time.monotonic() + self.buffer_ms / 1000
        await asyncio.sleep(min(4.0, max(0.0, rest)))

    def _mouth(self, value):
        now = time.monotonic()
        try:
            value = min(1.0, max(0.0, float(value)))
        except (TypeError, ValueError):
            return
        if now - self._mouth_at < MOUTH_GAP:
            return
        self._mouth_at = now
        # The game's mouth waits for the phone's speaker.
        delay = min(0.5, self.buffer_ms / 1000)
        asyncio.get_running_loop().call_later(delay, self._to_game, {"t": "mouth", "v": round(value, 3)})

    async def stop(self):
        if self.call:
            self.call.finish("cancelled")
        self._page({"t": "bye"})
        if self.prepare_task and not self.prepare_task.done():
            self.prepare_task.cancel()
            await asyncio.wait({self.prepare_task}, timeout=2)
        if self.call and self.call.engine_call:
            try:
                await asyncio.wait_for(self.call.engine_call.close(), 2)
            except Exception:
                pass
        await asyncio.sleep(0.1)                    # let "bye" leave
        if self.link:
            self.link.close()
