"""Parts that need no model (numpy only):  "$VENV/bin/python" -m unittest phone/tests/engine/test_units.py"""
import json
import sys
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from answers import DEV, HELD_OUT  # noqa: E402
from engine.decision import Matcher  # noqa: E402
from engine.dsp import PitchShifter, VoiceEffect, mouth_level  # noqa: E402
from engine.listen import EchoCanceller, Listener  # noqa: E402
from engine.safety import unwanted  # noqa: E402
from game_situations import callers, load  # noqa: E402

PERSONAS = Path(__file__).resolve().parents[2] / "personas"


class Decisions(unittest.TestCase):
    def test_written_answers(self):
        """With perfect hearing the matcher never picks a wrong option and settles most answers alone."""
        situations = load()
        settled = 0
        cases = DEV + HELD_OUT
        for situation, wanted, text in cases:
            got = Matcher(situations[situation]["options"]).match(text).option
            self.assertIn(got, (wanted, None), (situation, text))
            settled += got == wanted
        self.assertGreater(settled / len(cases), 0.85)

    def test_yes_and_no(self):
        options = [{"id": "duck", "label": {"en": "Duck"}}, {"id": "cow", "label": {"en": "Cow"}}]
        matcher = Matcher(options)
        self.assertEqual(matcher.match("yes!", "cow").option, "cow")
        self.assertEqual(matcher.match("nope", "cow").option, "duck")
        self.assertIsNone(matcher.match("yes").option)
        self.assertEqual(matcher.match("no the cow").option, "cow")
        self.assertEqual(matcher.match("not the cow").option, "duck")
        self.assertIsNone(matcher.match("the cow or the duck").option)

    def test_openings_name_every_option(self):
        for ident, call in load().items():
            self.assertGreaterEqual(len(call["options"]), 2, ident)


class Safety(unittest.TestCase):
    def test_words(self):
        for text in ("oh shit", "You DIE now", "what's your address?", "he has a gun", "go to hell", "are you home alone"):
            self.assertTrue(unwanted(text), text)
        for text in ("The class had glass and grass", "Hello shiny button", "My neighbour is stuck in a bin", "a diet of sausages"):
            self.assertFalse(unwanted(text), text)

    def test_game_lines_are_clean(self):
        cast = json.loads((PERSONAS / "characters.json").read_text())
        texts = [call["opening"]["en"] for call in load().values()]
        texts += [line for lines in json.loads((PERSONAS / "reactions.json").read_text()).values() for line in lines.values()]
        for lines in [cast["lines"]] + [c["lines"] for c in cast["characters"].values()]:
            for line in lines.values():
                texts += line if isinstance(line, list) else [line]
        for text in texts:
            self.assertEqual(unwanted(text), [], text)


class Sound(unittest.TestCase):
    def test_pitch(self):
        t = np.arange(48000) / 24000
        tone = (0.3 * np.sin(2 * np.pi * 220 * t)).astype(np.float32)
        for semitones in (-4, 3, 7, 10):
            shifter = PitchShifter(2 ** (semitones / 12))
            out = np.concatenate([shifter.process(tone[i:i + 3200]) for i in range(0, 48000, 3200)])
            self.assertEqual(len(out), len(tone))
            peak = np.abs(np.fft.rfft(out[12000:36000])).argmax()
            self.assertAlmostEqual(peak, 220 * 2 ** (semitones / 12), delta=2)

    def test_every_character_has_a_voice(self):
        cast = json.loads((PERSONAS / "characters.json").read_text())["characters"]
        self.assertGreaterEqual(len(cast), 10)
        noise = np.random.default_rng(0).normal(0, 0.1, 3200).astype(np.float32)
        for name, role in cast.items():
            self.assertTrue((PERSONAS / "voices" / f"{role['voice']}_en.flac").exists(), name)
            effect = VoiceEffect(role["sound"])
            for _ in range(20):
                out = effect.process(noise)
                self.assertEqual(len(out), 3200)
                self.assertTrue(np.isfinite(out).all() and np.abs(out).max() <= 1)

    def test_mouth(self):
        self.assertGreater(mouth_level(0.2 * np.ones(3200)), 0.5)
        self.assertEqual(mouth_level(np.zeros(3200)), 0.0)

    def test_listener(self):
        rng = np.random.default_rng(0)
        quiet = lambda seconds: rng.normal(0, 0.0015, int(24000 * seconds)).astype(np.float32)
        word = quiet(0.5)
        word += 0.1 * np.sin(np.arange(len(word)) * 0.08).astype(np.float32)
        sound = np.concatenate([quiet(1), word, quiet(1.5), word, quiet(1)])
        listener = Listener()
        found = [u for i in range(0, len(sound) - 3199, 3200) if (u := listener.push(sound[i:i + 3200])) is not None]
        self.assertEqual(len(found), 2)
        self.assertTrue(0.5 < len(found[0]) / 16000 < 1.5)

    def test_every_line_is_prepared(self):
        from engine.real import HaruEngine, LiveCall
        engine = HaruEngine("/nowhere/models", lambda *a: None)
        for ident, base in load().items():
            self.assertEqual(set(engine.reactions[ident]), {o["id"] for o in base["options"]} | {"choices"})
            for who in callers(ident):
                name = engine.cast["characters"][who]["name"]
                opening = base["opening"]["en"].replace("It's Bob!", f"It's {name}!")
                call = LiveCall(engine, dict(base, character=who, name=name, opening=opening), None)
                for key, text in call.texts.items():
                    clip = engine.shelf.get(call.role["voice"], text)
                    self.assertIsNotNone(clip, (ident, who, key))
                    self.assertEqual(" ".join(w for _, w in clip.words), text)
                    self.assertTrue(len(clip.tokens) == len(clip.latents) and np.isfinite(clip.latents).all())

    def test_unsolvable_echo(self):
        """Seen once in a long call: the equation had no solution, which ended the call."""
        from unittest import mock
        rng, canceller = np.random.default_rng(0), EchoCanceller()
        with mock.patch("scipy.linalg.solve_toeplitz", side_effect=np.linalg.LinAlgError("Singular principal minor")) as solver:
            for _ in range(12):
                sound = rng.normal(0, 0.1, 3200).astype(np.float32)
                self.assertTrue(np.array_equal(canceller.push(sound, sound), sound))    # nothing known yet: passed on as it is
        self.assertTrue(solver.called)

    def test_echo(self):
        rng = np.random.default_rng(0)
        voice = np.repeat(rng.uniform(0, 0.2, 400), 480).astype(np.float32) * rng.normal(0, 1, 192000).astype(np.float32)
        for delay, gain in ((2400, 0.3), (7200, 0.1)):
            echo = np.concatenate([np.zeros(delay, dtype=np.float32), voice])[:len(voice)] * gain
            canceller = EchoCanceller()
            clean = np.concatenate([canceller.push(voice[i:i + 3200], echo[i:i + 3200]) for i in range(0, len(voice), 3200)])
            self.assertLess(np.sum(clean[96000:] ** 2), 0.05 * np.sum(echo[96000:] ** 2))


if __name__ == "__main__":
    unittest.main()
