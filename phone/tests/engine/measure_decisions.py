"""Decision accuracy: spoken answers -> Listener -> Whisper -> Matcher -> Chooser, as in a call.

    "$VENV/bin/python" phone/tests/engine/measure_decisions.py [dev|held_out|all] [-v] [--draft]

--draft: recognition of the first try begins on the sketch of the utterance, as in a call (engine.real.Draft).
"""
import collections
import sys
import time
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from answers import DEV, HELD_OUT  # noqa: E402
from child import speak  # noqa: E402
from engine import DEFAULT_MODELS_DIR  # noqa: E402
from engine.real import FRAME, HaruEngine, LiveCall  # noqa: E402
from game_situations import load  # noqa: E402



def main():
    which = next((a for a in sys.argv[1:] if a in ("dev", "held_out", "all")), "all")
    verbose = "-v" in sys.argv
    drafts = "--draft" in sys.argv
    from engine.listen import Listener
    from engine.steering import Chooser
    engine = HaruEngine(DEFAULT_MODELS_DIR, lambda *a: None)
    engine._load()
    situations = load()
    table = collections.Counter()
    by = collections.Counter()
    times = []
    cases = ([] if which == "held_out" else DEV) + ([] if which == "dev" else HELD_OUT)
    choosers = {}
    for number, (situation, wanted, text) in enumerate(cases):
        call = LiveCall(engine, situations[situation], None)
        call.trace, call.phase, call.seconds = [], "question", 100.0
        call.last_word_at = 0
        got = []
        call._decide = lambda option, confidence, by, got=got: got.append((option, confidence))
        if situation not in choosers:
            options = [(o["id"], o["label"]["en"].rstrip("!?. "), o["hints"]["en"][:4]) for o in call.options]
            choosers[situation] = Chooser(engine.haru, call.opening, options)
        call.chooser = choosers[situation]
        audio = np.concatenate([np.zeros(FRAME), speak(text, number), np.zeros(3 * FRAME)]).astype(np.float32)
        audio += np.random.default_rng(number).normal(0, 0.0015, len(audio)).astype(np.float32)
        listener, started, sketch = Listener(), time.perf_counter(), None
        for start in range(0, len(audio) - FRAME + 1, FRAME):
            utterance = listener.push(audio[start:start + FRAME])
            if getattr(listener, "sketch", None) is not None and sketch is None:
                sketch = listener.sketch.copy()
            if utterance is not None:
                draft = None
                if drafts and sketch is not None:
                    from engine.listen import lowered
                    from engine.real import LISTEN_SECONDS, Draft
                    draft = Draft(engine.whisper.steps(lowered(sketch, -3), prompt=call.vocabulary, max_tokens=32, seconds=LISTEN_SECONDS))
                    nothing = sum(1 for _ in draft.gen)
                for _ in (call._understand(utterance, None, draft) if drafts else call._understand(utterance)):
                    pass
            if getattr(listener, "sketch", None) is None:
                sketch = None
        times.append(time.perf_counter() - started)
        option = got[-1][0] if got else None
        result = "right" if option == wanted else ("asks again" if option is None else "wrong")
        table[result] += 1
        reason = next((t[4] for t in reversed(call.trace) if t[0] == "match"), "nothing heard")
        by[reason] += 1
        if verbose or result != "right":
            heard = " / ".join(t[2] for t in call.trace if t[0] == "heard")
            print(f"  {result:10} said {text!r} heard {heard!r} want {wanted} got {got[-1] if got else None} ({reason}, chooser {next((t[5] for t in call.trace if t[0] == 'match'), None)})")
    total = sum(table.values())
    print(f"{which}: {total} answers, right {table['right']} ({100 * table['right'] / total:.0f} %), "
          f"asks again {table['asks again']}, wrong {table['wrong']}; {dict(by)}; "
          f"recognition median {1000 * np.median(times):.0f} ms")


if __name__ == "__main__":
    main()
