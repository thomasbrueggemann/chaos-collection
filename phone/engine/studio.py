"""Prepares the scripted lines: every line is spoken several times by Haru, written down by Whisper,
and the take that matches its text best is kept. The call then plays takes that are known to be good.

Finished takes lie in personas/lines (made with tools below, part of the game) or, for texts the game
has changed since, in a cache folder next to the models. They hold the model's own compressed sound.

    python -m engine.studio [--tries N] [--only situation,...]      from the folder phone/
makes what is missing in personas/lines for every situation and everyone who can ring."""
from __future__ import annotations

import hashlib
import re

import numpy as np

from .decision import normalize
from .safety import unwanted

NUMBERS = {"100": "a hundred", "500": "five hundred", "1": "one", "2": "two", "3": "three", "9000": "nine thousand"}
SAME = {"ok": "okay", "mustache": "moustache", "grey": "gray", "dress": "dress", "hay": "hey", "yoohoo": "yoo hoo", "doctor": "dr",
        "bye": "bye", "favourite": "favorite", "colour": "color", "byebye": "bye bye", "mummy": "mommy", "hee": "he", "haha": "ha ha",
        "barbeque": "barbecue", "cosy": "cozy"}


def spoken_words(text):
    text = re.sub(r"\d+", lambda m: NUMBERS.get(m.group(0), m.group(0)), normalize(text).replace("-", " "))
    found = re.findall(r"[a-z0-9]+", text)
    return " ".join(SAME.get(w, w) for w in found).split()


def word_errors(wanted, heard):
    """Edits between the two texts per wanted word; spaces inside words don't matter."""
    a, b = spoken_words(wanted), spoken_words(heard)
    if "".join(a) == "".join(b):
        return 0.0
    row = list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        old, row = row, [i]
        for j, y in enumerate(b, 1):
            row.append(min(old[j] + 1, row[j - 1] + 1, old[j - 1] + (x != y)))
    return row[-1] / max(1, len(a))


def transcribe_steps(whisper, audio24k):
    from scipy.signal import resample_poly
    sound = resample_poly(audio24k, 2, 3).astype(np.float32)
    sound = np.concatenate([np.zeros(3200, dtype=np.float32), sound])
    return (yield from whisper.steps(sound, prompt="", max_tokens=120, seconds=12 if len(sound) < 11 * 16000 else 30))


def render_steps(model, clip, effect):
    """Like steering.render, one frame per step."""
    import mlx.core as mx
    _, decoder = model.codec.init_state()
    out = []
    for latent in clip.latents:
        audio, *decoder = model.codec._decode(mx.array(latent[None]), *decoder)
        mx.eval(audio, decoder)
        out.append(effect.process(np.clip(np.array(audio), -1, 1)))
        yield
    return np.concatenate(out)


def check(model, whisper, clip, sound):
    """Generator. Puts the word errors of the finished sound into the clip."""
    from .dsp import VoiceEffect
    audio = yield from render_steps(model, clip, VoiceEffect(dict(sound)))
    heard = yield from transcribe_steps(whisper, audio)
    clip.errors = word_errors(clip.text, heard.text) + 2 * bool(unwanted(heard.text))   # sounds like a bad word
    return heard.text


def make(model, whisper, state, text, sound, tries=6, seed=0, log=None, whole=False, good=0.0):
    """Generator. Builds the line sentence by sentence: each is tried until Whisper understands the
    line so far, and the best try is kept. Returns a Clip or None. whole: all sentences in one go, which is quicker.
    good: no more tries once so few words are misheard."""
    from .steering import Take
    take, best = Take(model, state, seed), None
    for sentence in [text] if whole else re.findall(r"[^.!?]+[.!?]*", text):
        if not sentence.strip():
            continue
        before, best, after = take.mark(), None, None
        for attempt in range(tries + 4):    # some tries fall silent; they cost little
            take.back_to(before)
            if not (yield from take.phrase(sentence.strip())):
                continue
            clip = take.so_far()
            if clip is None:
                continue
            heard = yield from check(model, whisper, clip, sound)
            if log:
                log(attempt, clip, heard)
            if best is None or clip.errors < best.errors:
                best, after = clip, take.mark()
            tries_left = attempt + 1 < tries
            if best.errors <= good or not tries_left:
                break
        if best is None:
            return None
        take.back_to(after)
    return best


