"""Whisper (large-v3-turbo, 4-bit) for short utterances of the caller.

A small inference-only version. Module layout and weight names follow mlx-whisper
(MIT, (c) 2023 Apple Inc.) and OpenAI Whisper (MIT). Differences: the encoder runs on
a few seconds instead of 30, and nothing here needs torch, numba or tiktoken.
Use only on the thread that loaded the model.
"""
from __future__ import annotations

import base64
import json
import math
import re
from dataclasses import dataclass
from pathlib import Path

import mlx.core as mx
import mlx.nn as nn
import numpy as np

RATE = 16000
N_FFT, HOP = 400, 160
EOT, SOT, TRANSCRIBE, PREV, NO_SPEECH, NO_TIMESTAMPS = 50257, 50258, 50360, 50362, 50363, 50364
ENGLISH = 50259
SPECIAL_FROM = 50257


@dataclass
class Heard:
    text: str
    logprob: float    # mean log probability of the tokens
    no_speech: float  # probability that there was no speech


class Attention(nn.Module):
    def __init__(self, width, heads):
        super().__init__()
        self.n_head = heads
        self.query = nn.Linear(width, width)
        self.key = nn.Linear(width, width, bias=False)
        self.value = nn.Linear(width, width)
        self.out = nn.Linear(width, width)

    def __call__(self, x, other=None, mask=None, cache=None):
        split = lambda y: y.reshape(*y.shape[:2], self.n_head, -1).transpose(0, 2, 1, 3)
        q = split(self.query(x))
        if other is not None and cache is not None:
            k, v = cache
        else:
            source = x if other is None else other
            k, v = split(self.key(source)), split(self.value(source))
            if other is None and cache is not None:
                k, v = mx.concatenate([cache[0], k], axis=2), mx.concatenate([cache[1], v], axis=2)
        y = mx.fast.scaled_dot_product_attention(q, k, v, scale=q.shape[-1] ** -0.5, mask=mask)
        return self.out(y.transpose(0, 2, 1, 3).reshape(*x.shape)), (k, v)


class Block(nn.Module):
    def __init__(self, width, heads, cross=False):
        super().__init__()
        self.attn = Attention(width, heads)
        self.attn_ln = nn.LayerNorm(width)
        if cross:
            self.cross_attn = Attention(width, heads)
            self.cross_attn_ln = nn.LayerNorm(width)
        self.mlp1 = nn.Linear(width, 4 * width)
        self.mlp2 = nn.Linear(4 * width, width)
        self.mlp_ln = nn.LayerNorm(width)

    def __call__(self, x, audio=None, mask=None, cache=(None, None)):
        y, own = self.attn(self.attn_ln(x), mask=mask, cache=cache[0])
        x = x + y
        cross = None
        if audio is not None:
            y, cross = self.cross_attn(self.cross_attn_ln(x), audio, cache=cache[1])
            x = x + y
        return x + self.mlp2(nn.gelu(self.mlp1(self.mlp_ln(x)))), (own, cross)


class Encoder(nn.Module):
    def __init__(self, d):
        super().__init__()
        width = d["n_audio_state"]
        self.conv1 = nn.Conv1d(d["n_mels"], width, 3, padding=1)
        self.conv2 = nn.Conv1d(width, width, 3, stride=2, padding=1)
        self.blocks = [Block(width, d["n_audio_head"]) for _ in range(d["n_audio_layer"])]
        self.ln_post = nn.LayerNorm(width)
        half = width // 2
        scale = np.exp(-math.log(10000) / (half - 1) * np.arange(half))
        angles = np.arange(d["n_audio_ctx"])[:, None] * scale[None]
        self._positions = mx.array(np.concatenate([np.sin(angles), np.cos(angles)], 1), dtype=mx.float16)

    def steps(self, mel, blocks=4):
        """Yields after every few blocks; the last value is the result."""
        x = nn.gelu(self.conv2(nn.gelu(self.conv1(mel))))
        x = x + self._positions[: x.shape[1]]
        for index, block in enumerate(self.blocks, 1):
            x, _ = block(x)
            if index % blocks == 0 and index < len(self.blocks):
                yield x
        yield self.ln_post(x)


class Decoder(nn.Module):
    def __init__(self, d):
        super().__init__()
        width = d["n_text_state"]
        self.token_embedding = nn.Embedding(d["n_vocab"], width)
        self.positional_embedding = mx.zeros((d["n_text_ctx"], width))
        self.blocks = [Block(width, d["n_text_head"], cross=True) for _ in range(d["n_text_layer"])]
        self.ln = nn.LayerNorm(width)

    def __call__(self, tokens, audio, cache):
        offset = 0 if cache[0][0] is None else cache[0][0][0].shape[2]
        x = self.token_embedding(tokens) + self.positional_embedding[offset:offset + tokens.shape[1]]
        mask = "causal" if tokens.shape[1] > 1 else None
        new = []
        for block, state in zip(self.blocks, cache):
            x, state = block(x, audio, mask=mask, cache=state)
            new.append(state)
        return self.token_embedding.as_linear(self.ln(x)), new


