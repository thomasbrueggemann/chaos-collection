"""Stand-in engine for tests: no model, no dependencies, starts instantly.

The character babbles, "asks" the opening line, then reports a decision.
Environment:
  CHAOS_PHONE_FAKE_DECISION  option id, 1-based number, or "none" (default: first option)
  CHAOS_PHONE_FAKE_DELAY     seconds from pick-up to the decision (default 3)
  CHAOS_PHONE_FAKE_SPEED     time multiplier, e.g. 10 for fast tests (default 1)
  CHAOS_PHONE_FAKE_SETUP     seconds that prepare() pretends to take (default 0)
A call dict may carry the same things as "fake_decision" and "fake_delay".
"""
from __future__ import annotations

import array
import asyncio
import math
import os
import sys
import time
import zlib

from .decision import english

RATE = 24000
FRAME = 3200  # 133 ms, the frame size of the real engine


def _env_float(name, default):
    try:
        return float(os.environ.get(name, default))
    except ValueError:
        return float(default)


class FakeEngine:
    def __init__(self, models_dir, on_progress):
        self._progress = on_progress
        self._ready = False

    async def prepare(self):
        seconds = _env_float("CHAOS_PHONE_FAKE_SETUP", 0)
        steps = [("download", "pretending to download"), ("load", "pretending to load"),
                 ("warmup", "clearing throat")]
        for index, (stage, detail) in enumerate(steps):
            for part in (0.0, 0.5, 1.0):
                self._progress(stage, part, detail)
                await asyncio.sleep(seconds / 9)
        self._ready = True
        self._progress("ready", 1.0, "")

    async def start_call(self, call, lang):
        if not self._ready:
            raise RuntimeError("prepare() has not finished")
        return FakeCall(call)


class FakeCall:
    def __init__(self, call):
        self._options = [o["id"] for o in call.get("options", [])]
        self._labels = {o["id"]: english(o.get("label")) for o in call.get("options", [])}
        self._opening = english(call.get("opening")) or "Hello?"
        self._script = self._resolve(call.get("fake_decision",
                                              os.environ.get("CHAOS_PHONE_FAKE_DECISION", "1")))
        self._delay = float(call.get("fake_delay", _env_float("CHAOS_PHONE_FAKE_DELAY", 3)))
        self._speed = max(0.01, _env_float("CHAOS_PHONE_FAKE_SPEED", 1))
        self._pitch = 320 + zlib.crc32(str(call.get("character", "")).encode()) % 320
        self._option = None
        self._confidence = 0.0
        self._announced = False
        self._closed = False
        self._started = time.monotonic()
        self.received_bytes = 0  # for tests

    def _resolve(self, wanted):
        wanted = str(wanted)
        if wanted in self._options:
            return wanted
        if wanted.isdigit() and 1 <= int(wanted) <= len(self._options):
            return self._options[int(wanted) - 1]
        return None

    def push_audio(self, pcm):
        self.received_bytes += len(pcm)

    def choose(self, option):
        if option in self._options and not self._announced:
            self._option, self._confidence = option, 1.0

    def _babble(self, frame, talking):
        out = array.array("h", bytes(2 * FRAME))
        if talking:
            for i in range(FRAME):
                t = (frame * FRAME + i) / RATE
                syllable = max(0.0, math.sin(2 * math.pi * 3.7 * t)) ** 0.7
                f0 = self._pitch * (1 + 0.25 * math.sin(2 * math.pi * 1.3 * t))
                phase = 2 * math.pi * f0 * t
                out[i] = int(7000 * syllable * (math.sin(phase) + 0.4 * math.sin(2 * phase)))
        if sys.byteorder == "big":
            out.byteswap()
        return out.tobytes()

    async def events(self):
        step = FRAME / RATE
        ask_frames = int(min(self._delay, 2.5) / step)
        decide_at = int(self._delay / step)
        words = self._opening.split()
        said = 0
        frame = 0
        end_at = None
        last_ear = None
        while not self._closed:
            if frame < ask_frames and said < len(words):
                upto = min(len(words), 1 + (frame + 1) * len(words) // max(1, ask_frames))
                if upto > said:
                    yield {"t": "say", "text": " ".join(words[said:upto]) + " "}
                    said = upto
            talking = frame < ask_frames or (end_at is not None and frame < end_at)
            pcm = self._babble(frame, talking)
            yield {"t": "audio", "pcm": pcm}
            level = (0.35 + 0.35 * math.sin(frame * 1.9)) if talking else 0.0
            yield {"t": "mouth", "v": round(max(0.0, level), 3)}
            ear = "talk" if talking else "think" if end_at is not None else "hear" if frame >= decide_at - int(1 / step) else "listen"
            if ear != last_ear or ear == "hear":
                last_ear = ear
                yield {"t": "ear", "s": ear, "v": round(0.5 + 0.4 * math.sin(frame * 2.3), 2) if ear == "hear" else 0.0}
            if end_at is None:
                if self._option is None and frame >= decide_at and self._script:
                    self._option, self._confidence = self._script, 0.9
                if self._option is not None:
                    self._announced = True
                    yield {"t": "decision", "option": self._option, "confidence": self._confidence}
                    yield {"t": "say", "text": self._labels.get(self._option, "") + "! "}
                    yield {"t": "wrapup"}
                    end_at = frame + int(1.5 / step)
                elif frame >= decide_at + int(5 / step):
                    yield {"t": "wrapup"}
                    end_at = frame + int(1.5 / step)
            elif frame >= end_at:
                break
            frame += 1
            await asyncio.sleep(step / self._speed)
        yield {"t": "end"}

    async def close(self):
        self._closed = True
        return {"option": self._option, "confidence": self._confidence,
                "seconds": round(time.monotonic() - self._started, 2)}
