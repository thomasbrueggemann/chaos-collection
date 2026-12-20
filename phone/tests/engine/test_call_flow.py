"""The course of a call with stand-ins for the models (no GPU, a few seconds):
"$VENV/bin/python" -m unittest phone/tests/engine/test_call_flow.py"""
import asyncio
import time
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import engine.real as real  # noqa: E402
from engine.steering import Clip  # noqa: E402
from game_situations import load  # noqa: E402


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
    made = Clip([0] * len(words), np.zeros((len(words), 64), dtype=np.float32), [(float(i), w) for i, w in enumerate(words)], text)
    made.ready = 0.1 * np.sin(np.arange(len(words) * real.FRAME, dtype=np.float32) * 0.05)
    return made


def make(haru, whisper, base, text, *_, **__):
    """The voice: says every sentence right the first time, except those about spinach."""
    yield
    found = clip(text)
    found.errors = 1.0 if "spinach" in text else 0.0
    return found


class ActorCall(real.LiveCall):
    drafts, replies = 0, ()

    def get_ready(self):
        self.card()     # the text must at least be buildable
        self.brief()
        self.base, self.chooser = None, SimpleNamespace(steps=chooser_steps)
        self.clips = {k: clip(t) for k, t in self.texts.items()}
        self.chatty = bool(self.replies)
        self.asked = []

        def steps(talk, seed=0):
            self.asked.append(talk[-1][1])
            yield
            return self.replies.pop(0) if self.replies else ""
        self.engine.writer = SimpleNamespace(steps=steps)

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

    def _catch(self, audio, own):
        self.engine.whisper.next_sound()
        yield from super()._catch(audio, own)

    def release(self):
        pass


