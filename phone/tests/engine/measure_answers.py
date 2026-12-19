"""Haru's free answers to a child that says something else, for reading: does it make sense?

    "$VENV/bin/python" phone/tests/engine/measure_answers.py [--seeds N]"""
import argparse
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from child import speak  # noqa: E402
from engine import DEFAULT_MODELS_DIR  # noqa: E402
from engine.real import FRAME, HaruEngine, LiveCall  # noqa: E402
from engine.steering import Take  # noqa: E402
from engine.studio import check, finish  # noqa: E402
from game_situations import load  # noqa: E402

SAYINGS = ["Who are you?", "I like trains", "Um, I don't know", "What's your name?", "Why?", "I have a dog", "Are you okay?",
           "My favourite colour is blue", "Where are you?", "Hello!", "That's so funny!", "I need to pee"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--seeds", type=int, default=2)
    options = parser.parse_args()
    engine = HaruEngine(DEFAULT_MODELS_DIR, lambda *a: None)
    engine._load()
    situations = [c for c in load().values() if c["character"] != "raccoon"]
    made = understood = total = 0
    for index, saying in enumerate(SAYINGS):
        call = LiveCall(engine, situations[index % len(situations)], None)
        call.get_ready()
        opening = call.clips["opening"]
        for token, latent in zip(opening.tokens, opening.latents):
            call.session.step(np.zeros(FRAME, dtype=np.float32), token, latent)
        sound = np.concatenate([np.zeros(2 * FRAME, dtype=np.float32), speak(saying, index), np.zeros(5 * FRAME, dtype=np.float32)])
        for start in range(0, len(sound) - FRAME + 1, FRAME):
            call.session.step(sound[start:start + FRAME])
        print(f"\n{call.name}, child: {saying}")
        for seed in range(options.seeds):
            total += 1
            clip = finish(Take(engine.haru, call.session.state, seed).answer())
            if clip is None:
                print("   -")
                continue
            made += 1
            heard = finish(check(engine.haru, engine.whisper, clip, call.sound))
            understood += clip.errors <= 0.2
            print(f"   {clip.errors:.2f} {clip.text}   [{heard}]", flush=True)
        call.release()
    print(f"\n{total} tries, {made} finished sentences, {understood} understandable")


if __name__ == "__main__":
    main()
