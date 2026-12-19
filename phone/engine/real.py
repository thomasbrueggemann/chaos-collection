"""The real engine: Haru-4B (full duplex speech model) plays the character, Whisper and a
word matcher listen for the decision, dsp.py makes it squeak.

Everything the caller hears has been spoken by Haru before and checked by Whisper: the script
(question, reactions, goodbye) long before the call, see studio.py; answers to other things the
caller says in the gaps of the running call, a moment before they are heard. So the words on the
screen are the words in the ear. Haru listens all the time, also while the character speaks.

Thread model: one worker thread owns everything MLX. During a call it runs a 133 ms beat;
speech recognition and answers are cut into small steps that fill the gaps between two beats.

Privacy: audio and text stay in memory. Nothing here writes or logs them.
"""
from __future__ import annotations

import asyncio
import gc
import json
import queue
import threading
import time
from concurrent.futures import Future
from pathlib import Path

from . import EngineError
from .decision import Match, Matcher, english, words
from .download import MODELS, HARU, WHISPER, fetch, missing_bytes
from .studio import Shelf, check, finish, make

RATE = 24000
FRAME = 3200
BEAT = FRAME / RATE
PERSONAS = Path(__file__).resolve().parent.parent / "personas"

SOFT_END = 45.0          # from here on the character says goodbye
HARD_END = 73.0
LISTEN_SECONDS = 12      # what Whisper is given, padded with silence; 6 s is faster but mishears more
CHOOSER_SURE = 0.95      # below this the language model is only guessing
ANSWER_PATIENCE = 6.0    # seconds of silence before asking again
PAUSE = 2                # beats between two lines
ANSWER_LIMIT = 4.5       # seconds an answer may take to think up
FREE_ANSWERS = 0         # per call; off, because too many of them made no sense (measure_answers.py)
ECHO_SHARE = 0.6         # so much of a sound explained by the loudspeaker: not the caller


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
        self._preparing = None
        self.haru = self.whisper = None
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
        self._progress("load", 1.0, "")

    def _warm_up(self):
        """One short silent call compiles every Metal kernel, so that the first real call doesn't stutter."""
        import numpy as np
        from .steering import Take
        self._progress("warmup", 0.0, "")
        options = [{"id": "a", "label": "Duck"}, {"id": "b", "label": "Goose"}]
        call = LiveCall(self, {"character": "grandma", "opening": "Hello! Duck or goose?", "options": options}, None)
        call.prefill()
        self._progress("warmup", 0.3, "")
        for _ in range(8):
            call.session.step(np.zeros(FRAME, dtype=np.float32))
        finish(Take(self.haru, call.session.state, 1).answer())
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

    async def start_call(self, call, lang="en"):
        # `lang` belongs to the contract; the game is in English only.
        if not self._ready:
            raise RuntimeError("prepare() has not finished")
        if self._active is not None:
            await self._active.close()
        live = LiveCall(self, call, asyncio.get_running_loop())
        self._active = live
        await self._worker.run(live.get_ready)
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
        for key in ("goodbye", "again", "silent", "back", "filler", "give_up"):
            texts[key] = lines[key].format(choices=choices)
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
            event = await self._events.get()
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
        from .dsp import VoiceEffect
        from .steering import Chooser, Live, read_prompt
        self.effect = VoiceEffect(dict(self.sound))
        self.base = read_prompt(self.engine.haru, self.card(), self.engine.reference(self.role["voice"]))
        self.session = Live(self.engine.haru, self.base.copy())
        options = [(o["id"], self.labels[o["id"]].rstrip("!?. "), english(o.get("hints"), [])[:4]) for o in self.options]
        self.chooser = Chooser(self.engine.haru, self.opening, options)

    def get_ready(self):
        self.prefill()
        self.clips = {}
        for key, text in self.texts.items():
            clip = self.engine.shelf.get(self.role["voice"], text)
            if clip is not None:
                self.clips[key] = clip
        missing = [key for key in self.texts if key not in self.clips]
        if missing == ["opening"]:      # the game has a new question: there is just time to learn it
            started = time.perf_counter()
            for _ in self._make("opening", 2):
                if time.perf_counter() - started > 9:       # the server waits 15 s in all
                    break
            missing = [key for key in self.texts if key not in self.clips]
        if missing:
            self.release()
            raise EngineError("lines", "This caller has no prepared lines; run python -m engine.studio")

    def _make(self, key, tries=4):
        clip = yield from make(self.engine.haru, self.engine.whisper, self.base, self.texts[key], self.sound, tries)
        if clip is not None:
            self.clips[key] = clip
            if clip.errors <= 0.1:
                self.engine.shelf.put(self.role["voice"], self.texts[key], clip)

    def release(self):
        """Give the memory back. Worker thread."""
        import mlx.core as mx
        self.session = self.chooser = self.base = self.effect = None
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
        self.said = []              # (second, word) as heard by the caller
        self.asked_again = self.answers = 0
        self.asked_with = None
        self.job = self.work = None  # recognition / thinking up an answer: generators for the gaps
        self.reply_to = None        # something to react to that was no choice
        self.thinking_until = None
        self.last_activity = self.last_spoken = 0.0
        begin = self.started = time.perf_counter()
        beat = 0
        try:
            self._put(t="mouth", v=0.0)
            self._say("opening")
            while not self._closing:
                beat += 1
                due = begin + beat * BEAT
                self._fill_gap(due)
                now = time.perf_counter()
                if now > due + 1.0:         # the Mac was asleep or badly overloaded: start the beat afresh
                    begin = now - beat * BEAT
                microphone = self._take_mic()
                self.seconds = now - self.started
                played = self._speak_and_listen(microphone)
                self.beat_seconds.append(time.perf_counter() - now)
                self.late.append(time.perf_counter() - due)
                self._hear(microphone, played)
                if self._direct():
                    break
        except Exception as error:
            self.error = error      # the call ends; tests look here
            raise
        finally:
            self.seconds = time.perf_counter() - self.started
            self._put(t="mouth", v=0.0)
            self._put(t="end")
            self.job = self.work = None
            self.release()

    def _fill_gap(self, due):
        while not self._closing:
            left = due - time.perf_counter()
            if left <= 0:
                return
            if self.job is not None and left > 0.018:
                try:
                    next(self.job)
                except StopIteration:
                    self.job = None
            elif self.job is None and self.work is not None and left > 0.35 * BEAT:
                try:
                    next(self.work)
                except StopIteration:
                    self.work = None
            else:
                time.sleep(min(left, 0.004))

    # ------------------------------------------------------------ speaking

    def _say(self, key):
        """Put a line of the script after what is being said."""
        self.waiting.append(self.clips[key])

    def _stop_talking(self):
        """Drop what hasn't begun, finish the sentence that has."""
        self.waiting.clear()
        self.interrupt = self.clip is not None

    @property
    def silent(self):
        return self.clip is None and not self.waiting

    def _speak_and_listen(self, microphone):
        """One beat: 133 ms of the current line go out (or silence), 133 ms of the caller come in."""
        import numpy as np
        from .dsp import mouth_level
        if self.clip is not None and (self.place >= len(self.clip.tokens)
                                      or self.interrupt and self.place in self.clip.sentence_starts()):
            self.clip, self.interrupt, self.pause = None, False, PAUSE
        if self.clip is None and self.waiting and self.pause <= 0:
            self.clip, self.place = self.waiting.pop(0), 0
        self.pause -= self.clip is None
        ear = self.canceller.ahead(microphone)
        if self.clip is None:
            audio = self.effect.process(self.session.step(ear))
        else:
            audio = self.effect.process(self.session.step(ear, self.clip.tokens[self.place], self.clip.latents[self.place]))
            for start, word in self.clip.words:
                if int(start) == self.place:
                    self._put(t="say", text=" " + word)
                    self.said.append((self.seconds, word))
            self.place += 1
            self.last_activity = self.last_spoken = self.seconds
        audio = np.clip(audio, -1, 1)
        self._put(t="audio", pcm=(audio * 32767).astype("<i2").tobytes())
        self._put(t="mouth", v=mouth_level(audio))
        return audio

    # ----------------------------------------------------------- listening

    def _hear(self, microphone, played):
        import numpy as np
        clean = self.canceller.push(played, microphone)
        self.energies = (self.energies + [(float(np.dot(microphone, microphone)), float(np.dot(clean, clean)))])[-80:]
        utterance = self.listener.push(clean, microphone)
        if self.listener.talking and not self._mostly_echo(2):
            self.last_activity = self.seconds
        if utterance is None or self.phase == "goodbye":
            return
        beats = int(len(utterance) / 16000 / BEAT) + 1
        if self._mostly_echo(beats) or self._mostly_echo(beats, 0.25) and self.canceller.sounds_like_echo(beats):
            if self.trace is not None:
                self.trace.append(("echo", round(self.seconds, 2)))
            return
        self.job = self._understand(utterance)

    def _mostly_echo(self, beats, share=ECHO_SHARE):
        raw, clean = (sum(e[i] for e in self.energies[-beats:]) for i in (0, 1))
        return clean < (1 - share) * raw

    def _understand(self, audio):
        """Generator run in the gaps: sound -> text -> option."""
        from .listen import lowered
        match, text, unsure = None, "", None
        # Something unclear said while the character talks (or a rest of echo) is no reason to start over.
        length = len(audio) / 16000
        in_between = self.seconds - self.last_spoken < length - 0.4
        # Whisper knows few children: a slightly lowered voice is understood better. If the first try
        # makes no sense, there is a second one without any hint about the expected words.
        for sound, prompt in ((lowered(audio, -3), self.vocabulary), (lowered(audio, -2), "")):
            heard = yield from self.engine.whisper.steps(sound, prompt=prompt, max_tokens=32,
                                                         seconds=LISTEN_SECONDS)
            if self.trace is not None:
                self.trace.append(("heard", round(self.seconds, 2), heard.text, round(heard.logprob, 2), round(heard.no_speech, 3)))
            if heard.no_speech > 0.6 or heard.logprob < -1.5 or not words(heard.text):
                continue
            attempt = self.matcher.match(heard.text)
            if attempt.option is not None and heard.logprob < -0.8:     # mumbled: both tries must agree
                if unsure is None and prompt:
                    unsure = attempt.option
                    match, text = Match(None, 0.0, "mumbled"), heard.text
                    continue
                if unsure != attempt.option:
                    continue
            if match is None or attempt.option is not None or match.reason == "undecided":
                match, text = attempt, heard.text
            if match.option is not None:
                break
        if match is None:
            return
        option, confidence, reason = match.option, match.confidence, match.reason
        chance = None
        if option is None and reason in ("unclear", "several"):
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

    # ----------------------------------------------------------- directing

    def _decide(self, option, confidence, by):
        self.option, self.confidence, self.decided_by = option, confidence, by
        self._put(t="decision", option=option, confidence=confidence)
        if self.phase != "goodbye":
            if self.thinking_until is not None:
                self.work = None
            self.phase, self.reply_to, self.thinking_until = "reaction", None, None
            self._stop_talking()
            self._say("reaction:" + option)

    def _goodbye(self, line):
        self.phase = "goodbye"
        self._put(t="wrapup")
        self._say(line)

    def _answer(self):
        """Generator run in the gaps: Haru's own answer to what it has just heard, if it's a good one."""
        from .steering import Take
        for seed in range(2):
            clip = yield from Take(self.engine.haru, self.session.state, len(self.beat_seconds) + seed).answer()
            if clip is not None:
                heard = yield from check(self.engine.haru, self.engine.whisper, clip, self.sound)
                if self.trace is not None:
                    self.trace.append(("answer", round(self.seconds, 2), clip.text, heard, round(clip.errors, 2)))
                if clip.errors <= 0.2 and self.thinking_until is not None:
                    self.waiting.append(clip)
                    break
        self.thinking_until = None if self.thinking_until is None else 0.0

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
            if self.silent and not self.listener.talking and self.job is None:
                self._goodbye("goodbye")
            return False
        if self.phase == "opening":
            if self.silent:
                self.phase = "question"
            return False
        if self.thinking_until is not None:
            if now > self.thinking_until:       # the answer is ready, or it took too long
                self.thinking_until = self.work = None
                self._say("back")
            return False
        if self.reply_to is not None and not self.listener.talking and self.job is None:
            reason, self.reply_to = self.reply_to, None
            self._stop_talking()
            if reason != "several" and not self.only_script and self.answers < FREE_ANSWERS and now < SOFT_END - 12:
                self.answers += 1
                self.thinking_until = now + ANSWER_LIMIT
                self.work = self._answer()
                self._say("filler")
            else:
                self._ask_again("back" if reason == "undecided" else "again")
        elif not self.silent or self.listener.talking or self.job is not None:
            pass
        elif now > SOFT_END:
            self._goodbye("give_up")
        elif now - self.last_activity > ANSWER_PATIENCE:
            self._ask_again("silent")
        return False

    def _ask_again(self, key):
        self.asked_again += 1
        if self.asked_again > 2:
            self._goodbye("give_up")
        else:
            key = "back" if key == self.asked_with == "again" else "again" if key == self.asked_with else key
            self.asked_with = key       # never the same words twice
            self._say(key)
