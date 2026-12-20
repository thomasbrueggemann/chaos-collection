"""The course of a call with stand-ins for the models (no GPU, a few seconds):
"$VENV/bin/python" -m unittest phone/tests/engine/test_call_flow.py"""
import asyncio
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import engine.real as real  # noqa: E402
from engine.dsp import VoiceEffect  # noqa: E402
from engine.steering import Clip  # noqa: E402
from game_situations import load  # noqa: E402


class SilentSession:
    """Plays any frame as a tone."""
    state = None

    def step(self, microphone, token=None, latent=None):
        assert microphone.shape == (real.FRAME,)
        return np.zeros(real.FRAME, dtype=np.float32) if latent is None else 0.1 * np.sin(np.arange(real.FRAME, dtype=np.float32) * 0.05)


class Ear:
    """One text per sound, however many tries the engine takes; the last one stays."""
    def __init__(self, texts):
        self.texts, self.text = list(texts), ""

    def next_sound(self):
        self.text = self.texts.pop(0) if len(self.texts) > 1 else self.texts[0]

    def steps(self, audio, prompt="", **_):
        yield
        return SimpleNamespace(text=self.text, logprob=-0.2, no_speech=0.0)


def chooser_steps(_):
    yield
    return None, 0.9


def clip(text):
    words = text.split()
    return Clip([0] * len(words), np.zeros((len(words), 64), dtype=np.float32), [(float(i), w) for i, w in enumerate(words)], text)


class ActorCall(real.LiveCall):
    drafts = 0

    def get_ready(self):
        self.card()     # the text must at least be buildable
        self.effect, self.session = VoiceEffect(self.role["sound"]), SilentSession()
        self.chooser = SimpleNamespace(steps=chooser_steps)
        self.clips = {k: clip(t) for k, t in self.texts.items()}

    def _answer(self):
        yield
        if self.reply:
            self.waiting.append(clip(self.reply))
        self.thinking_until = 0.0

    def _make_farewells(self):
        yield
        for key in ("give_up", "goodbye"):
            self.farewells[key] = np.full(5 * real.FRAME, 0.1, dtype=np.float32)

    def _sketch(self, utterance):
        before = self.draft
        draft = super()._sketch(utterance)
        if self.draft is not None and self.draft is not before:
            self.engine.whisper.next_sound()        # the draft is the first try for this sound
            self.drafts += 1
        return draft

    def _understand(self, audio, own=None, draft=None):
        if draft is None:
            self.engine.whisper.next_sound()
        yield from super()._understand(audio, own, draft)

    def release(self):
        pass


async def run(situation, heard=("",), speak_at=(), button_at=None, reply="", level=0.001, speech=0.15):
    engine = real.HaruEngine("/nowhere/models", lambda *a: None)
    engine.whisper = Ear(heard)
    call = ActorCall(engine, load()[situation], asyncio.get_running_loop())
    call.reply = reply
    engine._active = call
    await engine._worker.run(call.get_ready)
    events, frames = [], 0
    noise = np.random.default_rng(0)
    async for event in call.events():
        events.append(event)
        if event["t"] == "audio":
            frames += 1
            sound = noise.normal(0, level, real.FRAME)
            if any(at <= frames < at + 4 for at in speak_at):
                sound += speech * np.sin(np.arange(real.FRAME) * 0.07)
            call.push_audio((sound * 32767).astype("<i2").tobytes())
            if frames == button_at:
                call.choose(call.options[1]["id"])
    return events, await call.close(), call


