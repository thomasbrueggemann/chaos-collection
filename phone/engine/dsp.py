"""Real-time cartoon voice effects. numpy only, about 1 ms per 133 ms frame."""
from __future__ import annotations

import math
import re

import numpy as np

RATE = 24000


class PitchShifter:
    """Moves pitch and formants together ("smaller head, squeakier voice") in real time.

    A read head runs through the input at `ratio` speed. Before it runs out of input it
    jumps back by a whole number of pitch periods, found by correlation, and crossfades.
    Constant latency of about 50 ms for ratios above 1.
    """
    HOP, FADE, MATCH = 300, 120, 300
    NEAR, FAR = 70, 560  # jump length in samples: 43 to 340 Hz

    def __init__(self, ratio=1.0, vibrato_hz=0.0, vibrato_depth=0.0):
        self.ratio, self.vibrato_hz, self.vibrato_depth = float(ratio), vibrato_hz, vibrato_depth
        top = 1 + vibrato_depth
        self.margin = int(max(ratio * top, 1.0) * (self.HOP + self.FADE)) + self.MATCH + 8
        self.history = np.zeros(self.margin + 2 * self.FAR + 2 * self.HOP, dtype=np.float32)
        self.read = float(len(self.history) - self.margin)
        self.ready = np.zeros(0, dtype=np.float32)
        self.clock = 0
        taps = np.arange(-16, 17)
        cut = min(0.5, 0.5 / max(1.0, ratio * top)) * 0.95
        fir = 2 * cut * np.sinc(2 * cut * taps) * np.hamming(len(taps))
        self.fir = (fir / fir.sum()).astype(np.float32)
        self.tail = np.zeros(len(taps) - 1, dtype=np.float32)

    def _interpolate(self, start, speed, count):
        at = start + speed * np.arange(count)
        base = at.astype(np.int64)
        t = (at - base).astype(np.float32)
        x = self.history
        a, b, c, d = x[base - 1], x[base], x[base + 1], x[base + 2]
        return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))

    def _best_jump(self, least=0):
        """Offset (samples, positive = back) where the past looks most like the present."""
        here = int(self.read)
        template = self.history[here:here + self.MATCH]
        sign = 1 if self.ratio >= 1 else -1
        if sign > 0:
            region = self.history[here - self.FAR + 1:here - self.NEAR + self.MATCH]
        else:
            region = self.history[here + self.NEAR:here + self.FAR - 1 + self.MATCH]
        scores = np.correlate(region, template, "valid")
        energy = np.convolve(region ** 2, np.ones(self.MATCH, dtype=np.float32), "valid")
        scores = scores / np.sqrt(energy + 1e-4)
        if sign > 0 and least > self.NEAR:
            scores[self.FAR - int(least):] = -np.inf  # a shorter jump would run out of input
        best = int(np.argmax(scores))
        return (self.FAR - 1 - best) if sign > 0 else -(self.NEAR + best)

    def process(self, audio):
        audio = np.asarray(audio, dtype=np.float32)
        if abs(self.ratio - 1) < 0.005 and not self.vibrato_depth:
            return audio
        joined = np.concatenate([self.tail, audio])
        self.tail = joined[-len(self.tail):]
        fresh = np.convolve(joined, self.fir, "valid")
        self.history = np.concatenate([self.history, fresh])
        end = len(self.history)
        out = [self.ready]
        have = len(self.ready)
        fade = np.linspace(0, 1, self.FADE, dtype=np.float32)
        while have < len(audio):
            speed = self.ratio
            if self.vibrato_depth:
                speed *= 1 + self.vibrato_depth * math.sin(2 * math.pi * self.vibrato_hz * self.clock / RATE)
            jump = 0
            if self.ratio >= 1:
                short = self.read + self.margin - (end - (len(audio) - have))
                if short > 0:
                    jump = self._best_jump(min(short + 1, self.FAR - 1))
            elif end - (len(audio) - have) - self.read > self.margin + self.FAR:
                jump = self._best_jump()
            block = self._interpolate(self.read - jump, speed, self.HOP)
            if jump:
                old = self._interpolate(self.read, speed, self.FADE)
                block[:self.FADE] = old * (1 - fade) + block[:self.FADE] * fade
            self.read += speed * self.HOP - jump
            self.clock += self.HOP
            out.append(block)
            have += self.HOP
        joined = np.concatenate(out)
        self.ready = joined[len(audio):]
        drop = min(int(self.read) - self.FAR - 4, end - self.margin - 2 * self.FAR)
        if drop > 0:
            self.history = self.history[drop:]
            self.read -= drop
        return joined[:len(audio)]


