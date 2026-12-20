"""Whole calls in real time with the real models and a pretend child.

    "$VENV/bin/python" phone/tests/engine/talk.py [--calls N] [--only situation,...] [--voices N] [--dev] [--silent]
                                                  [--echo MS,DB] [--wav FOLDER] [--seed N]

Per call: the words on the screen against a transcription of the sound, repeats, cut-off sentences, gaps, decision, times.
--voices N: every answer by N different voices. --silent: the child says nothing (with --echo: does the character answer itself?).
--wav writes left = character, right = microphone, for listening."""
import argparse
import asyncio
import random
import resource
import sys
import time
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from answers import DEV, HELD_OUT  # noqa: E402
from child import speak  # noqa: E402
from engine import create_engine  # noqa: E402
from engine.studio import spoken_words, word_errors  # noqa: E402
from game_situations import load  # noqa: E402

RATE, BLOCK = 24000, 480  # the phone sends 20 ms blocks


def plain(text):
    return spoken_words(text)


def doubled(text):
    """Words or groups of words said twice in a row."""
    w, found = plain(text), []
    for size in range(1, 5):
        for i in range(len(w) - 2 * size + 1):
            if w[i:i + size] == w[i + size:i + 2 * size]:
                found.append(" ".join(w[i:i + size]))
    return found


