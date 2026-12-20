"""The caller's side: removes the character's own voice from the microphone and finds utterances."""
from __future__ import annotations

import numpy as np

RATE = 24000
FRAME = 3200
WINDOW = 320                     # 13 ms, ten per frame


class EchoCanceller:
    """Phones play the character on their loudspeaker and hear it again. Since we know exactly what
    was played, the echo can be found by correlation and subtracted with a short fitted filter."""

    HISTORY = 80                 # frames kept (10.7 s)
    LONGEST_DELAY = 2 * RATE
    ALIKE = 0.85
    TAPS, LEAD = 2048, 96        # 85 ms of room

    def __init__(self):
        size = self.HISTORY * FRAME
        self.played = np.zeros(size + self.LONGEST_DELAY, dtype=np.float32)
        self.heard = np.zeros(size, dtype=np.float32)
        self.filter, self.delay = None, 0
        self.beats = 0

    def ahead(self, microphone):
        """The coming microphone frame without echo, before we know what is played in this beat.
        Good enough for the model's ear: a delay below one frame is impossible over the network."""
        if self.filter is None or self.delay < FRAME:
            return microphone
        self.delay -= FRAME
        rest = microphone - self._predict(FRAME)
        self.delay += FRAME
        return rest if np.dot(rest, rest) < np.dot(microphone, microphone) else microphone

    def sounds_like_echo(self, beats):
        """Second opinion for a badly distorted echo: the loudness goes up and down like that of what was played."""
        beats = min(beats, self.HISTORY - 1)
        step = WINDOW
        heard = np.sqrt(np.mean(self.heard[-beats * FRAME:].reshape(-1, step) ** 2, axis=1))
        played = np.sqrt(np.mean(self.played[-beats * FRAME - self.LONGEST_DELAY:].reshape(-1, step) ** 2, axis=1))
        heard = heard - heard.mean()
        best = 0.0
        for start in range(len(played) - len(heard) + 1):
            part = played[start:start + len(heard)]
            part = part - part.mean()
            size = np.sqrt(np.dot(part, part) * np.dot(heard, heard))
            if size > 1e-6:
                best = max(best, float(np.dot(part, heard)) / size)
        return best > self.ALIKE

    def push(self, played, microphone):
        """Both frames of this beat. Returns the microphone without the echo known so far."""
        for buffer, frame in ((self.played, played), (self.heard, microphone)):
            buffer[:-FRAME] = buffer[FRAME:]
            buffer[-FRAME:] = frame
        self.beats += 1
        if self.beats % 3 == 0:
            self._fit(12 * FRAME)
        return self.clean(FRAME)

    def _reference(self, samples, delay):
        """What was played `delay` before the last `samples`, with room for the filter in front."""
        end = len(self.played) - delay
        return self.played[end - samples - self.TAPS + 1:end]

    def _predict(self, samples):
        # The search never looks beyond LONGEST_DELAY, so the slice always exists for the last second or two.
        reference = self._reference(samples, self.delay)
        size = 1 << int(np.ceil(np.log2(len(reference) + self.TAPS)))
        full = np.fft.irfft(np.fft.rfft(reference, size) * np.fft.rfft(self.filter, size), size)
        return full[self.TAPS - 1:self.TAPS - 1 + samples].astype(np.float32)

    def clean(self, samples):
        """The last `samples` of the microphone without echo."""
        sound = self.heard[-samples:]
        if self.filter is None:
            return sound.copy()
        rest = sound - self._predict(samples)
        return rest if np.dot(rest, rest) < np.dot(sound, sound) else sound.copy()

    def _fit(self, samples):
        from scipy.linalg import solve_toeplitz
        sound = self.heard[-samples:]
        reference = self.played[-samples - self.LONGEST_DELAY:]
        if np.mean(sound ** 2) < 1e-7 or np.mean(reference ** 2) < 1e-5:
            return
        size = 1 << int(np.ceil(np.log2(len(reference) + samples)))
        spectrum = np.fft.rfft(reference, size) * np.conj(np.fft.rfft(sound, size))
        # Whitening makes one sharp peak out of a humming voice.
        sharp = np.fft.irfft(spectrum / (np.abs(spectrum) + 1e-3 * np.abs(spectrum).max()), size)[:self.LONGEST_DELAY + 1]
        delay = max(0, self.LONGEST_DELAY - int(np.argmax(np.abs(sharp))) - self.LEAD)
        delay = min(delay, self.LONGEST_DELAY - self.TAPS)
        x = self._reference(samples, delay)
        size = 1 << int(np.ceil(np.log2(len(x) + samples)))
        f = np.fft.rfft(x, size)
        own = np.fft.irfft(np.abs(f) ** 2, size)[:self.TAPS]
        cross = np.fft.irfft(np.conj(f) * np.fft.rfft(np.concatenate([np.zeros(self.TAPS - 1, dtype=np.float32), sound]), size), size)[:self.TAPS]
        if own[0] < 1e-5 * samples:     # at this delay there was (almost) nothing to hear
            return
        own[0] *= 1.003
        try:
            fitted = solve_toeplitz(own, cross).astype(np.float32)
        except np.linalg.LinAlgError:
            return
        if not np.isfinite(fitted).all():
            return
        energy, old = float(np.dot(sound, sound)), (self.filter, self.delay)
        before = energy if self.filter is None else float(np.sum((sound - self._predict(samples)) ** 2))
        self.filter, self.delay = fitted, delay
        after = float(np.sum((sound - self._predict(samples)) ** 2))
        if after > 0.8 * energy or after > before:   # nothing there, or no better than what we had
            self.filter, self.delay = old


