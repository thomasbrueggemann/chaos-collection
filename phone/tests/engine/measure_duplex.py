"""Delay and turn-taking of whole calls, real models, nothing played through a loudspeaker.

    "$VENV/bin/python" phone/tests/engine/measure_duplex.py [delay|barge|quiet|laugh|shout|pause|two|all] [--wav FOLDER] [--n N]

delay: child answers politely after the question (12 different calls): time from the end of the child's sentence to the first sound
       of the answer, split into listening / understanding / starting; time from picking up to the first hello.
barge: child answers while the character is still speaking its opening: how long does the character go on talking.
quiet: child says nothing (plain and with an echo of the character's own voice): does it ask, give up, answer itself?
laugh, shout, pause (long pause in the middle of a sentence), two (two children at once): decision and behaviour.
Prints one line per call and a line starting SUMMARY per scenario (numbers only)."""
import asyncio
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import talk  # noqa: E402
from answers import HELD_OUT  # noqa: E402
from child import speak  # noqa: E402
from engine import create_engine  # noqa: E402
from game_situations import load  # noqa: E402

RATE, FRAME = 24000, 3200


def first_loud_after(state, moment):
    return next((t - moment for t, loud in state["marks"]["audio"] if loud and t > moment), None)


def silence(seconds):
    return np.zeros(int(seconds * RATE), dtype=np.float32)


def talking_over(state, answer):
    """Seconds of the character's voice while the child speaks (both on the call's clock) and how long it carries on after the child starts."""
    start, end = answer[0], answer[1] if answer[1] else answer[0] + 2
    loud = [float(np.sqrt(np.mean((np.asarray(f) / 32768.0) ** 2))) > 0.01 for f in state["character"]]
    first = int(start * RATE / FRAME)
    overlap = sum(min(end, (k + 1) * FRAME / RATE) - max(start, k * FRAME / RATE) for k, l in enumerate(loud)
                  if l and (k + 1) * FRAME / RATE > start and k * FRAME / RATE < end)
    stop = None
    for k in range(first, len(loud) - 2):
        if not any(loud[k:k + 3]):
            stop = k * FRAME / RATE - start
            break
    return overlap, stop