class Flow(unittest.TestCase):
    def setUp(self):
        self.saved = real.BEAT, real.ANSWER_PATIENCE, real.FREE_ANSWERS
        real.BEAT, real.FREE_ANSWERS = 0.02, 2

    def tearDown(self):
        real.BEAT, real.ANSWER_PATIENCE, real.FREE_ANSWERS = self.saved

    def said(self, events):
        return "".join(e["text"] for e in events if e["t"] == "say").strip()

    def test_spoken_answer(self):
        events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[40]))
        kinds = [e["t"] for e in events]
        self.assertEqual(result["option"], "straw")
        self.assertGreaterEqual(call.drafts, 1)       # recognition began before the caller was certainly done
        self.assertEqual(kinds.count("decision"), 1)
        self.assertLess(kinds.index("decision"), kinds.index("wrapup"))
        self.assertEqual(kinds[-1], "end")
        self.assertEqual(self.said(events), " ".join(call.texts[k] for k in ("opening", "reaction:straw", "goodbye")))
        self.assertTrue(all(len(e["pcm"]) == 6400 for e in events if e["t"] == "audio"))

    def test_a_pause_inside_the_answer_voids_the_draft(self):
        events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[40, 46]))
        self.assertEqual(result["option"], "straw")
        self.assertEqual([e["t"] for e in events].count("decision"), 1)
        self.assertEqual(call.drafts, 2)      # one for the pause (thrown away), one for the end

    def test_interrupting_finishes_the_sentence(self):
        events, result, _ = asyncio.run(run("stuck_in_bin", button_at=4))
        self.assertTrue(self.said(events).startswith("Help! It's Bob! I'm stuck upside down in my bin! Yes, pull!"), self.said(events))
        self.assertEqual((result["option"], result["confidence"]), ("pull", 1.0))

    def test_silence_asks_twice_then_gives_up(self):
        real.ANSWER_PATIENCE = 0.5
        events, result, call = asyncio.run(run("goose_trouble"))
        self.assertIsNone(result["option"])
        self.assertEqual(self.said(events), " ".join(call.texts[k] for k in ("opening", "silent", "again", "give_up")))

    def test_small_talk_is_answered_then_back_to_the_question(self):
        for reply in ("I am a goose.", ""):
            events, result, call = asyncio.run(run("goose_trouble", ["Who are you?", "the queen"], speak_at=[45, 110], reply=reply))
            middle = [call.texts["filler"], reply, call.texts["back"]]
            self.assertIn(" ".join(t for t in middle if t), self.said(events))

    def test_talking_over_the_opening_is_followed_by_a_quick_ask(self):
        saved = real.TALKED_OVER
        real.ANSWER_PATIENCE, real.TALKED_OVER = 1.0, 0.1      # a plain silence asks a second later than this
        try:
            events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[8], level=0.005, speech=0.4))
        finally:
            real.TALKED_OVER = saved
        self.assertIsNone(result["option"])
        said = self.said(events)
        self.assertTrue(said.startswith(call.texts["opening"] + " " + call.texts["again"]), said)

    def test_own_voice_is_no_answer(self):
        events, result, call = asyncio.run(run("stuck_in_bin", ["do I get a straw"], speak_at=[22], level=0.005))    # heard while it says that
        self.assertIsNone(result["option"])

    def test_repeating_the_last_option_at_once(self):
        """On a phone without echo it can only be the child."""
        events, result, call = asyncio.run(run("stuck_in_bin", ["straw"], speak_at=[23]))
        self.assertEqual(result["option"], "straw")

    def test_nothing_counts_before_the_question(self):
        events, result, call = asyncio.run(run("stuck_in_bin", ["a hospital"], speak_at=[2], level=0.005))
        self.assertIsNone(result["option"])

    def test_trouble_while_listening_does_not_end_the_call(self):
        from unittest import mock
        with mock.patch("engine.listen.EchoCanceller.push", side_effect=ValueError("no")):
            events, result, call = asyncio.run(run("stuck_in_bin", button_at=40))
        self.assertEqual((result["option"], events[-1]["t"]), ("pull", "end"))
        self.assertIsNone(call.error)
        self.assertTrue(call.troubles)

    def test_a_breakdown_ends_with_a_goodbye(self):
        from unittest import mock
        step, beats = SilentSession.step, []

        def breaks(session, *args):
            beats.append(1)
            if len(beats) > 12:
                raise RuntimeError("the GPU is gone")
            return step(session, *args)
        for button in (None, 14):       # a button pressed during the goodbye still counts
            beats.clear()
            with mock.patch.object(SilentSession, "step", breaks):
                events, result, call = asyncio.run(run("stuck_in_bin", button_at=button))
            self.assertIsInstance(call.error, RuntimeError)
            self.assertEqual([e["t"] for e in events if e["t"] in ("wrapup", "end")], ["wrapup", "end"])
            self.assertTrue(self.said(events).endswith(" ".join(call.texts["give_up"].split()[:5])), self.said(events))
            self.assertEqual(result["option"], "pull" if button else None)
            loud = [e for e in events if e["t"] == "audio" and np.abs(np.frombuffer(e["pcm"], "<i2")).max() > 3000]
            self.assertGreaterEqual(len(loud), 5)

    def test_a_hanging_voice_ends_the_call(self):
        from unittest import mock
        import time
        step, beats = SilentSession.step, []

        def hangs(session, *args):
            beats.append(1)
            if len(beats) == 8:
                time.sleep(1.5)
            return step(session, *args)
        with mock.patch.object(real, "STUCK", 0.4), mock.patch.object(SilentSession, "step", hangs):
            events, result, _ = asyncio.run(run("stuck_in_bin"))
        self.assertEqual((events[-1]["t"], result["option"]), ("end", None))

    def test_raccoon_and_hang_up(self):
        async def hang_up():
            engine = real.HaruEngine("/nowhere/models", lambda *a: None)
            call = ActorCall(engine, load()["raccoon_chitter"], asyncio.get_running_loop())
            await engine._worker.run(call.get_ready)
            async for event in call.events():
                if event["t"] == "audio":
                    break
            return await asyncio.wait_for(call.close(), 2)
        self.assertIsNone(asyncio.run(hang_up())["option"])


if __name__ == "__main__":
    unittest.main()