async def run(situation, heard=("",), speak_at=(), button_at=None, replies=(), level=0.001, speech=0.15):
    engine = real.HaruEngine("/nowhere/models", lambda *a: None)
    engine.whisper = Ear(heard)
    call = ActorCall(engine, load()[situation], asyncio.get_running_loop())
    call.replies = list(replies)
    call.trace = []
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
    @classmethod
    def setUpClass(cls):        # the real engine does this in its warm-up: loading scipy takes a second
        from engine.listen import EchoCanceller
        for _ in range(6):
            EchoCanceller().push(np.ones(real.FRAME, dtype=np.float32) * 0.1, np.ones(real.FRAME, dtype=np.float32) * 0.1)
        import scipy.linalg, scipy.signal  # noqa: E401, F401

    def setUp(self):
        self.saved = real.BEAT, real.ANSWER_PATIENCE, real.CHAT_PATIENCE, real.make
        real.BEAT, real.CHAT_PATIENCE, real.make = 0.02, 0.6, make

    def tearDown(self):
        real.BEAT, real.ANSWER_PATIENCE, real.CHAT_PATIENCE, real.make = self.saved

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
        for reply in ("I am a goose.", "You gun!"):        # the second one nobody may hear
            events, result, call = asyncio.run(run("goose_trouble", ["Who are you?", "the queen"], speak_at=[45, 110], replies=[reply] * 3))
            middle = [call.texts["filler2"], reply if "goose" in reply else "", call.texts["back"]]
            self.assertIn(" ".join(t for t in middle if t), self.said(events))
            self.assertIn("Who are you?", call.asked[0])
            self.assertEqual(result["option"], "queen")

    def test_a_chat_after_the_choice(self):
        replies = ["A straw! Is it green?", "Pink is fast. Can it fly?", "Bye, pink bird."]
        events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please", "it is pink", "yes in the sky", "pull"],
                                               speak_at=[40, 85, 130], replies=replies))
        self.assertEqual(result["option"], "straw")             # "pull" and the like change nothing any more
        self.assertEqual(self.said(events), " ".join([call.texts["opening"], call.texts["reaction:straw"], "A straw! Is it green?",
                         call.texts["filler2"], "Pink is fast. Can it fly?", call.texts["filler3"], "Bye, pink bird.", call.texts["goodbye"]]))
        self.assertIn("Child: it is pink", call.asked[1])
        self.assertEqual([e["t"] for e in events].count("decision"), 1)

    def test_talking_on_while_the_reply_is_made(self):
        """The newest thing the child says is the one that gets answered, with one sound of surprise for both."""
        def slow_make(*args, **more):
            for _ in range(120):
                yield
                time.sleep(0.01)
            return (yield from make(*args, **more))
        from unittest import mock
        with mock.patch.object(real, "make", slow_make), mock.patch.object(real, "CHAT_PATIENCE", 5):
            events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please", "it is pink", "no it is blue"], speak_at=[40, 180, 206],
                                                   replies=["A straw! Is it green?", "Pink is fun. Can it fly?", "Blue is cool."]))
        self.assertIn("Child: no it is blue", call.asked[-1])
        self.assertIn("Blue is cool.", self.said(events))
        self.assertNotIn("Pink is fun", self.said(events))

    def test_the_voice_goes_on_while_the_model_is_stuck(self):
        def stuck_make(*args, **more):
            time.sleep(0.5)             # one piece of work, 25 beats long
            return (yield from make(*args, **more))
        from unittest import mock
        with mock.patch.object(real, "make", stuck_make), mock.patch.object(real, "LATE", 0.005):
            events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[40], replies=["A straw! Is it green?"]))
        self.assertGreater(call.kept, 15)
        self.assertLess(max(call.late[5:]), 0.1)
        self.assertEqual(call.troubles, [])
        self.assertIn("A straw! Is it green?", self.said(events))

    def test_silence_in_the_chat_ends_it_kindly(self):
        events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[40], replies=["A straw! Is it green?"]))
        self.assertTrue(self.said(events).endswith("Is it green? " + call.texts["goodbye"]), self.said(events))

    def test_a_writer_that_hangs_or_fails_costs_nothing(self):
        def broken(*_):
            yield
            raise RuntimeError("no")

        def slow(*_):
            while True:
                yield
        from unittest import mock
        for steps in (broken, slow):
            with mock.patch.object(ActorCall, "_reply", steps), mock.patch.object(real, "WRITE_LIMIT", 0.3):
                events, result, call = asyncio.run(run("stuck_in_bin", ["the straw please"], speak_at=[40], replies=["x"]))
            self.assertEqual(result["option"], "straw")
            self.assertEqual(self.said(events), " ".join(call.texts[k] for k in ("opening", "reaction:straw", "goodbye")))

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
        step, beats = ActorCall._speak, []

        def breaks(call):
            beats.append(1)
            if len(beats) > 12:
                raise RuntimeError("the GPU is gone")
            return step(call)
        for button in (None, 14):       # a button pressed during the goodbye still counts
            beats.clear()
            with mock.patch.object(ActorCall, "_speak", breaks):
                events, result, call = asyncio.run(run("stuck_in_bin", button_at=button))
            self.assertIsInstance(call.error, RuntimeError)
            self.assertEqual([e["t"] for e in events if e["t"] in ("wrapup", "end")], ["wrapup", "end"])
            self.assertTrue(self.said(events).endswith(call.texts["give_up"]), self.said(events))
            self.assertEqual(result["option"], "pull" if button else None)
            loud = [e for e in events if e["t"] == "audio" and np.abs(np.frombuffer(e["pcm"], "<i2")).max() > 3000]
            self.assertGreaterEqual(len(loud), 5)

    def test_a_hanging_voice_ends_the_call(self):
        from unittest import mock
        import time
        step, beats = ActorCall._speak, []

        def hangs(call):
            beats.append(1)
            if len(beats) == 8:
                time.sleep(1.5)
            return step(call)
        with mock.patch.object(real, "STUCK", 0.4), mock.patch.object(ActorCall, "_speak", hangs):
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
