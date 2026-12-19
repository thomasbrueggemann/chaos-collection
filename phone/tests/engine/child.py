"""A pretend child for the tests: macOS `say`, pitched up, plus room noise. Nothing is kept in the project."""
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import soundfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from engine.dsp import PitchShifter  # noqa: E402

VOICES = ["Samantha", "Karen", "Moira", "Daniel", "Tessa", "Flo (English (US))", "Sandy (English (UK))"]
FOLDER = Path(tempfile.gettempdir()) / "chaos-phone-test-voices"


def speak(text, index=0, semitones=None, noise=0.0015, level=0.12):
    """24 kHz float32 mono, without leading or trailing silence."""
    FOLDER.mkdir(exist_ok=True)
    voice = VOICES[index % len(VOICES)]
    semitones = semitones if semitones is not None else (3, 4.5, 6, 5, 3.5)[index % 5]
    path = FOLDER / (hashlib.sha1(f"{voice}|{text}".encode()).hexdigest()[:16] + ".wav")
    if not path.exists():
        subprocess.run(["say", "-v", voice, "-o", str(path), "--data-format=LEI16@24000", text], check=True)
    audio, _ = soundfile.read(path, dtype="float32")
    loud = np.flatnonzero(np.abs(audio) > 0.01)
    audio = audio[max(0, loud[0] - 480): loud[-1] + 1200] if len(loud) else audio
    padded = np.concatenate([audio, np.zeros(3200 - len(audio) % 3200 + 3200, dtype=np.float32)])
    shifter = PitchShifter(2 ** (semitones / 12))
    audio = np.concatenate([shifter.process(padded[i:i + 3200]) for i in range(0, len(padded), 3200)])
    audio *= level / (np.sqrt(np.mean(audio[np.abs(audio) > 0.01] ** 2)) + 1e-6)
    rng = np.random.default_rng(index)
    return (np.clip(audio, -1, 1) + rng.normal(0, noise, len(audio))).astype(np.float32)
