"""Haru as an actor: listens all the time, speaks only lines that have been checked.

Haru's input at every 133 ms frame is the sum of its own last text token, its own last sound
(a latent) and the caller's sound. That allows three things used here:

- `Take`: writing our words into the text stream makes the character say them in its own
  voice. A take is made faster than real time, on a copy of the conversation, and kept as
  tokens and latents (a `Clip`). Takes that come out wrong are never heard.
- `Take` without words: Haru answers freely to what it has heard, one short sentence.
- `Live`: the conversation itself. It plays clips by feeding their tokens and latents, so
  Haru knows exactly what it has said and goes on listening meanwhile (full duplex).

Built on haru_mlx (Apache-2.0). Everything runs on the thread that loaded the model.
"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass

import mlx.core as mx
import mlx.nn as nn
import numpy as np
from haru_mlx.config import HaruConfig
from haru_mlx.models.haru import HaruModel
from haru_mlx.prompt import build_prompt, silence_latent
from tokenizers import Tokenizer

from .safety import unwanted

FRAME = 3200
QUIET = 0.004         # rms below this counts as silence
LETTERS_PER_FRAME = 2  # about 15 letters per second
NOISE, GUIDANCE = 0.75, 1.5


def load_haru(folder):
    """Load the 8-bit checkpoint (already converted to the MLX layout; safetensors only)."""
    config = json.loads((folder / "quant.json").read_text())
    model = HaruModel(HaruConfig.from_file(folder / "config.json"))
    for layer in model.lm.layers:
        nn.quantize(layer, group_size=config["group_size"], bits=config["bits"])
    model.lm.embed_tokens = model.lm.embed_tokens.to_quantized(group_size=config["group_size"], bits=config["bits"])
    model.load_weights(str(folder / "model.safetensors"), strict=True)
    model.lm.compile()
    mx.eval(model.parameters())
    model.tokenizer = Tokenizer.from_file(str(folder / "tokenizer.json"))
    model.eval()
    return model


def copy_cache(layer):
    """A layer's state as of now, independent of the original."""
    copy = object.__new__(type(layer))
    copy.__dict__.update(layer.__dict__)
    if getattr(layer, "keys", None) is not None:
        # Writing into an array changes the Python object, so each copy needs its own.
        copy.keys, copy.values = layer.keys[...], layer.values[...]
    return copy


class State:
    """Where a conversation stands: everything the next frame depends on."""

    def __init__(self, cache, hidden):
        self.cache, self.hidden = cache, hidden

    def copy(self):
        return State([copy_cache(layer) for layer in self.cache], self.hidden)

    def arrays(self):
        return [self.hidden, *(a for layer in self.cache for a in layer.arrays())]


def read_prompt(model, card, reference):
    """Card and voice clip -> State. Takes most of a second."""
    prompt = build_prompt(model.config, model.codec, model.tokenizer, card, reference, False, mx.random.key(0))
    cache, hidden = model.new_cache(), None
    for start in range(0, prompt.length, 512):
        span = slice(start, min(prompt.length, start + 512))
        hidden = model(model.embed(prompt.tokens[None, span], prompt.model_latents[None, span], prompt.user_latents[None, span],
                                   prompt.model_mask[None, span], prompt.user_mask[None, span]), cache)[:, -1]
        mx.eval(hidden, [a for layer in cache for a in layer.arrays()])
    return State(cache, hidden)


def advance(model, state, token, latent, user_latent):
    """One frame. token: int, latents [1, 1, D]."""
    state.hidden = model(model.embed(mx.array([[token]]), latent, user_latent), state.cache)[:, -1]


@dataclass
class Clip:
    """A line ready to be played."""
    tokens: list
    latents: np.ndarray     # [frames, D] float32
    words: list             # [(frame at which it is heard, word)]
    text: str = ""
    errors: float = 0.0     # word errors of a transcription of the sound
    sound: object = None    # finished 24 kHz int16 samples instead of latents (animals)

    def sentence_starts(self):
        """Frames at which a new sentence begins, where one can stop without cutting anything off."""
        return {int(b[0]) for a, b in zip(self.words, self.words[1:]) if a[1][-1] in ".!?"}

    def save(self, path):
        np.savez(path, tokens=np.array(self.tokens, dtype=np.int32), latents=self.latents.astype(np.float16),
                 starts=np.array([s for s, _ in self.words], dtype=np.float32), words=np.array([w for _, w in self.words]),
                 text=np.array(self.text), errors=np.array(self.errors),
                 **({} if self.sound is None else {"sound": self.sound}))

    @classmethod
    def load(cls, path):
        with np.load(path, allow_pickle=False) as f:
            return cls(f["tokens"].tolist(), f["latents"].astype(np.float32),
                       list(zip(f["starts"].tolist(), f["words"].tolist())), str(f["text"]), float(f["errors"]),
                       f["sound"] if "sound" in f.files else None)