def make_animal(model, whisper, state, text, sound, tries=6, seed=0):
    """An animal's line: synthetic noises where the text says so, the few human words by Haru.
    Returns (Clip with finished sound, what Whisper heard)."""
    from .dsp import ANIMAL, VoiceEffect, raccoon_noise
    from .steering import Clip
    best = None
    spoken = {}
    for attempt in range(tries):
        pieces, starts, length, errors, human = [], [], 0, 0.0, 0
        words = text.split()
        for index, word in enumerate(words):
            if ANIMAL.match(word):
                piece = raccoon_noise(word, seed + 100 * attempt + index)
            else:
                if word not in spoken or spoken[word][1] and attempt:
                    found = finish(make(model, whisper, state, word, sound, 8, seed + attempt))
                    if found is not None and (word not in spoken or found.errors < spoken[word][1]):
                        audio = finish(render_steps(model, found, VoiceEffect(dict(sound))))
                        loud = np.flatnonzero(np.abs(audio) > 0.02)
                        spoken[word] = audio[max(0, loud[0] - 240):loud[-1] + 1200], found.errors
                if word not in spoken:
                    return None, ""
                piece = spoken[word][0]
                errors, human = errors + spoken[word][1], human + 1
            starts.append((length / 3200, word))
            pause = np.zeros(int(24000 * (0.24 if word[-1] in "?!." else 0.06)), dtype=np.float32)
            pieces += [piece, pause]
            length += len(piece) + len(pause)
        audio = np.concatenate(pieces)
        audio = np.concatenate([audio, np.zeros(-len(audio) % 3200, dtype=np.float32)])
        heard = finish(transcribe_steps(whisper, audio)).text
        frames = len(audio) // 3200
        clip = Clip([0] * frames, np.zeros((frames, 1), dtype=np.float32), starts, text,
                    errors / max(1, human) + 2 * bool(unwanted(heard)), (np.clip(audio, -1, 1) * 32767).astype(np.int16))
        if best is None or clip.errors < best[0].errors:
            best = clip, heard
        if best[0].errors == 0:
            break
    return best


def finish(generator):
    while True:
        try:
            next(generator)
        except StopIteration as stop:
            return stop.value


class Shelf:
    """Where takes are kept. The first folder belongs to the game, the second is writable."""

    def __init__(self, shipped, cache):
        self.shipped, self.cache = shipped, cache
        self.loaded = {}

    @staticmethod
    def name(voice, text):
        return f"{voice}-{hashlib.sha1(text.encode()).hexdigest()[:16]}.npz"

    def get(self, voice, text):
        from .steering import Clip
        name = self.name(voice, text)
        if name not in self.loaded:
            for folder in (self.shipped, self.cache):
                path = folder / name
                if path.exists():
                    try:
                        clip = Clip.load(path)
                    except (OSError, ValueError, KeyError):
                        continue
                    if clip.text == text:
                        self.loaded[name] = clip
                        break
        return self.loaded.get(name)

    def put(self, voice, text, clip, folder=None):
        folder = folder or self.cache
        self.loaded[self.name(voice, text)] = clip
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / self.name(voice, text)
        clip.save(path.with_suffix(".tmp.npz"))
        path.with_suffix(".tmp.npz").replace(path)


def main():
    import argparse
    import sys
    import time
    from . import DEFAULT_MODELS_DIR
    from .real import HaruEngine, LiveCall, PERSONAS
    sys.path.insert(0, str(PERSONAS.parent / "tests" / "engine"))
    from game_situations import load, callers
    parser = argparse.ArgumentParser()
    parser.add_argument("--tries", type=int, default=8)
    parser.add_argument("--only", default="")
    parser.add_argument("--redo", type=float, default=9.0, help="also try again where the kept take has more word errors than this")
    options = parser.parse_args()
    engine = HaruEngine(DEFAULT_MODELS_DIR, lambda *a: None)
    engine._load()
    began, worst = time.time(), []
    for situation, base in load().items():
        if options.only and situation not in options.only.split(","):
            continue
        for character in callers(situation):
            call = dict(base, character=character, name=engine.cast["characters"][character]["name"])
            call["opening"] = {"en": base["opening"]["en"].replace("It's Bob!", f"It's {call['name']}!")}
            live = LiveCall(engine, call, None)
            todo = [(k, t) for k, t in live.texts.items()
                    if (c := engine.shelf.get(live.role["voice"], t)) is None or c.errors > options.redo]
            if todo:
                live.prefill()
                print(f"\n== {situation} / {character}  ({time.time() - began:.0f} s)", flush=True)
            for key, text in todo:
                old = engine.shelf.get(live.role["voice"], text)
                tries = []
                if live.role.get("animal"):
                    clip, heard = make_animal(engine.haru, engine.whisper, live.base, text, live.sound)
                    tries = [(clip, heard)]
                else:
                    clip = finish(make(engine.haru, engine.whisper, live.base, text, live.sound, options.tries,
                                   seed=0 if old is None else int(time.time()) % 100000,
                                   log=lambda n, c, heard: tries.append((c, heard))))
                if clip is None:
                    print("  FAILED", key, text, flush=True)
                    continue
                if old is None or clip.errors < old.errors:
                    engine.shelf.put(live.role["voice"], text, clip, PERSONAS / "lines")
                heard = next(h for c, h in tries if c is clip)
                worst.append(clip.errors)
                print(f"  {clip.errors:.2f} {len(tries)} tries {len(clip.tokens) / 7.5:.1f} s  {key}: {text}"
                      + (f"  <- {heard}" if clip.errors else ""), flush=True)
            live.release()
    print(f"\n{len(worst)} lines in {time.time() - began:.0f} s, mean word errors {np.mean(worst or [0]):.3f}")


if __name__ == "__main__":
    main()