class FormantFix:
    """Moves the formants (the spectral envelope, what makes a vowel a vowel) back down after PitchShifter, which
    moves them with the pitch. `share` is how much of the pitch change the formants keep: 1 = all of it (small
    head, chipmunk), 0 = none (the same head, only higher). Short-time spectra of 21 ms, hop 5 ms, overlap-add;
    the smooth envelope is found with the cepstrum, the sound's fine structure (the pitch) stays as it is.
    Costs 16 ms of delay and well under 1 ms per frame."""
    N, HOP, LIFTER, LIMIT = 512, 128, 24, 9 / 8.6858        # limit: at most 9 dB of correction in any bin

    def __init__(self, ratio, share=1.0):
        self.active = share < 0.98 and abs(ratio - 1) > 0.005
        keep = self.N - self.HOP
        self.inbuf = np.zeros(keep, dtype=np.float32)
        self.carry = np.zeros(keep, dtype=np.float32)
        if not self.active:
            return
        self.win = np.hanning(self.N + 1)[:-1].astype(np.float32)
        self.norm = float(np.sum(self.win ** 2) / self.HOP)
        src = np.minimum(np.arange(self.N // 2 + 1) * ratio ** (1 - share), self.N // 2)   # D(f) = S(f * a): formants go down by a
        self.low = np.floor(src).astype(int)
        self.high = np.minimum(self.low + 1, self.N // 2)
        self.part = (src - self.low).astype(np.float32)
        lift = np.zeros(self.N, dtype=np.float32)
        lift[:self.LIFTER] = 1
        lift[self.LIFTER:self.LIFTER + 8] = np.linspace(1, 0, 8)
        lift[self.N - self.LIFTER + 1:] = lift[1:self.LIFTER][::-1]
        lift[self.N - self.LIFTER - 7:self.N - self.LIFTER + 1] = lift[self.LIFTER:self.LIFTER + 8][::-1]
        self.lift = lift

    def process(self, x):
        """Same length in and out, 16 ms later."""
        if not self.active:
            return x
        buf = np.concatenate([self.inbuf, x])
        n = (len(buf) - self.N) // self.HOP + 1
        if n <= 0:
            self.inbuf = buf
            return np.zeros(len(x), dtype=np.float32)
        spectra = np.fft.rfft(buf[np.arange(n)[:, None] * self.HOP + np.arange(self.N)[None, :]] * self.win, axis=1)
        smooth = np.fft.rfft(np.fft.irfft(np.log(np.abs(spectra) + 1e-4), axis=1) * self.lift, axis=1).real
        moved = smooth[:, self.low] * (1 - self.part) + smooth[:, self.high] * self.part
        frames = np.fft.irfft(spectra * np.exp(np.clip(moved - smooth, -self.LIMIT, self.LIMIT)), axis=1).astype(np.float32)
        frames *= self.win / self.norm
        mixed = np.zeros(len(buf), dtype=np.float32)
        mixed[:len(self.carry)] = self.carry
        for i in range(n):
            mixed[i * self.HOP:i * self.HOP + self.N] += frames[i]
        used = n * self.HOP
        self.carry, self.inbuf = mixed[used:].copy(), buf[used:].copy()
        return mixed[:used]


def soft_limit(y, knee=0.6):
    """Linear up to the knee, then bending smoothly towards 1 (never above it). Only the rare loud peaks
    are touched, instead of every sample as with tanh."""
    over = np.abs(y) > knee
    if not over.any():
        return y
    out = np.array(y, dtype=np.float32)
    room = 1.0 - knee
    out[over] = np.sign(y[over]) * (knee + room * np.tanh((np.abs(y[over]) - knee) / room))
    return out


class VoiceEffect:
    """One character's sound. `settings` comes from phone/personas/characters.json ("sound"):
    pitch (semitones), formant (0..1, share of the pitch change that the formants follow), vibrato [Hz, depth],
    robot (Hz, 0 = off), wobble [Hz, depth], gain.

    Loudness: the lines are already about equally loud, so the gain hardly has to move. It learns the level
    of the speech slowly, settles quicker at the start of a line, holds still in pauses and glides from
    sample to sample (no steps at the 133 ms frame borders). Peaks are bent softly, not clipped."""
    FORMANT = 1.0           # default share of the pitch change that the formants follow
    TARGET = 0.15           # loudness of speech (RMS) that leaves here
    SPEECH = 0.02           # short-time level above which something counts as speech (before the gain)
    SETTLE = 3              # speech frames after a pause in which the level is learnt quickly
    LEARN = (0.4, 0.08, 0.08)   # share of the difference learnt per frame: settling, louder, softer
    ROBOT_MIX = 0.38        # share of the delayed sound in the robot's comb filter (0.5 swung the level by 19 dB with the pitch)
    ROBOT_BUZZ = 0.15       # depth of the buzz at half the robot note

    def __init__(self, settings=None):
        s = settings or {}
        vibrato = s.get("vibrato") or (0.0, 0.0)
        self.shift = PitchShifter(2 ** (s.get("pitch", 0) / 12), vibrato[0], vibrato[1])
        self.formants = FormantFix(2 ** (s.get("pitch", 0) / 12), float(s.get("formant", self.FORMANT)))
        self.robot = float(s.get("robot", 0))
        self.wobble = s.get("wobble") or (0.0, 0.0)
        self.gain = float(s.get("gain", 1.0))
        self.clock = 0
        self.comb = np.zeros(int(RATE / self.robot) if self.robot else 1, dtype=np.float32)
        self.level = None       # RMS of the speech so far; None: not heard anything yet
        self.now = 1.0          # the gain at the end of the last frame
        self.quiet = 99         # frames since the last speech
        self.fresh = 0          # speech frames since the last pause

    def _speech(self, y):
        """RMS of the sounding part of a frame, None if it is (nearly) silent."""
        level = np.sqrt(np.convolve(y * y, np.full(240, 1 / 240, dtype=np.float32), "same"))
        on = level > self.SPEECH
        if on.mean() < 0.12:
            return None
        return float(np.sqrt(np.mean(y[on] ** 2)))

    def process(self, audio):
        y = self.formants.process(self.shift.process(audio))
        t = (self.clock + np.arange(len(y))) / RATE
        self.clock += len(y)
        if self.robot:
            # A resonating tin can: comb filter at the robot's favourite note, plus a soft buzz.
            size = len(self.comb)
            padded = np.concatenate([self.comb, y])
            self.comb = padded[-size:]
            y = (y + self.ROBOT_MIX * padded[:len(y)]) / (1 + 0.5 * self.ROBOT_MIX)
            y = y * (1 + self.ROBOT_BUZZ * np.tanh(2.5 * np.sin(np.pi * self.robot * t)) / np.tanh(2.5))
        if self.wobble[1]:
            y = y * (1 - self.wobble[1] * (0.5 + 0.5 * np.sin(2 * np.pi * self.wobble[0] * t)))
        heard = self._speech(y)
        if heard is None:
            self.quiet += 1
            goal = self.now                      # frozen in pauses
        else:
            after_pause = self.quiet >= 3
            if after_pause:
                self.fresh = 0
            if self.level is None:
                self.level = heard
            else:
                self.level += self.LEARN[0 if self.fresh < self.SETTLE else 1 if heard > self.level else 2] * (heard - self.level)
            self.fresh += 1
            self.quiet = 0
            goal = self.gain * min(4.0, self.TARGET / max(self.level, 0.02))
            if after_pause:
                self.now = goal                  # out of silence: nothing to glide from
        ramp = self.now + (goal - self.now) * np.arange(1, len(y) + 1, dtype=np.float32) / len(y)
        self.now = goal
        return soft_limit(y * ramp).astype(np.float32)


ANIMAL = re.compile(r"(chit|chitter|chr+)[?!.,]*$", re.I)


def raccoon_noise(word, seed=0):
    """Real raccoons chatter in quick bursts of little squeaks and purr. "chit" is one burst, "chitter"
    a falling run of them, "chrrr" a purr; a question mark lets it rise. 24 kHz float32, no speech in it."""
    rng = np.random.default_rng(seed)
    asks, loud = word.endswith("?"), word.endswith("!")
    kind = word.lower().strip("?!.,")
    purr = kind.startswith("chr")
    count = 2 if kind == "chit" else 14 if purr else int(rng.integers(6, 9))
    out = []
    for index in range(count):
        place = index / max(1, count - 1)
        long = (0.026 if purr else 0.040) * rng.uniform(0.85, 1.2)
        t = np.arange(int(RATE * long)) / RATE
        base = (430 if purr else 900) * rng.uniform(0.93, 1.08)
        base *= 1 + (0.65 * place if asks else (0.25 - 0.45 * place))
        glide = base * (1.25 - 0.5 * t / long)
        phase = 2 * np.pi * np.cumsum(glide) / RATE
        tone = sum(np.sin(n * phase) * a for n, a in ((1, 1.0), (2, 0.8), (3, 0.5), (4, 0.25), (5, 0.12)))
        breath = np.diff(rng.normal(0, 1, len(t) + 1))
        shape = np.minimum(1, t / 0.003) * np.exp(-2.6 * t / long) * np.minimum(1, (long - t) / 0.004)
        out.append((tone + (0.3 if purr else 0.15) * breath) * shape * (0.75 + 0.25 * loud) * rng.uniform(0.8, 1.0))
        out.append(np.zeros(int(RATE * (0.012 if purr else 0.028) * rng.uniform(0.8, 1.3))))
    return np.tanh(0.45 * np.concatenate(out)).astype(np.float32)


def mouth_level(audio):
    """0..1 for the mouth of the character on screen."""
    rms = float(np.sqrt(np.mean(np.square(audio))) + 1e-9)
    return round(min(1.0, max(0.0, (20 * math.log10(rms) + 46) / 32)), 3)
