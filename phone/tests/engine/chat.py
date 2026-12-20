"""Little conversations in real time with the real models: the child says several things, we read what comes back.

    "$VENV/bin/python" phone/tests/engine/chat.py [--wav FOLDER]"""
import argparse
import asyncio
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from talk import judge, one_call, transcribe  # noqa: E402  (sets the paths for the rest)
from engine import create_engine  # noqa: E402
from game_situations import load  # noqa: E402

TALKS = [("police_check", ["Yes, we need help! There is a dinosaur in the street!", "The dinosaur is eating our trash truck!", "Do you have a police dog?"]),
         ("police_check", ["No, everything is fine.", "I like donuts too, with chocolate!", "Bye bye!"]),
         ("penguin_escape", ["How many penguins are there?", "Disco!", "My favourite animal is a giraffe."]),
         ("news_photo", ["The blue one!", "My brother threw a toilet on the truck!"]),
         ("wrong_number", ["No, we are a garbage truck!", "You can eat a banana.", "It smells like old cheese."])]


def sentences(words):
    out, fresh = [], True
    for t, w in words:
        if fresh:
            out.append((t, "CHARACTER"))
        out[-1] = (out[-1][0], out[-1][1] + " " + w)
        fresh = w[-1:] in "?.!"
    return out


async def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--wav", default="")
    parser.add_argument("--only", default="")
    args = parser.parse_args()
    calls, engine = load(), create_engine(fake=False)
    await engine.prepare()
    for n, (which, answers) in enumerate(TALKS):
        if args.only and which not in args.only.split(","):
            continue
        state = await one_call(engine, calls[which], answers, n)
        sound = np.concatenate(state["character"])
        heard = (await engine._worker.run(transcribe, engine, sound)).strip()
        lines = sentences(state["words"]) + [(a, "    CHILD " + w) for (a, _), w in zip(state["answers"], answers)]
        print(f"\n== {which}: {state.get('decision')}, {state['result']['seconds']} s, pauses after the child {judge(state, heard)['delays']}, kept going {state['session'].kept} times, latest beat {1000 * max(state['session'].late):.0f} ms, errors {state['session'].error} {state['session'].troubles}")
        print("\n".join(f"{t:6.1f} {w}" for t, w in sorted(lines)), "\n  sound:", heard, "\n ", state["session"].trace, "\n  late beats (number, ms):", [(i, round(1000 * x)) for i, x in enumerate(state["session"].late) if x > 0.05][:20], flush=True)
        if args.wav:
            import soundfile
            Path(args.wav).mkdir(parents=True, exist_ok=True)
            child = np.concatenate(state["child"])[:len(sound)]
            soundfile.write(Path(args.wav) / f"{n}_{which}.wav", np.stack([sound, np.pad(child, (0, len(sound) - len(child)))], axis=1), 24000)


if __name__ == "__main__":
    asyncio.run(main())
