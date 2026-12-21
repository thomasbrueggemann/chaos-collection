"""The real engine: Haru-4B gives the character its voice, Whisper and a word matcher listen, a small
language model (writer.py) thinks up what the character answers, dsp.py makes it squeak.

A call: opening and question -> the caller's choice -> a scripted reaction, at once -> the chat: the character says
something about what the caller has really said and asks something silly back, once or twice -> goodbye.

Everything the caller hears has been spoken by Haru before and checked by Whisper: the script (question, reactions,
goodbye) long before the call, see studio.py; the writer's lines in the gaps of the running call, sentence by
sentence, a moment before they are heard. So the words on the screen are the words in the ear. Without the writer's
model, or if it finds nothing good to say, the script goes on alone.

Thread model: one worker thread owns everything MLX. During a call it runs a 133 ms beat that only moves finished
sound; recognition, writing and speaking are cut into small steps that fill the time between two beats.

Privacy: audio and text stay in memory. Nothing here writes or logs them.
"""
from __future__ import annotations

import asyncio
import gc
import json
import queue
import re
import threading
import time
from concurrent.futures import Future
from dataclasses import replace
from pathlib import Path

from . import EngineError
from .decision import Match, Matcher, english, without, words
from .download import MODELS, HARU, WHISPER, WRITER, fetch, missing_bytes
from .studio import Shelf, finish, make, render_steps

RATE = 24000
FRAME = 3200
BEAT = FRAME / RATE
PERSONAS = Path(__file__).resolve().parent.parent / "personas"

STUCK = 6.0              # seconds without any sound from the engine: something hangs
SOFT_END = 45.0          # from here on an undecided caller is let go
CHAT_END = 50.0          # from here on no new question in the chat
HARD_END = 73.0
LISTEN_SECONDS = 12      # what Whisper is given, padded with silence; 6 s is faster but mishears more
CHOOSER_SURE = 0.95      # below this the language model is only guessing
ANSWER_PATIENCE = 6.0    # seconds of silence before asking again
TALKED_OVER = 2.2        # ... if the caller spoke over the question and was not understood (it is waiting for a reaction)
PAUSE = 2                # beats between two lines
LATE = 0.04              # seconds a beat may be late before the timekeeper sends it
WRITE_LIMIT = 6.0        # seconds the writer and the voice may take for a reply, once the character is silent
ANSWERS = 2              # replies to remarks that were no choice, per call
EXCHANGES = 2            # how often the chat after the choice goes back and forth
CHAT_PATIENCE = 4.5      # seconds of silence in the chat until the character says goodbye
FILLER_ERRORS = 0.25     # word errors a filler's take may have
CLEAR = 0.25             # word errors up to which a freshly spoken sentence may be heard
OWN_WORDS = 0.6          # over its own voice at least this share of the words must be somebody else's
AUDIBLE = 0.012          # loudness (RMS) of somebody speaking into the phone
NO_ECHO = 0.004           # loudness (RMS) at the microphone below which the character isn't heard there
TAIL_BEATS = 3           # an utterance ends with so much silence
FIRST_TRY = (-3,)        # the pitch shift of the first recognition (see _understand)
TALKING = 0.03           # loudness (RMS, echo removed) of a caller who talks over the character: a child about 0.09, leftover echo 0.01 to 0.014
ECHO_SHARE = 0.6         # so much of a sound explained by the loudspeaker: not the caller


class Draft:
    """The first recognition of an utterance, begun while the caller has been quiet for only a moment.
    If the caller goes on, it is thrown away; if not, its result is there by the time the utterance is over."""

    def __init__(self, steps):
        self.heard, self.gen = None, self._run(steps)

    def _run(self, steps):
        self.heard = yield from steps


class Worker:
    """The one thread that may touch MLX."""

    def __init__(self):
        self._jobs = queue.Queue()
        threading.Thread(target=self._run, name="phone-voice", daemon=True).start()

    def submit(self, fn, *args):
        future = Future()
        self._jobs.put((fn, args, future))
        return future

    async def run(self, fn, *args):
        return await asyncio.wrap_future(self.submit(fn, *args))

    def _run(self):
        while True:
            fn, args, future = self._jobs.get()
            if not future.set_running_or_notify_cancel():
                continue
            try:
                future.set_result(fn(*args))
            except BaseException as error:
                future.set_exception(error)
            del fn, args, future