class Whisper(nn.Module):
    def __init__(self, dims):
        super().__init__()
        self.encoder = Encoder(dims)
        self.decoder = Decoder(dims)
        self.n_mels = dims["n_mels"]
        self._window = mx.array(np.hanning(N_FFT + 1)[:-1], dtype=mx.float32)
        self._filters = mx.array(_mel_filters(self.n_mels), dtype=mx.float32)
        self._bytes, self._ranks = [], {}

    @classmethod
    def load(cls, folder):
        folder = Path(folder)
        dims = json.loads((folder / "config.json").read_text())
        quantization = dims.pop("quantization", None)
        model = cls(dims)
        weights = mx.load(str(folder / "model.safetensors"))
        weights.pop("alignment_heads", None)
        if quantization:
            nn.quantize(model, **quantization, class_predicate=lambda path, module:
                        hasattr(module, "to_quantized") and f"{path}.scales" in weights)
        model.load_weights(list(weights.items()), strict=True)
        mx.eval(model.parameters())
        for line in (folder / "multilingual.tiktoken").read_bytes().splitlines():
            token, rank = line.split()
            token = base64.b64decode(token)
            model._ranks[token] = int(rank)
            model._bytes.append(token)
        return model

    # ---------------------------------------------------------------- text

    def encode_text(self, text):
        ids = []
        for word in re.findall(r" ?[^\W\d_]+| ?\d+| ?[^\w\s]+", text):
            parts = [bytes([b]) for b in word.encode()]
            while len(parts) > 1:
                ranked = [(self._ranks.get(a + b, 1 << 30), i) for i, (a, b) in enumerate(zip(parts, parts[1:]))]
                rank, i = min(ranked)
                if rank == 1 << 30:
                    break
                parts[i:i + 2] = [parts[i] + parts[i + 1]]
            ids += [self._ranks[p] for p in parts]
        return ids

    def decode_text(self, ids):
        return b"".join(self._bytes[i] for i in ids if i < len(self._bytes)).decode("utf-8", "replace")

    # --------------------------------------------------------------- audio

    def mel(self, audio, seconds):
        n = int(seconds * RATE)
        audio = np.asarray(audio, dtype=np.float32)[-n:]
        padded = np.zeros(n + N_FFT, dtype=np.float32)
        padded[N_FFT // 2:N_FFT // 2 + len(audio)] = audio
        x = mx.as_strided(mx.array(padded), shape=(n // HOP, N_FFT), strides=(HOP, 1))
        power = mx.square(mx.abs(mx.fft.rfft(x * self._window)))
        log = mx.log10(mx.maximum(power @ self._filters.T, 1e-10))
        return ((mx.maximum(log, log.max() - 8.0) + 4.0) / 4.0)[None].astype(mx.float16)

    def transcribe(self, *args, **kwargs):
        steps = self.steps(*args, **kwargs)
        while True:
            try:
                next(steps)
            except StopIteration as done:
                return done.value

    def steps(self, audio, prompt="", seconds=None, max_tokens=40):
        """audio: float32 mono 16 kHz, a few seconds. `prompt` biases towards expected words.

        A generator that yields every few ms, so that the caller can fit a Haru frame in
        between. Its return value is a Heard."""
        seconds = seconds or min(30.0, max(6.0, len(audio) / RATE + 1.0))
        features = None
        for features in self.encoder.steps(self.mel(audio, seconds)):
            mx.eval(features)
            yield
        tokens = ([PREV] + self.encode_text(" " + prompt)[-120:]) if prompt else []
        sot_at = len(tokens)
        tokens += [SOT, ENGLISH, TRANSCRIBE, NO_TIMESTAMPS]
        cache = [(None, None)] * len(self.decoder.blocks)
        logits, cache = self.decoder(mx.array([tokens]), features, cache)
        no_speech = mx.softmax(logits[0, sot_at].astype(mx.float32))[NO_SPEECH]
        logits = logits[0, -1].astype(mx.float32)
        out, scores = [], []
        for _ in range(max_tokens):
            logits[SPECIAL_FROM + 1:] = -mx.inf
            logprobs = logits - mx.logsumexp(logits)
            token = mx.argmax(logprobs)
            score = logprobs[token]
            mx.eval(token, score)
            scores.append(float(score))
            if int(token) == EOT:
                break
            out.append(int(token))
            size = _loop(out)
            if size:                # "wonderful? wonderful? wonderful?": a known habit on short clips
                del out[-size:]
                break
            yield
            logits, cache = self.decoder(token.reshape(1, 1), features, cache)
            logits = logits[0, -1].astype(mx.float32)
        return Heard(self.decode_text(out).strip(), float(np.mean(scores)), float(no_speech))


def _loop(tokens):
    """Length of a phrase of at least 3 tokens that the text has just repeated, or 0."""
    for size in range(3, len(tokens) // 2 + 1):
        if tokens[-size:] == tokens[-2 * size:-size]:
            return size
    return 0


def _mel_filters(n_mels):
    """Slaney-style mel filterbank, as in librosa.filters.mel(sr=16000, n_fft=400)."""
    def to_hz(mel):
        return np.where(mel < 15, mel * 200 / 3, 1000 * np.exp((mel - 15) * math.log(6.4) / 27))
    top = 15 + 27 * math.log(8) / math.log(6.4)  # 8 kHz
    edges = to_hz(np.linspace(0, top, n_mels + 2))
    freqs = np.linspace(0, RATE / 2, N_FFT // 2 + 1)
    up = (freqs[None] - edges[:-2, None]) / (edges[1:-1] - edges[:-2])[:, None]
    down = (edges[2:, None] - freqs[None]) / (edges[2:] - edges[1:-1])[:, None]
    return np.maximum(0, np.minimum(up, down)) * (2 / (edges[2:] - edges[:-2]))[:, None]