async def run(engine, name, cases, **options):
    results = []
    wav = options.pop("_wav", None)
    for number, (situation, wanted, answers, extra) in enumerate(cases):
        call = load()[situation]
        if hasattr(engine, "prepare_call"):      # the game's call rings for a while before it is picked up
            await engine.prepare_call(call)
            await asyncio.sleep(3)
        state = await talk.one_call(engine, call, answers, number + 1, **{**options, **extra})
        session = state["session"]
        if session.troubles:
            raise session.troubles[0]
        marks, option = state["marks"], state["result"]["option"]
        row = {"situation": situation, "wanted": wanted, "got": option, "ok": option == wanted,
               "hello": round(state["first_sound"] or 9, 2), "ready": round(marks["ready"], 2),
               "seconds": state["result"]["seconds"], "asks": sum(state["said"].count(w) for w in ("Sorry,", "Hello? Are", "So, which")),
               "frame_ms": round(1000 * float(np.percentile(session.beat_seconds, 95)), 1)}
        ends, starts = marks["child_end"], marks["child_start"]
        if ends:
            # the last answer is the one that counts
            end = ends[-1]
            row["delay"] = round(first_loud_after(state, end) or 9, 2)
            heard = [t for t in session.trace if t[0] == "heard"]
            matched = [t for t in session.trace if t[0] == "match"]
            if heard and matched:
                row["listen"] = round(heard[-1][1] + session.started - end, 2)          # end of the sentence -> text
                row["decide"] = round(marks["decision"] - end, 2) if marks["decision"] else None
        n = len(call["opening"]["en"].split())
        if len(state["words"]) > n:        # how long after the last word of the opening does it ask again (child answered over it and was lost)
            row["ask_after"] = round(state["words"][n][0] - state["words"][n - 1][0], 2)
        if name in ("barge",) and state["answers"]:
            row["overlap"], row["stop"] = (round(x, 2) if x is not None else None for x in talking_over(state, state["answers"][0]))
        if marks["decision"]:        # silent stretches between the sounds that follow the decision: the joints between the lines
            run, worst, started = 0, 0, False
            for t, loud in marks["audio"]:
                if t < marks["decision"]:
                    continue
                if loud:
                    worst, run, started = max(worst, run) if started else 0, 0, True
                else:
                    run += 1
            row["gap"] = round(worst * FRAME / RATE, 2)
        row["decisions"] = sum(1 for t in session.trace if t[0] == "match" and t[2])
        row["heard"] = [t[2] for t in session.trace if t[0] == "heard"][:4]
        if name in ("barge", "quiet"):
            row["trace"] = [t[:3] for t in session.trace]
        row["trace_echo"] = sum(1 for t in session.trace if t[0] in ("echo", "early"))
        print(name, json.dumps(row), flush=True)
        results.append(row)
        if wav is not None:
            import soundfile
            folder = Path(wav)
            folder.mkdir(parents=True, exist_ok=True)
            sound = np.concatenate(state["character"]) / 32768.0
            child = np.concatenate(state["child"]) / 32768.0
            child = np.pad(child[:len(sound)], (0, max(0, len(sound) - len(child))))
            level = lambda x: float(np.sqrt(np.mean(x[np.abs(x) > 0.02 * (np.abs(x).max() + 1e-9)] ** 2))) + 1e-9      # loudness of the voiced part
            mix = sound * (0.1 / level(sound)) + child * (0.1 / level(child))       # both sides equally loud
            mix = mix * (0.9 / max(1e-9, float(np.abs(mix).max())))
            soundfile.write(folder / f"{name}_{number:02d}_{situation}.wav", np.clip(mix, -1, 1), RATE)
    return results


def summary(name, rows):
    def stat(key):
        values = [r[key] for r in rows if r.get(key) is not None]
        return (round(float(np.median(values)), 2), round(float(max(values)), 2)) if values else None
    out = {"scenario": name, "calls": len(rows), "right": sum(r["ok"] for r in rows)}
    for key in ("hello", "ready", "delay", "listen", "decide", "overlap", "stop", "ask_after", "asks", "gap", "decisions", "trace_echo", "seconds", "frame_ms"):
        out[key + " (median, worst)"] = stat(key)
    print("SUMMARY", json.dumps(out), flush=True)


async def hangup(engine, busy=False):
    """Three calls in a row, each hung up after a few seconds (the phone loses Wi-Fi in the second: no sound for 4 s).
    busy: a second process keeps the GPU busy meanwhile, as the game does."""
    import subprocess
    import time
    import mlx.core as mx
    load = None
    if busy:
        load = subprocess.Popen([sys.executable, "-c", (
            "import mlx.core as mx, time\na = mx.random.normal((2048, 2048))\nend = time.time() + 60\n"
            "while time.time() < end:\n    for _ in range(6): a = (a @ a) * 0.001\n    mx.eval(a)\n    time.sleep(0.004)\n")])
        await asyncio.sleep(2)
    rows = []
    for number, situation in enumerate(("stuck_in_bin", "mayor_visit", "gary_sad")):
        call = load_calls()[situation]
        if hasattr(engine, "prepare_call"):
            await engine.prepare_call(call)
        picked = time.perf_counter()
        session = await engine.start_call(call, "en")
        late, first, started = [], None, time.perf_counter()
        async for event in session.events():
            if event["t"] == "audio":
                pcm = np.frombuffer(event["pcm"], dtype="<i2")
                if first is None and np.sqrt(np.mean((pcm / 32768.0) ** 2)) > 0.01:
                    first = time.perf_counter() - picked
                if time.perf_counter() - started < 4 or number != 1:          # the second call hears nothing for 4 s: no mic at all
                    session.push_audio(bytes(len(pcm) * 2))
            if time.perf_counter() - started > 5 + number:
                break
        began = time.perf_counter()
        await session.close()
        row = {"call": number, "hello": round(first or 9, 2), "close_s": round(time.perf_counter() - began, 2),
               "frame_ms_p95": round(1000 * float(np.percentile(session.beat_seconds, 95)), 1),
               "late_ms_p95": round(1000 * float(np.percentile(session.late, 95)), 1), "late_ms_max": round(1000 * max(session.late), 1),
               "gpu_gb_after": round(mx.get_active_memory() / 1e9, 2), "error": repr(session.error) if session.error else None}
        print("hangup" + ("+busy" if busy else ""), json.dumps(row), flush=True)
        rows.append(row)
    if load:
        load.terminate()
    return rows