class HaruEngine:
    def __init__(self, models_dir, on_progress):
        self.models_dir = Path(models_dir)
        self._progress = on_progress
        self._worker = Worker()
        self._ready = False
        self._active = None
        self._planned = None        # (key, LiveCall, future): the next call, read in before it rings
        self._preparing = None
        self.haru = self.whisper = self.writer = None
        self.sounds = {}            # (character, text) -> finished sound
        self.references = {}
        self.shelf = Shelf(PERSONAS / "lines", self.models_dir.parent / "lines")
        self.reactions = json.loads((PERSONAS / "reactions.json").read_text(encoding="utf-8"))
        self.cast = json.loads((PERSONAS / "characters.json").read_text(encoding="utf-8"))

    # --------------------------------------------------------------- setup

    async def prepare(self):
        if self._ready:
            return
        if self._preparing is None or self._preparing.done():
            self._preparing = asyncio.ensure_future(self._prepare())
        await asyncio.shield(self._preparing)

    async def _prepare(self):
        await asyncio.to_thread(self._download)
        await self._worker.run(self._load)
        await self._worker.run(self._warm_up)
        self._ready = True
        self._progress("ready", 1.0, "")

    def _download(self):
        total = sum(spec.size for spec in MODELS)
        if sum(missing_bytes(spec, self.models_dir) for spec in MODELS) == 0:
            self._progress("download", 1.0, "")
            return
        base, last = 0, 0.0
        for spec in MODELS:
            def report(done, _total, base=base):
                nonlocal last
                if time.monotonic() - last > 0.25 or base + done >= total:
                    last = time.monotonic()
                    self._progress("download", (base + done) / total, f"{(base + done) / 1e9:.1f} / {total / 1e9:.1f} GB")
            fetch(spec, self.models_dir, report)
            base += spec.size

    def _load(self):
        self._progress("load", 0.0, "")
        try:
            import mlx.core as mx
            from .steering import load_haru
            from .whisper import Whisper
        except ImportError as error:
            raise EngineError("packages", f"A voice package is missing: {error.name}") from error
        if not mx.metal.is_available():
            raise EngineError("unsupported", "The voice needs a Mac with Apple silicon.")
        mx.set_cache_limit(512 << 20)
        self.haru = load_haru(self.models_dir / HARU.folder)
        self._progress("load", 0.8, "")
        self.whisper = Whisper.load(self.models_dir / WHISPER.folder)
        if missing_bytes(WRITER, self.models_dir) == 0:
            from .writer import Writer
            try:
                self.writer = Writer.load(self.models_dir / WRITER.folder)
            except Exception:       # the script alone is a call, too
                self.writer = None
        self._progress("load", 1.0, "")

    def _warm_up(self):
        """One short silent call compiles every Metal kernel, so that the first real call doesn't stutter."""
        import numpy as np
        self._progress("warmup", 0.0, "")
        options = [{"id": "a", "label": "Duck"}, {"id": "b", "label": "Goose"}]
        call = LiveCall(self, {"character": "grandma", "opening": "Hello! Duck or goose?", "options": options}, None)
        call.prefill()
        self._progress("warmup", 0.3, "")
        finish(make(self.haru, self.whisper, call.base, "Hello, hello!", call.sound, 1))
        if self.writer is not None:
            finish(self.writer.steps([("user", "Hello!")]))
        self._progress("warmup", 0.7, "")
        # Loads scipy, which would otherwise happen in the first call.
        from .listen import EchoCanceller, Listener
        canceller, noise = EchoCanceller(), np.random.default_rng(0).normal(0, 0.1, FRAME).astype(np.float32)
        for _ in range(6):
            canceller.push(noise, noise)
        canceller.sounds_like_echo(10)
        listener = Listener()
        for level in (1, 1, 0, 0, 0, 0, 0):
            listener.push(noise * level)
        self.whisper.transcribe(np.zeros(32000, dtype=np.float32), max_tokens=3, seconds=LISTEN_SECONDS)
        for _ in call.chooser.steps("the duck"):
            pass
        call.release()
        self._progress("warmup", 1.0, "")

    # --------------------------------------------------------------- calls

    @staticmethod
    def _key(call):
        """Whatever the card, the voice and the lines of a call depend on."""
        return json.dumps([call.get("character"), call.get("name"), call.get("situation"), call.get("opening"), call.get("facts"),
                           [[o.get("id"), o.get("label"), o.get("hints")] for o in call.get("options", [])]], sort_keys=True, default=str)

    async def prepare_call(self, call):
        """Read the card and the voice, and fetch the lines, now: picking up then needs nothing but starting. Done
        while the phone rings, not when a call is only planned ("prepare", a minute earlier): it keeps the GPU busy
        for 0.6 s, and the game is in full swing then."""
        if not self._ready or call.get("t") == "prepare":
            return
        key = self._key(call)
        if self._planned is not None and self._planned[0] == key:
            return
        await self.cancel_prepared(None)
        live = LiveCall(self, call, None)
        self._planned = (key, live, self._worker.submit(live.get_ready), call.get("id"))

    async def cancel_prepared(self, number):
        """The call fell through (missed, declined, changed): give the memory back."""
        if self._planned is None or number is not None and self._planned[3] != number:
            return
        planned, self._planned = self._planned, None
        await self._drop(planned)

    async def _drop(self, planned):
        _, live, future, _ = planned
        try:
            await asyncio.wrap_future(future)
        except Exception:
            pass
        await self._worker.run(live.release)

    async def start_call(self, call, lang="en"):
        # `lang` belongs to the contract; the game is in English only.
        if not self._ready:
            raise RuntimeError("prepare() has not finished")
        if self._active is not None:
            await self._active.close()
        planned, self._planned, live = self._planned, None, None
        if planned is not None and planned[0] == self._key(call):
            try:
                await asyncio.wrap_future(planned[2])
                live = planned[1]
            except Exception:
                await self._drop(planned)     # tried early and failed: try again below, which tells why
        elif planned is not None:
            await self._drop(planned)
        if live is None:
            live = LiveCall(self, call, None)
            await self._worker.run(live.get_ready)
        live.loop = asyncio.get_running_loop()
        self._active = live
        return live

    def character(self, name):
        return self.cast["characters"].get(name) or self.cast["characters"][
            sorted(self.cast["characters"])[sum(map(ord, str(name))) % len(self.cast["characters"])]]

    def reference(self, clip):
        if clip not in self.references:
            import numpy as np
            import soundfile
            audio, rate = soundfile.read(PERSONAS / "voices" / f"{clip}_en.flac", dtype="float32")
            assert rate == RATE
            self.references[clip] = np.asarray(audio)
        return self.references[clip]