class Listener:
    LEAD, TAIL = 22, 32          # windows kept before speech / of silence that end an utterance (430 ms)
    SHORTEST, LONGEST = 8, 520   # 107 ms of voice at least; cut after 7 s
    SKETCH = 14                  # after so many silent windows (190 ms) a first version of the utterance is offered

    def __init__(self):
        self.floor = 0.003
        self.before = []
        self.current = []
        self.voiced = 0
        self.silence = 0
        self.talking = False
        self.sketch = None       # the utterance as it stands, once it has been quiet for SKETCH windows
        self.sketched = False

    def push(self, frame, raw=None):
        """frame: cleaned microphone. raw: as it came in; where most of it was echo, the rest has to
        be clearly louder to count. Returns a finished utterance (16 kHz float32) or None."""
        finished = None
        raw = frame if raw is None else raw
        for start in range(0, len(frame) - WINDOW + 1, WINDOW):
            window = frame[start:start + WINDOW]
            level = float(np.sqrt(np.mean(np.square(window)) + 1e-12))
            echo = float(np.sqrt(max(0.0, np.mean(np.square(raw[start:start + WINDOW])) - level ** 2)))
            if not self.talking and echo < 0.003:
                self.floor += (0.14 if level < self.floor else 0.003) * (level - self.floor)
                self.floor = min(self.floor, 0.03)
            threshold = max(0.007, 3.2 * self.floor, 0.45 * echo)
            voice = level > threshold
            if not self.talking:
                self.before = (self.before + [window])[-self.LEAD:]
                self.voiced = self.voiced + 1 if voice else max(0, self.voiced - 1)
                if self.voiced >= 4:
                    self.talking, self.silence = True, 0
                    self.current = self.before
                    self.before = []
                continue
            self.current.append(window)
            self.voiced += voice
            self.silence = 0 if level > 0.7 * threshold else self.silence + 1
            if self.silence == 0:
                self.sketch = self.sketched = None      # it went on: the sketch is void
            elif self.silence >= self.SKETCH and not self.sketched and self.voiced >= self.SHORTEST:
                self.sketch, self.sketched = self._audio(), True
            if self.silence >= self.TAIL or len(self.current) >= self.LONGEST:
                if self.voiced >= self.SHORTEST:
                    finished = self._finish()
                self.talking, self.voiced, self.current = False, 0, []
                self.sketch = self.sketched = None
        return finished

    def _finish(self):
        return self._audio()

    def _audio(self):
        from scipy.signal import resample_poly
        audio = resample_poly(np.concatenate(self.current), 2, 3).astype(np.float32)
        peak = float(np.abs(audio).max())
        return audio * min(8.0, 0.6 / peak) if peak > 0 else audio


def lowered(audio, semitones):
    """An utterance in a slightly more grown-up voice."""
    from .dsp import PitchShifter
    shifter = PitchShifter(2 ** (semitones / 12))
    size = 3200
    padded = np.concatenate([audio, np.zeros(2 * size - len(audio) % size, dtype=np.float32)])
    return np.concatenate([shifter.process(padded[i:i + size]) for i in range(0, len(padded), size)])