def load_calls():
    return load()


async def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    which = args[0] if args else "all"
    wav = sys.argv[sys.argv.index("--wav") + 1] if "--wav" in sys.argv else None
    count = int(sys.argv[sys.argv.index("--n") + 1]) if "--n" in sys.argv else 12
    engine = create_engine(fake=False)
    await engine.prepare()
    situations = load()
    picked = [c for c in HELD_OUT if c[1]][::3][:count]
    extra = {"_wav": wav}
    plan = {}
    plan["delay"] = [(s, w, [t], {}) for s, w, t in picked]
    # the first answer comes while the opening is still being spoken
    plan["barge"] = [(s, w, [t], {"over": 2.0 + 0.5 * i}) for i, (s, w, t) in enumerate(picked[:4])]
    plan["quiet"] = [(s, None, [], {}) for s in ("stuck_in_bin", "goose_trouble")] + \
                    [(s, None, [], {"echo": (60.0, -12.0)}) for s in ("truck_fire", "mayor_visit")]
    plan["laugh"] = [(s, None, [speak("ha ha ha ha ha ha ha", i + 2, level=0.2)], {}) for i, s in enumerate(("gnome_missing", "gary_sad", "wobbly_truck"))]
    plan["shout"] = [(s, w, [np.clip(speak(t, i, level=0.5) * 3, -1, 1).astype(np.float32)], {}) for i, (s, w, t) in enumerate(picked[:4])]
    gap = lambda a, b, i, seconds: np.concatenate([speak(a, i), silence(seconds), speak(b, i)]).astype(np.float32)
    plan["pause"] = [("rubber_ducks", "hats", [gap("I think", "duck hats for everybody", 0, 0.9)], {}),
                     ("stuck_in_bin", "straw", [gap("Hmm, let me think", "give him a straw", 1, 1.1)], {}),
                     ("truck_fire", "marshmallow", [gap("Um", "a giant marshmallow", 2, 0.8)], {}),
                     ("wobbly_truck", "hug", [gap("It needs", "a really big hug", 3, 0.7)], {})]
    mix = lambda a, b: (np.pad(a, (0, max(0, len(b) - len(a)))) * 0.8 + np.pad(b, (0, max(0, len(a) - len(b)))) * 0.8).astype(np.float32)
    plan["two"] = [("rubber_ducks", None, [mix(speak("duck hats", 0), speak("the bubble bath", 3))], {}),
                   ("stuck_in_bin", None, [mix(speak("the ambulance", 1), speak("a straw", 4))], {}),
                   ("truck_fire", None, [mix(speak("the ducks", 2), speak("my birthday", 5))], {})]
    for name in [n for n in which.split(",") if n in ("hangup", "busy")]:
        await hangup(engine, busy=name == "busy")
    for name in (plan if which == "all" else [n for n in which.split(",") if n in plan]):
        summary(name, await run(engine, name, plan[name], **extra))


if __name__ == "__main__":
    asyncio.run(main())
