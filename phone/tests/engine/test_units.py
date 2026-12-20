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
from engine.dsp import FormantFix, PitchShifter, VoiceEffect, mouth_level, soft_limit  # noqa: E402
from engine.listen import EchoCanceller, Listener  # noqa: E402
from engine.safety import unwanted  # noqa: E402
from game_situations import callers, load  # noqa: E402

PERSONAS = Path(__file__).resolve().parents[2] / "personas"


class Decisions(unittest.TestCase):
    def test_the_police_understands_no(self):
        from game_situations import load
        matcher = Matcher(load()["police_check"]["options"])
        for text, option in (("no everything is fine", "fine"), ("yes everything is fine", "fine"), ("we don't need help", "fine"), ("no help needed", "fine"),
                             ("there is no chaos here", "fine"), ("yes", "help"), ("no we need help", "help"), ("yes please help us", "help")):
            self.assertEqual(matcher.match(text).option, option, text)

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

    def test_loudness_is_smooth(self):
        """No steps in the gain at the borders of the 133 ms frames (they were up to 3 dB), equal loudness for quiet and loud lines."""
        rng = np.random.default_rng(1)
        t = np.arange(24000 * 6) / 24000
        voice = (np.sin(2 * np.pi * 180 * t) + 0.5 * np.sin(2 * np.pi * 360 * t) + 0.02 * rng.normal(size=len(t))).astype(np.float32)
        words = voice * (0.5 + 0.5 * np.sin(2 * np.pi * 3 * t)) ** 2     # syllables, 3 per second
        for loud in (0.05, 0.3):
            effect = VoiceEffect({})
            out = np.concatenate([effect.process(loud * words[i:i + 3200]) for i in range(0, len(words), 3200)])
            border = np.arange(3200, len(out) - 3200, 3200)
            # compare level just before and just after each border, on the same stretch of the input
            gain = lambda a, b: np.sqrt(np.mean(out[a:b] ** 2)) / (np.sqrt(np.mean((loud * words[a:b]) ** 2)) + 1e-9)
            steps = [abs(20 * np.log10(gain(b, b + 240) / gain(b - 240, b))) for b in border if np.abs(words[b - 240:b + 240]).min() >= 0 and np.sqrt(np.mean(words[b - 240:b + 240] ** 2)) > 0.2]
            self.assertLess(max(steps), 0.5, loud)
            self.assertLess(np.abs(out).max(), 1.0001)
        # quiet and loud speech come out about equally loud
        levels = []
        for loud in (0.1, 0.4):
            effect = VoiceEffect({})
            out = np.concatenate([effect.process(loud * words[i:i + 3200]) for i in range(0, len(words), 3200)])
            levels.append(np.sqrt(np.mean(out[48000:] ** 2)))
        self.assertLess(abs(20 * np.log10(levels[0] / levels[1])), 3.0)    # 12 dB apart on the way in

    def test_gain_rests_in_pauses(self):
        voice = 0.1 * np.sin(2 * np.pi * 200 * np.arange(3200 * 12) / 24000).astype(np.float32)
        effect = VoiceEffect({})
        for i in range(0, len(voice), 3200):
            effect.process(voice[i:i + 3200])
        before = effect.now
        for _ in range(30):
            self.assertLess(np.abs(effect.process(np.zeros(3200, dtype=np.float32))).max(), 0.01 + 1e-3)
        self.assertEqual(effect.now, before)        # a pause doesn't wind the gain up

    def test_soft_limit(self):
        x = np.linspace(-3, 3, 10001, dtype=np.float32)
        y = soft_limit(x)
        self.assertLessEqual(np.abs(y).max(), 1.0)
        self.assertTrue(np.array_equal(y[np.abs(x) <= 0.6], x[np.abs(x) <= 0.6]))      # quiet sounds untouched
        self.assertTrue(np.all(np.diff(y) >= 0))                                      # still rising everywhere
        self.assertLess(np.abs(np.diff(y, 2)).max(), 1e-3)                            # no kink at the knee

    def test_formants_move_less_than_pitch(self):
        """Pitch +5 semitones with the formants following 40 %: the envelope sits between the two."""
        rng = np.random.default_rng(0)
        n = 24000 * 2
        pulses = np.zeros(n, dtype=np.float32)
        pulses[::200] = 1                                          # 120 Hz
        from scipy.signal import lfilter
        voice = pulses
        for f, bw in ((500, 80), (1500, 110), (2500, 160)):
            r = np.exp(-np.pi * bw / 24000)
            voice = lfilter([1 - r], [1, -2 * r * np.cos(2 * np.pi * f / 24000), r * r], voice)
        voice = (0.3 * voice / np.abs(voice).max()).astype(np.float32)
        ratio = 2 ** (5 / 12)
        seconds = {}
        for share in (1.0, 0.4):
            effect = FormantFix(ratio, share)
            shifter = PitchShifter(ratio)
            out = np.concatenate([effect.process(shifter.process(voice[i:i + 3200])) for i in range(0, n, 3200)])
            self.assertEqual(len(out), n)
            seconds[share] = self.second_formant(out[24000:48000])
        self.assertAlmostEqual(seconds[1.0], 1500 * ratio, delta=150)
        self.assertAlmostEqual(seconds[0.4], 1500 * ratio ** 0.4, delta=120)

    @staticmethod
    def second_formant(sound):
        """Linear prediction, order 14, on 30 ms windows; the median of the second pole."""
        from scipy.linalg import solve_toeplitz
        found = []
        for start in range(0, len(sound) - 720, 360):
            x = sound[start:start + 720] * np.hanning(720)
            x = np.append(x[0], x[1:] - 0.97 * x[:-1])
            r = np.correlate(x, x, "full")[719:734]
            poles = np.roots(np.concatenate([[1], -solve_toeplitz(r[:14], r[1:15])]))
            poles = poles[np.imag(poles) > 0.01]
            f, width = np.angle(poles) * 24000 / (2 * np.pi), -np.log(np.abs(poles)) * 24000 / np.pi
            f = np.sort(f[(f > 150) & (width < 400)])
            if len(f) >= 3:
                found.append(f[1])
        return float(np.median(found))

    def test_robot_keeps_level(self):
        """The comb filter of the robots used to swing the level by up to 19 dB with the pitch of the voice."""
        t = np.arange(24000 * 3) / 24000
        for robot in (110, 140, 220):
            swing = []
            for f0 in range(100, 260, 7):
                tone = (0.3 * sum(np.sin(2 * np.pi * f0 * k * t) / k for k in range(1, 12))).astype(np.float32)
                out = np.concatenate([VoiceEffect({"robot": robot}).process(tone)])
                swing.append(20 * np.log10(np.sqrt(np.mean(out[24000:] ** 2)) / np.sqrt(np.mean(tone[24000:] ** 2))))
            self.assertLess(max(swing) - min(swing), 9.0, robot)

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

    def test_listener_sketch(self):
        """A first version of the utterance is offered before it is over; speech that goes on voids it; the finished
        utterance is that version plus the silence that ended it."""
        rng = np.random.default_rng(0)
        quiet = lambda seconds: rng.normal(0, 0.0015, int(24000 * seconds)).astype(np.float32)
        word = quiet(0.5)
        word += 0.1 * np.sin(np.arange(len(word)) * 0.08).astype(np.float32)

        def run(sound):
            listener, sketches, final = Listener(), [], []
            for i in range(0, len(sound) - 3199, 3200):
                done = listener.push(sound[i:i + 3200])
                sketches.append(None if listener.sketch is None else listener.sketch.copy())
                if done is not None:
                    final.append(done)
            return sketches, final
        sketches, final = run(np.concatenate([quiet(1), word, quiet(1.5)]))
        self.assertEqual(len(final), 1)
        offered = [s for s in sketches if s is not None]
        self.assertTrue(offered)
        self.assertLess(len(offered[0]), len(final[0]))
        self.assertTrue(np.allclose(offered[0][:-64], final[0][:len(offered[0]) - 64], atol=1e-4))   # but for the very end
        # a pause shorter than the end of an utterance: a sketch comes and goes, then one utterance
        sketches, final = run(np.concatenate([quiet(1), word, quiet(0.3), word, quiet(1.5)]))
        self.assertEqual(len(final), 1)
        self.assertTrue(any(s is not None for s in sketches))
        flags = [s is not None for s in sketches]
        self.assertIn(True, flags)
        self.assertIn(False, flags[flags.index(True):])      # it went away again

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
