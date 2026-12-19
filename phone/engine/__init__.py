"""Voice engine for the phone calls. The contract is in docs/PHONE.md.

    from engine import create_engine          # with phone/ on sys.path
    engine = create_engine(fake=False, models_dir=path, on_progress=callback)
    await engine.prepare()
    call = await engine.start_call(ring_message, "en")

Importing this package needs nothing outside the standard library. numpy, MLX
and the models are only imported by the real engine, inside prepare().
"""
from __future__ import annotations

import os
from pathlib import Path
from typing import Callable, Optional

SAMPLE_RATE = 24000
DEFAULT_MODELS_DIR = Path.home() / "Library/Application Support/ChaosCollection/phone/models"

ProgressFn = Callable[[str, float, str], None]


class EngineError(RuntimeError):
    """Setup failed for a reason worth showing. `code` is stable, the message is readable."""

    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code


def create_engine(fake: bool = False, models_dir: Optional[os.PathLike] = None,
                  on_progress: Optional[ProgressFn] = None):
    """on_progress(stage, fraction, detail) may be called from a worker thread."""
    progress = on_progress or (lambda stage, fraction, detail: None)
    directory = Path(models_dir) if models_dir else DEFAULT_MODELS_DIR
    if fake:
        from .fake import FakeEngine
        return FakeEngine(directory, progress)
    from .real import HaruEngine
    return HaruEngine(directory, progress)


__all__ = ["create_engine", "EngineError", "SAMPLE_RATE", "DEFAULT_MODELS_DIR"]