async def one_call(engine, call, answers, index=0, button=None, echo=None, over=None, broken=None):
    """answers: texts, each said when the character has been quiet for half a second. over: the first one
    is said so many seconds into the opening instead, and again in the silence if nobody reacted."""
    spoken = [a if isinstance(a, np.ndarray) else speak(a, index) for a in answers]     # takes a moment, so beforehand
    picked_up = time.perf_counter()
    session = await engine.start_call(call, "en")
    ready_at = time.perf_counter() - picked_up
    session.trace = []
    if broken:      # after so many beats the voice model fails
        step, beats = session.session.step, []

        def breaks(*args):
            beats.append(1)
            if len(beats) > broken:
                raise RuntimeError("test")
            return step(*args)
        session.session.step = breaks
    state = {"over": False, "character": [], "child": [], "said": "", "quiet": 0.0, "answered_at": None, "decision": None,
             "decided_at": None, "first_sound": None, "opening_done": None, "events": [], "words": [],
             "answers": [], "marks": {"child_start": [], "child_end": [], "audio": [], "decision": None, "ready": ready_at, "picked_up": picked_up}}
    room = np.concatenate([[1.0], np.zeros(200), np.random.default_rng(5).normal(0, 0.05, 1800) * np.exp(-np.arange(1800) / 500)])

    def own_sound(position):
        """What the phone's microphone hears of its loudspeaker."""
        if echo is None or not state["character"]:
            return 0.0
        end = position + BLOCK - int(echo[0] * RATE / 1000)
        start = end - BLOCK - len(room) + 1
        if start < 0 or start // 3200 >= len(state["character"]):
            return 0.0
        played = np.concatenate(state["character"][start // 3200:end // 3200 + 1])
        played = np.pad(played[start % 3200:][:end - start], (0, max(0, end - start - len(played[start % 3200:])))) / 32768
        return (np.tanh(np.convolve(played, room, "valid")) * 10 ** (echo[1] / 20)).astype(np.float32)

    async def microphone():
        clock, waiting, rng = time.perf_counter(), list(spoken), np.random.default_rng(index)
        sound, position = None, 0
        while not state["over"]:
            early = over is not None and len(waiting) == len(spoken) and len(state["character"]) * 3200 / RATE > over
            if over is not None and state["decision"]:
                waiting.clear()
            if sound is None and waiting and (early or over is None or len(waiting) < len(spoken)) and (
                    early or state["quiet"] > 0.5 and session.silent):
                sound, position = waiting.pop(0), 0
                state['answers'].append([len(state['child']) * BLOCK / RATE, None])
                state["marks"]["child_start"].append(time.perf_counter())
            if sound is not None:
                block = sound[position:position + BLOCK]
                position += BLOCK
                if position >= len(sound):
                    sound, state["answered_at"], state["quiet"] = None, time.perf_counter(), -2.0
                    state['answers'][-1][1] = len(state['child']) * BLOCK / RATE
                    state["marks"]["child_end"].append(time.perf_counter())
                block = np.pad(block, (0, BLOCK - len(block)))
            else:
                block = rng.normal(0, 0.0015, BLOCK).astype(np.float32)
            block = block + own_sound(len(state["child"]) * BLOCK)
            pcm = (np.clip(block, -1, 1) * 32767).astype("<i2")
            state["child"].append(pcm)
            session.push_audio(pcm.tobytes())
            clock += BLOCK / RATE
            await asyncio.sleep(max(0, clock - time.perf_counter()))

    talking = asyncio.create_task(microphone())
    async for event in session.events():
        kind = event["t"]
        if kind == "audio":
            pcm = np.frombuffer(event["pcm"], dtype="<i2")
            state["character"].append(pcm)
            loud = np.sqrt(np.mean((pcm / 32768.0) ** 2)) > 0.01
            state["marks"]["audio"].append((time.perf_counter(), bool(loud)))
            if loud and state["first_sound"] is None:
                state["first_sound"] = time.perf_counter() - picked_up
            state["quiet"] = min(0, state["quiet"]) if loud else state["quiet"] + len(pcm) / RATE
        elif kind == "say":
            state["said"] += event["text"]
            state["words"].append((len(state["character"]) * 0.13333, event["text"].strip()))
        elif kind == "decision":
            state["decision"], state["decided_at"] = (event["option"], event["confidence"]), time.perf_counter()
            state["marks"]["decision"] = state["marks"]["decision"] or state["decided_at"]
            if button is None:
                waiting_time = state["decided_at"] - (state["answered_at"] or state["decided_at"])
                state["decision_delay"] = waiting_time
        if button and len(state["character"]) == 40:
            session.choose(button)
    state["over"] = True
    await talking
    state["result"] = await session.close()
    state["session"] = session
    return state


def transcribe(engine, audio):
    from scipy.signal import resample_poly
    text = ""
    for start in range(0, len(audio), 20 * RATE):
        part = resample_poly(audio[start:start + 20 * RATE].astype(np.float32) / 32768, 2, 3)
        text += " " + engine.whisper.transcribe(part, seconds=30, max_tokens=160).text
    return text


def judge(state, heard):
    """What a listener would complain about."""
    said = state["said"].strip()
    sound = np.concatenate(state["character"])[: len(state["character"]) * 3200] / 32768.0
    loud = np.sqrt(np.mean(sound[: len(sound) // 800 * 800].reshape(-1, 800) ** 2, axis=1)) > 0.004
    places = np.flatnonzero(loud) / 30
    gaps, delays = [], []
    for a, b in zip(places, places[1:]):
        if b - a < 1.0:
            continue
        turn = [t for t in state["answers"] if t[1] and t[0] < b and t[1] > a]
        if turn:
            delays.append(round(b - turn[-1][1], 2))     # the child was speaking; count from its end
        else:
            before = [w for t, w in state["words"] if t <= a + 0.2]
            if not (before and before[-1][-1] == "?"):   # after a question it waits
                gaps.append((round(a, 1), round(b - a, 1)))
    pieces = [w for w, (_, nxt) in zip([w for _, w in state["words"]], state["words"][1:]) if nxt[0].isupper()]
    extra = [d for d in doubled(heard) if d not in doubled(said)]
    return {"screen": word_errors(said, heard), "repeats": extra, "cut": said[-1:] not in ".!?" or "-" in pieces, "gaps": gaps, "delays": delays}


async def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--calls", type=int, default=0)
    parser.add_argument("--only", default="")
    parser.add_argument("--voices", type=int, default=1)
    parser.add_argument("--dev", action="store_true")
    parser.add_argument("--silent", action="store_true")
    parser.add_argument("--echo", default="")
    parser.add_argument("--over", type=float, default=0, help="the child answers so many seconds into the opening")
    parser.add_argument("--broken", type=int, default=0, help="the voice model fails after so many beats")
    parser.add_argument("--wav", default="")
    parser.add_argument("--seed", type=int, default=1)
    options = parser.parse_args()
    echo = tuple(map(float, options.echo.split(","))) if options.echo else None
    engine = create_engine(fake=False)
    started = time.perf_counter()
    await engine.prepare()
    print(f"ready after {time.perf_counter() - started:.1f} s")
    import mlx.core as mx
    situations = load()
    if options.silent:
        cases = [(s, None, None) for s in situations]
    else:
        cases = list(DEV if options.dev else HELD_OUT)
        random.Random(options.seed).shuffle(cases)
    cases = [c for c in cases if not options.only or c[0] in options.only.split(",")]
    cases = [c for c in cases for _ in range(options.voices)]
    beats, late, screens, openings, right, delays, bad, first = [], [], [], [], 0, [], [], []
    cases = cases[:options.calls or None]
    for index, (situation, wanted, text) in enumerate(cases):
        call = situations[situation]
        answers = [text] if text else []
        goal = wanted
        if text and wanted is None:         # no choice: the child decides when it is asked again
            option = call["options"][index % 3]
            answers, goal = [text, option["label"]["en"]], option["id"]
        voice = index + options.seed
        if options.over:
            answers = answers[:1] + answers
        state = await one_call(engine, call, answers, voice, echo=echo, over=options.over or None, broken=options.broken)
        if state["session"].error and not options.broken:
            raise state["session"].error     # a crash also ends a call quietly
        if state["session"].troubles:
            raise state["session"].troubles[0]
        sound = np.concatenate(state["character"])
        heard = (await engine._worker.run(transcribe, engine, sound)).strip()
        verdict = judge(state, heard)
        opening = call["opening"]["en"]
        openings.append(min(word_errors(opening, " ".join(heard.split()[:n])) for n in range(len(opening.split()) - 4, len(opening.split()) + 6)))
        option = state["result"]["option"]
        right += option == goal
        screens.append(verdict["screen"])
        delays += verdict["delays"]
        first.append(state["first_sound"] or 9)
        beats += state["session"].beat_seconds
        late += state["session"].late
        if verdict["repeats"] or verdict["cut"] or verdict["gaps"] or option != goal or openings[-1] >= 0.1:
            bad.append(index)
        ms = np.array(state["session"].beat_seconds) * 1000
        print(f"\n[{index}] {situation}/{call['character']} child says {answers} -> {option} (wanted {goal}) conf {state['result']['confidence']}"
              f"\n  screen: {state['said'].strip()}\n  sound:  {heard}"
              f"\n  word errors: opening {openings[-1]:.2f}, whole call {verdict['screen']:.2f}; repeats {verdict['repeats']}, cut {verdict['cut']}, "
              f"gaps {verdict['gaps']}, answers after {verdict['delays']} s"
              f"\n  first sound {first[-1]:.2f} s, call {state['result']['seconds']} s, frame p95 {np.percentile(ms, 95):.0f} max {ms.max():.0f} ms, latest frame {1000 * max(state['session'].late):.0f} ms (number {int(np.argmax(state['session'].late))}), "
              f"GPU memory {mx.get_active_memory() / 1e9:.2f} GB, peak {mx.get_peak_memory() / 1e9:.2f}, process {resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1e9:.2f} GB"
              f"\n  {state['session'].trace}", flush=True)
        if options.wav:
            import soundfile
            folder = Path(options.wav)
            folder.mkdir(parents=True, exist_ok=True)
            child = np.concatenate(state["child"])[:len(sound)]
            stereo = np.stack([sound, np.pad(child, (0, len(sound) - len(child)))], axis=1)
            soundfile.write(folder / f"{index:02d}_{situation}_{call['character']}.wav", stereo, RATE)
    ms, late = np.array(beats) * 1000, np.array(late) * 1000
    print(f"\n{len(screens)} calls, decisions right {right}; opening word errors mean {np.mean(openings):.3f} worst {max(openings):.2f}, "
          f"{sum(o >= 0.1 for o in openings)} at 0.1 or more; screen against sound mean {np.mean(screens):.3f} worst {max(screens):.2f}; calls with any fault {bad}\n"
          f"first sound median {np.median(first):.2f} s; answer after child's last sound: median {np.median(delays or [0]):.2f} worst {max(delays or [0]):.2f} s\n"
          f"frames {len(ms)}: compute median {np.median(ms):.1f} p95 {np.percentile(ms, 95):.1f} p99 {np.percentile(ms, 99):.1f} max {ms.max():.0f} ms (budget 133); "
          f"sent after due time: median {np.median(late):.0f} p95 {np.percentile(late, 95):.0f} max {late.max():.0f} ms")


if __name__ == "__main__":
    asyncio.run(main())