def render(model, clip, effect=None):
    """The sound of a clip, 24 kHz float32."""
    _, decoder = model.codec.init_state()
    out = []
    for latent in clip.latents:
        audio, *decoder = model.codec._decode(mx.array(latent[None]), *decoder)
        mx.eval(audio, decoder)
        audio = np.clip(np.array(audio), -1, 1)
        out.append(effect.process(audio) if effect else audio)
    return np.concatenate(out)


class Take:
    """One attempt to say something, on a copy of a conversation."""

    def __init__(self, model, state, seed, temperature=0.6):
        self.model, self.state, self.temperature = model, state.copy(), temperature
        self.key = mx.random.key(seed)
        _, self.decoder = model.codec.init_state()
        self.silence = silence_latent(model.codec)[None, None]
        self.pad, self.eop = model.config.pad_token_id, model.config.eop_token_id
        self.silent_ids = mx.array([self.pad, self.eop])
        self.frames = []    # (token, latent, rms)
        self.phrases = []   # (text, first frame, one past the last frame)

    def _random(self):
        self.key, key = mx.random.split(self.key)
        return key

    def _scores(self):
        scores = self.model.logits(self.state.hidden)
        scores[:, self.silent_ids] = self.model.logits_fp32(self.state.hidden, self.silent_ids)
        eos = self.model.config.eos_token_id
        if eos is not None:
            scores[:, eos] = -mx.inf
        return scores[0]

    def _frame(self, token):
        model = self.model
        noise = NOISE * mx.random.normal((1, model.config.latent_dim), key=self._random()).astype(model.dtype)
        latent = model.unscale_latents(model.head.sample(self.state.hidden, noise, GUIDANCE))
        audio, *self.decoder = model.codec._decode(latent, *self.decoder)
        rms = mx.sqrt(mx.mean(mx.square(audio)))
        advance(model, self.state, token, latent[None], self.silence)
        mx.eval(latent, rms, self.decoder, self.state.arrays())
        self.frames.append((token, np.array(latent[0], dtype=np.float32), float(rms)))
        return float(rms)

    def _piece(self, token):
        return self.model.tokenizer.decode([token], skip_special_tokens=False)

    def phrase(self, text):
        """Generator, one step per frame. Returns True if the phrase was spoken."""
        tokens = self.model.tokenizer.encode(" " + text, add_special_tokens=False).ids
        first, left, paused, waited, voiced, quiet = len(self.frames), list(tokens), 0, 0, 0, 0
        token = self.eop        # announces speech, as in its training
        while True:
            rms = self._frame(token)
            yield
            voiced, quiet = (voiced + 1, 0) if rms >= QUIET else (voiced, quiet + 1)
            expected = len(text) / LETTERS_PER_FRAME * (1 - len(left) / len(tokens))
            if quiet >= 9 and voiced < 0.4 * max(expected, 1):
                return False    # the voice didn't start, or lost its place
            if not left:
                waited += 1
                if quiet >= 3 and voiced >= 0.45 * expected:
                    break
                if waited > expected + 12:
                    return False
                token = self.pad
                continue
            scores = self._scores()
            pad = float(scores[self.pad])
            scores[self.silent_ids] = -mx.inf
            wants = max(float(scores.max()), float(scores[left[0]]))
            if len(left) == len(tokens) or wants > pad or paused >= 9 or not self._piece(left[0])[:1].isspace():
                token, paused = left.pop(0), 0
            else:
                token, paused = self.pad, paused + 1
        self.phrases.append((text, first, len(self.frames)))
        return True

    def mark(self):
        return self.state.copy(), list(self.decoder), list(self.frames), list(self.phrases)

    def back_to(self, mark):
        state, decoder, frames, phrases = mark
        self.state, self.decoder, self.frames, self.phrases = state.copy(), list(decoder), list(frames), list(phrases)

    def so_far(self):
        return self._clip(" ".join(text for text, _, _ in self.phrases))

    def answer(self, longest=14):
        """Generator. Haru's own reply: one sentence, or None if it came to no good end."""
        ids, text, voiced, quiet, waited, done = [], "", 0, 0, 0, False
        token = self.eop
        for _ in range(60):
            rms = self._frame(token)
            yield
            voiced, quiet = (voiced + 1, 0) if rms >= QUIET else (voiced, quiet + 1)
            if done:
                waited += 1
                if quiet >= 1 and waited >= 2 and voiced >= 0.45 * len(text) / LETTERS_PER_FRAME:
                    text = text.strip()
                    self.phrases.append((text, 0, len(self.frames)))
                    return self._clip(text)
                if waited > len(text) / LETTERS_PER_FRAME + 8:
                    return None
                token = self.pad
                continue
            if quiet >= 9:
                return None
            scores = self._scores()
            if not ids or token == self.eop:
                scores[self.silent_ids] = -mx.inf
            gumbel = mx.random.gumbel(scores.shape, key=self._random())
            best = mx.argpartition(-scores, kth=24)[:25]
            token = int(best[mx.argmax(scores[best] / self.temperature + gumbel[best])])
            if token in (self.pad, self.eop):
                continue
            ids.append(token)
            text = self.model.tokenizer.decode(ids, skip_special_tokens=False)
            if unwanted(text) or len(text.split()) > longest:
                return None
            done = text.rstrip()[-1:] in ("?", "!", ".") and len(text.split()) >= 2 \
                and not re.search(r"\b(Mr|Mrs|Dr)\.$", text.strip())
        return None

    def _clip(self, text):
        """Cut long pauses and find out when each word is heard."""
        keep, quiet = [], 3
        for index, (_, _, rms) in enumerate(self.frames):
            quiet = quiet + 1 if rms < QUIET else 0
            if quiet <= 3:
                keep.append(index)
        words = []
        for phrase, first, last in self.phrases:
            sounding = [i for i in range(first, last) if self.frames[i][2] >= 2 * QUIET]
            if not sounding:
                return None
            places = [keep.index(i) for i in sounding]
            parts, done = phrase.split(), 0
            for word in parts:
                words.append((float(places[int(done / len(phrase) * len(places))]), word))
                done += len(word) + 1
        # Words that fell into a cut pause move to the next free frame, so that Haru's memory has them all.
        tokens, late, kept = [], [], set(keep)
        for index, (token, _, _) in enumerate(self.frames):
            if token != self.pad:
                late.append(token)
            if index in kept:
                tokens.append(late.pop(0) if late else self.pad)
        return Clip(tokens, np.stack([self.frames[i][1] for i in keep]), words, text)