class LiveCall:
    def __init__(self, engine, call, loop):
        self.engine, self.loop = engine, loop
        self.role = engine.character(call.get("character", ""))
        self.name = call.get("name") or self.role["name"]
        self.sound = dict(self.role.get("sound") or {})
        self.facts = str(call.get("facts") or "")
        context = call.get("context")
        self.patience = 14.0 if call.get("photo") is True else ANSWER_PATIENCE      # finding the camera takes a while
        self.news = [str(f) for f in (context.get("facts") if isinstance(context, dict) else None) or []][:5]
        self.options = [o for o in call.get("options", []) if o.get("id")]
        self.labels = {o["id"]: english(o.get("label")).strip() or o["id"] for o in self.options}
        self.matcher = Matcher(self.options)
        hints = [h for o in self.options for h in english(o.get("hints"), [])[:3]]
        self.vocabulary = ", ".join([self.labels[o["id"]].rstrip("!?. ") for o in self.options] + hints)[:220]
        self.only_script = bool(self.role.get("only_script"))
        self.opening = english(call.get("opening")).strip()
        self.texts = self._script(str(call.get("situation") or ""))

        self._events = asyncio.Queue()
        self._mic = bytearray()
        self._mic_lock = threading.Lock()
        self._mic_started = False
        self._closing = False
        self._running = None
        self._button = None
        self.option, self.confidence, self.decided_by = None, 0.0, ""
        self.started = None
        self.seconds = 0.0
        self.troubles = []       # what went wrong while listening, for the tests
        self.beat_seconds = []   # computing time per frame, for the tests
        self.late = []           # how late each frame was sent, for the tests
        self.error = None
        self.trace = None        # tests may set a list here; never set in the game

    def _script(self, situation):
        """Everything this caller may say in this call: {key: text}. Reactions have the option as key."""
        lines = {**self.engine.cast["lines"], **self.role.get("lines", {})}
        names = [self.labels[o["id"]].rstrip("!?. ") for o in self.options]
        choices = ", ".join(names[:-1]) + ", or " + names[-1] if len(names) > 1 else "".join(names)
        own = self.engine.reactions.get(situation, {})
        choices = own.get("choices") or choices + "?"
        texts = {"opening": self.opening or lines["hello"]}
        for option, label in self.labels.items():
            texts["reaction:" + option] = own.get(option) or lines["reaction"].format(choice=label.rstrip("!?. "))
        for key in ("goodbye", "again", "silent", "back", "filler", "filler2", "filler3", "give_up"):
            texts[key] = lines[key].format(choices=choices)
        if not self.role.get("animal"):     # what the caller says while a reply is made: its own, else the common ones
            for n, text in enumerate(self.role.get("fillers") or self.engine.cast.get("fillers", [])):
                texts[f"filler:{n}"] = text
        return texts

    # ------------------------------------------------------------ contract
    def push_audio(self, pcm):
        with self._mic_lock:
            self._mic += pcm[: len(pcm) & ~1]
            if len(self._mic) > 2 * RATE * 2:   # two seconds behind: the past is gone
                del self._mic[: len(self._mic) - 2 * FRAME * 2]

    def choose(self, option):
        if option in self.labels:
            self._button = option

    async def events(self):
        if self._running is None and not self._closing:
            self._running = self.engine._worker.submit(self._run)
        while True:
            try:
                event = await asyncio.wait_for(self._events.get(), STUCK)
            except asyncio.TimeoutError:    # a beat sends something every 133 ms: the voice hangs
                self._closing = True
                event = {"t": "end"}
            if event is None:
                break
            yield event
            if event["t"] == "end":
                break

    async def close(self):
        self._closing = True
        if self._running is not None:
            try:
                await asyncio.wrap_future(self._running)
            except Exception:
                pass
        else:
            await self.engine._worker.run(self.release)
        self._events.put_nowait(None)
        if self.engine._active is self:
            self.engine._active = None
        return {"option": self.option, "confidence": self.confidence, "seconds": round(self.seconds, 2)}

    # -------------------------------------------------------------- set-up

    def card(self):
        from haru_mlx.prompt import card_templates, render_card
        choices = "; ".join(self.labels[o["id"]].rstrip("!?. ") for o in self.options)
        situation = (f"{self.name} is phoning a child who works on the silly garbage truck and asks: \"{self.opening}\" "
                     f"The only choices are: {choices}. {self.facts} {self.name} wants to know what the child picks, listens, "
                     "answers in short, simple sentences and stays on this topic.")
        relation = f"{self.name} and the child live in the same crazy cartoon town and like each other."
        return render_card({"persona": self.role["persona"], "name": self.name,
                            "gender": self.role.get("gender", ""), "backchannel": "low",
                            "relationship": relation, "situation": situation}, card_templates()["templates"]["en"])

    def prefill(self):
        """Read the card and the voice. Worker thread."""
        from .steering import Chooser, read_prompt
        self.base = read_prompt(self.engine.haru, self.card(), self.engine.reference(self.role["voice"]))
        options = [(o["id"], self.labels[o["id"]].rstrip("!?. "), english(o.get("hints"), [])[:4]) for o in self.options]
        self.chooser = Chooser(self.engine.haru, self.opening, options)
        self.chatty = self.engine.writer is not None and not self.only_script
        if self.chatty:
            finish(self.engine.writer.learn(self.brief()))

    def brief(self):
        """What the writer knows about this call."""
        choices = "; ".join(self.labels[o["id"]].rstrip("!?. ") for o in self.options)
        news = " ".join(self.news)
        return (f"You are {self.name}, a funny cartoon character in a silly garbage truck game. {self.role['persona']}\n"
                f"You are on the phone with a child of about six. You asked: \"{self.opening}\" The choices are: {choices}. "
                f"{self.facts}" + (f" What has happened in the game: {news}" if news else "") +
                "\nRules: React to what the child just said and use one of the child's own words. Be silly, warm and surprising. "
                "Never repeat a line. Speak only your own words out loud, as I or me: short simple sentences, 14 words at most in all. "
                "No emoji, no quotes, nothing scary or rude. Never ask for names, age or places.\n"
                "Good examples: \"A dinosaur! Does he like donuts?\" \"Purple socks? Those are the fastest ones!\" "
                "\"Ha, your cat may drive! Can she honk?\"")

    def get_ready(self):
        self.prefill()
        self.clips = {}
        for key, text in self.texts.items():
            clip = self.engine.shelf.get(self.role["voice"], text)
            if clip is not None:
                self.clips[key] = replace(clip, ready=None)     # the shelf is shared: others speak higher
        for spare in ("filler2", "filler3"):      # nice to have
            self.clips.setdefault(spare, self.clips.get("filler"))
        for key in [k for k in self.texts if k.startswith("filler:") and (k not in self.clips or self.clips[k].errors > FILLER_ERRORS)]:
            self.clips.pop(key, None)       # not made yet (python -m engine.studio), or not clearly said: the old fillers do
            del self.texts[key]
        missing = [key for key in self.texts if self.clips.get(key) is None]
        if missing == ["opening"]:      # the game has a new question: there is just time to learn it
            started = time.perf_counter()
            for _ in self._make("opening", 2):
                if time.perf_counter() - started > 9:       # the server waits 15 s in all
                    break
            missing = [key for key in self.texts if self.clips.get(key) is None]
        if missing:
            self.release()
            raise EngineError("lines", "This caller has no prepared lines; run python -m engine.studio")
        finish(self._sound_of(self.clips["opening"]))

    def _sound_of(self, clip):
        """Generator. The finished sound of a line, whole frames; kept, because the same lines come again."""
        import numpy as np
        from .dsp import VoiceEffect
        if clip.ready is not None:
            return
        key = (self.role["voice"], json.dumps(self.sound, sort_keys=True), clip.text)
        sound = self.engine.sounds.get(key)
        if sound is None:
            if clip.sound is not None:
                sound = clip.sound.astype(np.float32) / 32768
            else:
                sound = yield from render_steps(self.engine.haru, clip, VoiceEffect(dict(self.sound)))
            sound = np.clip(np.pad(sound, (0, -len(sound) % FRAME)), -1, 1)
            while len(self.engine.sounds) > 400:
                self.engine.sounds.pop(next(iter(self.engine.sounds)))
            self.engine.sounds[key] = sound
        clip.ready = sound

    def _make(self, key, tries=4):
        clip = yield from make(self.engine.haru, self.engine.whisper, self.base, self.texts[key], self.sound, tries)
        if clip is not None:
            self.clips[key] = clip
            if clip.errors <= 0.1:
                self.engine.shelf.put(self.role["voice"], self.texts[key], clip)

    def release(self):
        """Give the memory back. Worker thread."""
        import mlx.core as mx
        self.chooser = self.base = None
        gc.collect()
        mx.clear_cache()

    # ------------------------------------------------------------ the beat

    def _put(self, **event):
        try:
            self.loop.call_soon_threadsafe(self._events.put_nowait, event)
        except RuntimeError:
            self._closing = True  # the event loop is gone

    def _take_mic(self):
        import numpy as np
        size = 2 * FRAME
        with self._mic_lock:
            if len(self._mic) < size or not self._mic_started and len(self._mic) < size + 1920:
                self._mic_started = False  # gather a little reserve again
                return np.zeros(FRAME, dtype=np.float32)
            self._mic_started = True
            # A hiccup of the network delivers a lot at once. Catch up by skipping silence, never words.
            while True:
                chunk = bytes(self._mic[:size])
                del self._mic[:size]
                if len(self._mic) < size + 1920:
                    break
                if np.abs(np.frombuffer(chunk, dtype="<i2")).max() > 600:
                    break
        return np.frombuffer(chunk, dtype="<i2").astype(np.float32) / 32768.0

    def _run(self):
        from .listen import EchoCanceller, Listener
        self.listener, self.canceller = Listener(), EchoCanceller()
        self.energies = []          # per beat: microphone before and after removing the echo
        self.phase = "opening"      # opening -> question -> reaction -> goodbye
        self.clip, self.place = None, 0   # what is being said, and where in it we are
        self.interrupt = False      # stop at the end of this sentence
        self.waiting = []           # clips to say next
        self.pause = 0
        self.said = []              # (beat, word) as heard by the caller
        self.asked_again = self.answers = 0
        self.asked_with = None
        self.job = self.work = None  # recognition / preparing sound and replies: generators for the gaps
        self.work = self._render_script()
        self.reply_to = None        # something to react to that was no choice
        self.heard_text = ""        # what the caller said last
        self.talk = [("You", self.texts["opening"])]        # the call so far, for the writer
        self.writing = False        # a reply is being written and spoken
        self.write_until = None     # when it is too late for it
        self.answering = False      # ... to a remark that was no choice
        self.exchanges, self.fillers = 0, 0
        self.filled = None          # what the child had said when a filler was last heard
        self.filler_order = None    # the caller's own fillers still to say
        self.asked_back = False     # the character has asked something in the chat
        self.chat_text = None       # the caller's answer to that
        self.last_activity, self.last_word_at = 0.0, 0
        self.kept = 0               # beats the timekeeper had to send
        self.leaks = []             # energy at the microphone for every beat with the character's voice
        self.asked_at = None        # beat at which the question itself began
        self.over_own_voice = False # what is being recognised was said while the character talked
        self.draft = None           # recognition begun before the caller has finished
        self.talked_over = False    # the caller spoke over the question: nobody has answered it yet
        self.ear = None             # what the screens show: listen, hear, think, talk
        self.begin = self.started = time.perf_counter()
        self.beating = threading.RLock()    # held while a beat goes out
        self.gone = []                      # beats that went out and have not been listened to yet
        keeper, self.keeping = threading.Thread(target=self._keep_time, name="haru-time", daemon=True), True
        try:
            self._put(t="mouth", v=0.0)
            self._say("opening")
            keeper.start()
            while not self._closing:
                self._fill_gap()
                if self.clip is None and self.waiting and self.waiting[0].ready is None:    # wanted before its turn came in the gaps
                    finish(self._sound_of(self.waiting[0]))
                with self.beating:
                    if time.perf_counter() >= self._due():
                        self._beat()
                    gone, self.gone = self.gone, []
                self.seconds = time.perf_counter() - self.started
                for microphone, played in gone:
                    try:
                        self._hear(microphone, played)
                    except Exception as problem:
                        self.troubles.append(problem)
                if gone:
                    self._ear()
                if self._direct():
                    break
        except Exception as error:
            self.error = error      # tests look here
            self._stop_keeping(keeper)
            self._farewell()
        finally:
            self._stop_keeping(keeper)
            self.seconds = time.perf_counter() - self.started
            self._put(t="mouth", v=0.0)
            self._put(t="end")
            self.job = self.work = None
            self.release()

    def _due(self):
        return self.begin + (len(self.beat_seconds) + 1) * BEAT

    def _beat(self):
        """133 ms go out, and as much comes in. `beating` is held."""
        now = time.perf_counter()
        if now > self._due() + 1.0:         # the Mac was asleep: start the beat afresh
            self.begin = now - (len(self.beat_seconds) + 1) * BEAT
        late = now - self._due()
        self.gone.append((self._take_mic(), self._speak()))
        self.beat_seconds.append(time.perf_counter() - now)
        self.late.append(late)

    def _keep_time(self):
        """A thread of its own. One piece of work for the GPU can take seconds when the Mac is busy with other things;
        what is said is finished sound, so it goes on meanwhile."""
        try:
            while self.keeping:
                with self.beating:
                    if self.keeping and time.perf_counter() > self._due() + LATE:
                        self._beat()
                        self.kept += 1
                time.sleep(0.01)
        except Exception as problem:
            self.troubles.append(problem)

    def _stop_keeping(self, keeper):
        self.keeping = False
        if keeper.is_alive():
            keeper.join()

    def _render_script(self):
        """Generator for the first gaps: the sound of every line that may come, the likely ones first. The two goodbyes
        are among them, so that they need nothing more if the voice breaks down in the middle of the call."""
        rest = [key for key in self.clips if key.startswith("reaction:")]
        fillers = [key for key in self.clips if key.startswith("filler:")]
        for key in [*rest, "give_up", "goodbye", *fillers, "filler", "filler2", "filler3", "again", "back", "silent"]:
            yield from self._sound_of(self.clips[key])

    def _farewell(self):
        """Something broke. The caller says goodbye all the same, and the call ends in good order: the
        buttons, or the silly option, decide."""
        import numpy as np
        key = "goodbye" if self.option else "give_up"
        self._put(t="wrapup")
        sound = self.clips[key].ready
        if sound is None or self.phase == "goodbye":
            return
        due = time.perf_counter()
        for beat in range(int(np.ceil(len(sound) / FRAME))):
            if self._closing:
                return
            if self._button is not None:
                self.option, self._button, self.confidence, self.decided_by = self._button, None, 1.0, "button"
                self._put(t="decision", option=self.option, confidence=1.0)
            for start, word in self.clips[key].words:
                if int(start) == beat:
                    self._put(t="say", text=" " + word)
            frame = np.zeros(FRAME, dtype=np.float32)
            part = sound[beat * FRAME:(beat + 1) * FRAME]
            frame[:len(part)] = part
            self._put(t="audio", pcm=(np.clip(frame, -1, 1) * 32767).astype("<i2").tobytes())
            due += BEAT
            time.sleep(max(0.0, due - time.perf_counter()))

    def _fill_gap(self):
        while not self._closing:
            left = self._due() - time.perf_counter()
            if left <= 0:
                return
            if self.job is not None and left > 0.018:
                try:
                    next(self.job)
                except StopIteration:
                    self.job = None
                except Exception as problem:    # costs this one answer, not the call; the buttons still work
                    self.job = None
                    self.troubles.append(problem)
            elif self.job is None and self.work is not None and left > 0.35 * BEAT:
                try:
                    next(self.work)
                except StopIteration:
                    self.work = None
                except Exception as problem:
                    self.work, self.writing = None, False
                    self.troubles.append(problem)
            else:
                time.sleep(min(left, 0.004))

    # ------------------------------------------------------------ speaking

    def _say(self, key):
        """Put a line of the script after what is being said."""
        self.waiting.append(self.clips[key])
        self.talk.append(("You", self.texts[key]))

    def _stop_talking(self):
        """Drop what hasn't begun, finish the sentence that has."""
        with self.beating:
            self.waiting.clear()
            self.interrupt = self.clip is not None

    @property
    def silent(self):
        return self.clip is None and not self.waiting

    def _speak(self):
        """One beat: 133 ms of the current line go out (or silence)."""
        import numpy as np
        from .dsp import mouth_level
        if self.clip is not None and (self.place >= len(self.clip.ready) // FRAME
                                      or self.interrupt and self.place in self.clip.sentence_starts()):
            self.clip, self.interrupt, self.pause = None, False, PAUSE
        if self.clip is None and self.waiting and self.pause <= 0 and self.waiting[0].ready is not None:
            self.clip, self.place = self.waiting.pop(0), 0
        self.pause -= self.clip is None
        audio = np.zeros(FRAME, dtype=np.float32)
        if self.clip is not None:
            audio = self.clip.ready[self.place * FRAME:(self.place + 1) * FRAME]
            if self.asked_at is None and (self.phase != "opening" or self.place >= max(self.clip.sentence_starts(), default=0)):
                self.asked_at = len(self.beat_seconds)
            for start, word in self.clip.words:
                if int(start) == self.place:
                    self._put(t="say", text=" " + word)
                    self.said.append((len(self.beat_seconds), word))
            self.place += 1
            self.last_activity, self.last_word_at = self.seconds, len(self.beat_seconds)
        self._put(t="audio", pcm=(audio * 32767).astype("<i2").tobytes())
        self._put(t="mouth", v=mouth_level(audio))
        return audio

    # ----------------------------------------------------------- listening

    def _hear(self, microphone, played):
        import numpy as np
        clean = self.canceller.push(played, microphone)
        late = 1 + self.canceller.delay // FRAME        # beats for which the loudspeaker is still heard afterwards
        self.energies = (self.energies + [(float(np.dot(microphone, microphone)), float(np.dot(clean, clean)),
                                          self.clip is not None or len(self.beat_seconds) - self.last_word_at <= late)])[-80:]
        if self.energies[-1][2]:
            self.leaks.append(self.energies[-1][0])
        utterance = self.listener.push(clean, microphone)
        if self.listener.talking and not self._mostly_echo(2):
            self.last_activity = self.seconds
        draft = self._sketch(utterance)
        if utterance is None or self.phase == "goodbye":
            return
        beats = int(len(utterance) / 16000 * RATE / FRAME) + 1
        # Somebody is heard after the character has stopped: an answer right on the heels of the question
        after = [e[1] for e in self.energies[-beats:-TAIL_BEATS] if not e[2]]
        answered = len(after) >= 2 and sum(after) / len(after) > AUDIBLE ** 2 * FRAME
        if not answered and (self._mostly_echo(beats) or self._mostly_echo(beats, 0.25) and self.canceller.sounds_like_echo(beats)):
            if self.trace is not None:
                self.trace.append(("echo", round(self.seconds, 2)))
            return
        # What the character itself said during this sound. Whatever the echo filter left of it isn't an answer.
        voiced = [e[2] for e in self.energies[-beats:-TAIL_BEATS] or self.energies[-1:]]    # without the silence at the end
        talked = sum(voiced) >= 0.4 * len(voiced) and not self._no_echo()
        since = len(self.beat_seconds) - beats - 8      # a word takes a moment, and so does the echo
        own = words(" ".join(word for when, word in self.said if when >= since)) if talked else None
        if own is not None and (self.asked_at is None or len(self.beat_seconds) - beats < self.asked_at):
            # Only somebody who really speaks counts: a rest of the character's own echo is not waiting for a reaction.
            clean = [e[1] for e in self.energies[-beats:-TAIL_BEATS]]
            if self.trace is not None:
                self.trace.append(("early", round(self.seconds, 2), round(float(np.sqrt(sum(clean) / max(1, len(clean)) / FRAME)), 4)))
            self.talked_over = (self.option is None and bool(clean) and sum(clean) / len(clean) > TALKING ** 2 * FRAME
                                and not self.canceller.sounds_like_echo(beats))
            return      # over its own voice, before the question was asked: nobody can have chosen yet
        self.over_own_voice = own is not None
        self.job = self._catch(utterance, own) if self.phase in ("reaction", "chat") and (self.asked_back or self.exchanges) \
            else self._understand(utterance, own, draft)

    def _ear(self):
        """Tells the screens, once a beat, whether the character is listening, hears somebody, is thinking or is talking:
        children have to see that their voice arrives. Sent when it changes, and every beat while somebody is heard (loudness)."""
        import numpy as np
        level = float(np.sqrt(self.energies[-1][1] / FRAME)) if self.energies else 0.0
        heard = self.listener.talking and not self._mostly_echo(2)
        if heard and (self.clip is None or level > TALKING):
            state = "hear"
        elif self.clip is not None or self.waiting:
            state = "talk"
        elif self.job is not None or self.writing:
            state = "think"
        else:
            state = "bye" if self.phase == "goodbye" else "listen"
        if state != self.ear or state == "hear":
            self.ear = state
            self._put(t="ear", s=state, v=round(min(1.0, level / 0.1), 2) if state == "hear" else 0.0)

    def _catch(self, audio, own):
        """Generator run in the gaps: what the caller says in the chat. No choices any more: "red" is a colour, not the carpet."""
        from .listen import lowered
        for semitones in (-3, -1):
            heard = yield from self.engine.whisper.steps(lowered(audio, semitones), prompt="", max_tokens=40, seconds=LISTEN_SECONDS)
            if self.trace is not None:
                self.trace.append(("chat", round(self.seconds, 2), heard.text, round(heard.logprob, 2), round(heard.no_speech, 3)))
            said = words(heard.text)
            if heard.no_speech > 0.6 or heard.logprob < -1.2 or not said:
                continue
            if own is not None and len(without(said, own)) <= OWN_WORDS * len(said):
                return
            self.chat_text = heard.text.strip()
            return

    def _sketch(self, utterance):
        """Start recognising before the caller is certainly done: the first try needs most of a third of a
        second, which would otherwise come on top of the pause that ends the utterance. Returns the draft that
        belongs to a finished utterance (or None)."""
        draft, sketch = self.draft, self.listener.sketch
        if utterance is not None:
            self.draft = None
            return draft
        if sketch is None:
            if draft is not None and self.job is draft.gen:
                self.job = None
            self.draft = None
        elif draft is None and self.job is None and self.phase in ("opening", "question") and not self._mostly_echo(2):
            from .listen import lowered
            self.draft = Draft(self.engine.whisper.steps(lowered(sketch, FIRST_TRY[0]), prompt=self.vocabulary, max_tokens=32,
                                                         seconds=LISTEN_SECONDS))
            self.job = self.draft.gen
        return None

    def _no_echo(self):
        """This phone sends nothing of the character's voice back (most filter it out themselves), so
        whatever is heard is somebody speaking, even if it repeats the character's last word."""
        if len(self.leaks) < 20:
            return False
        return sorted(self.leaks)[int(0.8 * len(self.leaks))] < NO_ECHO ** 2 * FRAME

    def _mostly_echo(self, beats, share=ECHO_SHARE):
        raw, clean = (sum(e[i] for e in self.energies[-beats:]) for i in (0, 1))
        return clean < (1 - share) * raw

    def _understand(self, audio, own=None, draft=None):
        """Generator run in the gaps: sound -> text -> option. own: the character's words during the
        sound, None if it was (mostly) quiet. Over its own voice only clear words count."""
        from .listen import lowered
        match, text = None, ""
        # Something unclear said while the character talks (or a rest of echo) is no reason to start over.
        length = len(audio) / 16000
        in_between = (len(self.beat_seconds) - self.last_word_at) * FRAME / RATE < length - 0.4
        named = self.matcher.mentioned(" ".join(own)) if own else ()
        mumbled, likely = [], None      # options recognised without much certainty; one that sounds similar
        # Whisper knows few children: a slightly lowered voice is understood better. If the first try
        # makes no sense, there is a second one without any hint about the expected words, and for
        # single words, the hardest of all, two more.
        for number, (semitones, prompt) in enumerate(((-3, self.vocabulary), (-2, ""), (-5, self.vocabulary), (0, self.vocabulary))):
            if number >= 2 and (length > 2.2 or own is not None):
                break
            heard = None
            if number == 0 and draft is not None:
                yield from draft.gen        # goes on where the gaps left it; nothing to do if it is finished
                heard = draft.heard
            if heard is None:
                heard = yield from self.engine.whisper.steps(lowered(audio, semitones), prompt=prompt, max_tokens=32,
                                                             seconds=LISTEN_SECONDS)
            if self.trace is not None:
                self.trace.append(("heard", round(self.seconds, 2), heard.text, round(heard.logprob, 2), round(heard.no_speech, 3)))
            if heard.no_speech > 0.6 or heard.logprob < -1.5 or not words(heard.text):
                continue
            if own is not None:
                said = words(heard.text)
                rest = without(said, own)
                if len(rest) <= OWN_WORDS * len(said):
                    continue        # misheard echo: one wrong word in its own sentence is no answer either
                heard.text = " ".join(rest)
            attempt = self.matcher.match(heard.text)
            if own is not None and attempt.option in named:
                continue        # it has just said that itself
            if own is None and likely is None and -1.5 < heard.logprob < -0.3:
                likely = self.matcher.near(heard.text)
            if attempt.option is not None and (heard.logprob < (-0.8 if own is None else -0.6) or number >= 2):
                if attempt.option in mumbled and heard.logprob > -1.1:      # twice the same
                    match, text = Match(attempt.option, 0.75, "mumbled"), heard.text
                    break
                if heard.logprob > -1.1 and own is None:
                    mumbled.append(attempt.option)
                attempt = Match(None, 0.0, "unclear")
            if number < 2 and (match is None or attempt.option is not None or match.reason == "undecided"):
                match, text = attempt, heard.text
            if match is not None and (match.option is not None or match.reason == "undecided" and number == 1):
                break
        if likely is not None and match is not None and match.option is None and match.reason in ("unclear", "several") \
                and likely not in match.rejected and len(set(mumbled) - {likely}) == 0:
            match = Match(likely, 0.7, "sounds like it")    # "duck hands" can only be the duck hats
        if match is None:
            return
        self.heard_text = text.strip()
        option, confidence, reason = match.option, match.confidence, match.reason
        chance = None
        if option is None and own is None and reason in ("unclear", "several"):
            option, chance = yield from self.chooser.steps(text)
            confidence = round(0.8 * chance, 2)
            if option in match.rejected or chance < CHOOSER_SURE:
                option = None
        if self.trace is not None:
            self.trace.append(("match", round(self.seconds, 2), option, confidence, reason, chance))
        if option is not None:
            if self.option is None or option != self.option and confidence >= 0.8 and self.decided_by != "button":
                self._decide(option, confidence, "voice")
        elif self.option is None and self.phase == "question" and not in_between:
            self.reply_to = reason
        elif self.option is not None and self.phase == "reaction" and self.chatty and own is None:
            self.chat_text = self.heard_text            # not another choice: the child just tells something

    # ----------------------------------------------------------- directing

    def _decide(self, option, confidence, by):
        self.option, self.confidence, self.decided_by = option, confidence, by
        self._put(t="decision", option=option, confidence=confidence)
        if self.phase != "goodbye":
            self.phase, self.reply_to = "reaction", None
            self._stop_talking()
            self.answering = False
            if self.writing:
                self._drop_reply()
            self.talk.append(("Child", self.heard_text if by == "voice" else self.labels[option]))
            self._say("reaction:" + option)
            if self.chatty:
                self._write("The child has chosen and you have just answered that. Do not say the choice again. Now ask the child one short "
                            "silly question that a small child can answer at once, about what the child said. 10 words at most.", True)

    def _goodbye(self, line):
        self.phase = "goodbye"
        self._put(t="wrapup")
        self._say(line)

    def _write(self, task, question=None):
        self.writing, self.write_until = True, None
        self.work = self._reply(task, question)

    def _drop_reply(self):
        self.writing, self.write_until, self.work = False, None, None

    def _reply(self, task, question):
        """Generator run in the gaps: the writer's line about what the caller said, spoken in one go."""
        from .writer import tidy
        so_far = "\n".join(f"{who}: {text}" for who, text in self.talk[-7:])
        line = None
        for seed in range(3):
            raw = yield from self.engine.writer.steps([("user", f"The call so far:\n{so_far}\n\nYour turn. {task}")],
                                                      len(self.beat_seconds) + seed)
            line = tidy(raw, question=question)
            if self.trace is not None:
                self.trace.append(("wrote", round(self.seconds, 2), raw, line))
            if line is not None and line not in [text for _, text in self.talk]:
                break
            line = None
        if line is not None:
            # Sentence by sentence: the first is said while the next is made, so the answer comes as soon as one sentence is ready.
            import re
            spoken = []
            pieces = []                     # at least five words each: a very short piece is often said wrongly by the voice
            for sentence in re.findall(r"[^.!?]+[.!?]*", line):
                if pieces and len(pieces[-1].split()) < 5:
                    pieces[-1] += " " + sentence.strip()
                else:
                    pieces.append(sentence.strip())
            if len(pieces) > 1 and len(pieces[-1].split()) < 5:
                pieces[-2:] = [" ".join(pieces[-2:])]
            for n, sentence in enumerate(pieces):
                if not sentence or not self.writing:
                    continue
                clip = yield from make(self.engine.haru, self.engine.whisper, self.base, sentence, self.sound, 3,
                                       seed=len(self.beat_seconds) + n, whole=True, good=CLEAR)
                if self.trace is not None:
                    self.trace.append(("made", round(self.seconds, 2), sentence, clip and round(clip.errors, 2)))
                if clip is None or clip.errors > CLEAR:
                    break                   # rather leave the rest unsaid than say it wrongly
                yield from self._sound_of(clip)
                if not self.writing:        # too late, or something else is being said
                    break
                self.waiting.append(clip)
                spoken.append(clip.text)
            if spoken:
                self.talk.append(("You", " ".join(spoken)))
                self.asked_back |= bool(question) and spoken[-1].endswith("?")
        self.writing = False

    def _filler(self):
        """A little sound of surprise at once, so that nobody waits in silence for the reply."""
        self.fillers += 1
        # The caller's own little stories ("Hold on, my toast just jumped!"), in a new order every call and never twice;
        # only when they are used up the short common ones.
        if self.filler_order is None:
            self.filler_order = sorted((k for k in self.clips if k.startswith("filler:")), key=lambda k: hash((k, self.started)))
        if self.filler_order:
            self.waiting.append(self.clips[self.filler_order.pop(0)])
            return
        self.waiting.append(self.clips[("filler3", "filler", "filler2")[(self.fillers - 1) % 3]])

    def _waiting_for_reply(self, now):
        """True while the reply is being made. It must come within a few seconds after the character has fallen silent."""
        if not self.writing:
            return False
        if self.silent:
            self.write_until = self.write_until or now + WRITE_LIMIT
            if now > self.write_until:
                self._drop_reply()
                return False
        return True

    def _direct(self):
        """Once per beat: move the conversation along. True when the call is over."""
        now = self.seconds
        if self._button is not None:
            option, self._button = self._button, None
            if option != self.option or self.decided_by != "button":
                self._decide(option, 1.0, "button")
        if now > HARD_END:
            return True
        if self.phase == "goodbye":
            return self.silent and self.pause <= 0
        if self.phase == "reaction":
            if self.chat_text is not None and (self.writing or not self.silent) and not self.listener.talking and self.job is None:
                # The child went on talking: finish the sentence being said, leave the rest of the old reply, answer the newest thing.
                self._stop_talking()
                self._drop_reply()
                if self.trace is not None:
                    self.trace.append(("newer", round(self.seconds, 2), self.chat_text))
                return False
            if self._waiting_for_reply(now) or not self.silent or self.listener.talking or self.job is not None and not self.over_own_voice:
                return False
            if self.asked_back or self.chat_text is not None:
                self.phase = "chat"
            else:
                self._goodbye("goodbye")
            return False
        if self.phase == "chat":
            if self.chat_text is not None and not self.listener.talking and self.job is None:
                self.talk.append(("Child", self.chat_text))
                self.chat_text, self.asked_back = None, False
                self.exchanges += 1
                more = self.exchanges < EXCHANGES and now < CHAT_END
                if self.exchanges > EXCHANGES + 1:
                    self._goodbye("goodbye")
                    return False
                if not self.fillers or self.talk[-2:-1] != [("Child", self.filled)]:      # not two in a row
                    self._filler()
                self.filled = self.talk[-1][1]
                self._write("Say one very short silly thing about what the child just said, then ask the child one new short silly question. 12 words at most in all."
                            if more else "Say one last funny short sentence about what the child just said. Do not ask anything.", more)
                self.phase = "reaction"
            elif not self.listener.talking and self.job is None and now - self.last_activity > CHAT_PATIENCE:
                self._goodbye("goodbye")
            return False
        if self.phase == "opening":
            if self.silent:
                self.phase = "question"
            return False
        if self.answering:
            if not self._waiting_for_reply(now) and self.silent:        # the reply has been said (or will not come): back to the question
                self.answering = False
                self._say("back")
            return False
        if self.reply_to is not None and not self.listener.talking and self.job is None:
            reason, self.reply_to = self.reply_to, None
            self._stop_talking()
            self.talk.append(("Child", self.heard_text))
            if reason != "several" and self.chatty and self.answers < ANSWERS and now < SOFT_END - 12:
                self.answers += 1
                self._filler()
                self._write("The child has not chosen yet. Answer what the child just said in one short sentence. Do not ask anything.", False)
                self.answering = True
            else:
                self._ask_again("back" if reason == "undecided" else "again")
        elif not self.silent or self.listener.talking or self.job is not None:
            pass
        elif now > SOFT_END:
            self._goodbye("give_up")
        elif self.talked_over and now - self.last_activity > TALKED_OVER:
            self.talked_over = False
            self._ask_again("again", counts=False)      # "Sorry, what did you say?" at once, not after a long silence
        elif now - self.last_activity > self.patience:
            self.talked_over = False
            self._ask_again("silent")
        return False

    def _ask_again(self, key, counts=True):
        self.asked_again += counts
        if self.asked_again > 2:
            self._goodbye("give_up")
        else:
            key = "back" if key == self.asked_with == "again" else "again" if key == self.asked_with else key
            self.asked_with = key       # never the same words twice
            self._say(key)