class Live:
    """The conversation the caller is in. One `step` per 133 ms."""

    def __init__(self, model, state):
        from haru_mlx.models.vibevoice_codec import CodecStream
        self.model, self.state = model, state
        self.codec = CodecStream(model.codec)
        self.silence = silence_latent(model.codec)[None, None]
        self.pad = model.config.pad_token_id
        self.key = mx.random.key(1)

    def step(self, microphone, token=None, latent=None):
        """Plays one frame (or silence) and hears one. Returns 3200 samples."""
        model = self.model
        self.key, key = mx.random.split(self.key)
        self.codec.feed(mx.array(microphone))
        user = model.codec.sample(self.codec.pop(), key)
        now = self.silence if latent is None else mx.array(latent)[None, None]
        audio = self.codec.decode(now)[0]
        advance(model, self.state, self.pad if token is None else token, now, user)
        mx.eval(audio, self.state.arrays(), self.codec.arrays())
        return np.clip(np.array(audio, dtype=np.float32), -1, 1) if latent is not None else np.zeros(FRAME, dtype=np.float32)


class Chooser:
    """Asks Haru's language model, as plain text, what the caller meant. Used when the words alone
    don't settle it ("make it all soapy" -> bubble bath). The question is read once per call."""

    LETTERS = "ABCDEFG"
    TEXT = ("A caller asks a child: \"{question}\"\nPossible answers:\n{options}\n{none}) none of these, or unclear\n"
               "Say which answer the child means, with one letter.", "The child says: \"{heard}\"")

    def __init__(self, model, question, options):
        self.model = model
        self.ids = [o[0] for o in options]
        self.letters = self.LETTERS[: len(options) + 1]
        head, self.ask = self.TEXT
        rows = "\n".join(f"{letter}) {label}" + (f" ({', '.join(hints)})" if hints else "")
                         for letter, (_, label, hints) in zip(self.letters, options))
        encode = lambda text: model.tokenizer.encode(text, add_special_tokens=False).ids
        self.encode = encode
        head = head.format(question=question, options=rows, none=self.letters[-1])
        self.prefix = encode(f"<|im_start|>system\n{head}<|im_end|>\n")
        self.letter_ids = mx.array([encode(letter)[0] for letter in self.letters])
        self.cache = None

    def _run(self, ids, cache):
        return self.model(self.model.embed(mx.array([ids])), cache)

    def steps(self, heard):
        """Generator: yields between pieces of work of a few ms; returns (option or None, probability)."""
        if self.cache is None:
            cache = self.model.new_cache()
            for start in range(0, len(self.prefix), 48):
                mx.eval(self._run(self.prefix[start:start + 48], cache), [a for c in cache for a in c.arrays()])
                yield
            self.cache = cache
        if heard is None:
            return None, 0.0
        cache = [copy_cache(c) for c in self.cache]
        tail = self.encode(f"<|im_start|>user\n{self.ask.format(heard=heard[:160])}<|im_end|>\n"
                           "<|im_start|>assistant\n<think>\n\n</think>\n\n")
        hidden = None
        for start in range(0, len(tail), 48):
            hidden = self._run(tail[start:start + 48], cache)
            mx.eval(hidden, [a for c in cache for a in c.arrays()])
            yield
        chances = np.array(mx.softmax(self.model.logits(hidden[:, -1])[0][self.letter_ids]))
        best = int(chances.argmax())
        return (self.ids[best] if best < len(self.ids) else None), float(chances[best])
