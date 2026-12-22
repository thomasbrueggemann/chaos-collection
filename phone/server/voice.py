"""Gets the voice engine ready: installs its packages into the private venv, then lets it prepare itself."""
from __future__ import annotations

import asyncio
import hashlib
import importlib
import os
import re
import shutil
import sys
from pathlib import Path

PHONE = Path(__file__).resolve().parent.parent
REQUIREMENTS = PHONE / "requirements-voice.txt"
DISK_RESERVE = 5 * 1024 ** 3        # always left free
INSTALL_NEEDS = 1 * 1024 ** 3       # generous: MLX, numpy, scipy
# How much of the whole bar each stage takes. Unknown stages keep the bar where it is.
STAGES = {"install": (0.0, 0.08), "download": (0.08, 0.82), "load": (0.82, 0.94), "warmup": (0.94, 1.0),
          "ready": (1.0, 1.0)}


class SetupError(RuntimeError):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


class Voice:
    def __init__(self, fake, data: Path, on_setup):
        self.fake, self.data, self._on_setup = fake, data, on_setup
        self.engine = None
        self._overall = 0.0
        self._process = None

    # progress may arrive from a worker thread of the engine
    def _progress(self, loop, stage, fraction, detail):
        loop.call_soon_threadsafe(self._report, str(stage), fraction, str(detail or ""))

    def _report(self, stage, fraction, detail):
        try:
            fraction = min(1.0, max(0.0, float(fraction)))
        except (TypeError, ValueError):
            fraction = 0.0
        low, high = STAGES.get(stage, (self._overall, self._overall))
        self._overall = max(self._overall, low + (high - low) * fraction)
        self._on_setup({"t": "setup", "stage": stage, "fraction": round(fraction, 4), "detail": detail[:120],
                        "overall": round(self._overall, 4)})

    async def prepare(self):
        self._overall = 0.0
        loop = asyncio.get_running_loop()
        if not self.fake:
            await self._install()
        importlib.invalidate_caches()
        engine_module = importlib.import_module("engine")
        progress = lambda stage, fraction, detail="": self._progress(loop, stage, fraction, detail)
        # Importing MLX takes a moment; keep the page alive meanwhile.
        engine = await asyncio.to_thread(engine_module.create_engine, self.fake, self.data / "models", progress)
        await engine.prepare()
        self.engine = engine

    async def _install(self):
        if not REQUIREMENTS.exists():
            raise SetupError("no_voice", "requirements-voice.txt is missing")
        digest = hashlib.sha256(REQUIREMENTS.read_bytes()).hexdigest()[:16]
        stamp = Path(sys.prefix) / f".chaos-voice-{digest}"
        if stamp.exists():
            self._report("install", 1.0, "")
            return
        if shutil.disk_usage(self.data).free < DISK_RESERVE + INSTALL_NEEDS:
            raise SetupError("disk_full", "Not enough free disk space (6 GB needed for this step)")
        uv = os.environ.get("CHAOS_PHONE_UV") or shutil.which("uv")
        if uv:
            command = [uv, "pip", "install", "--python", sys.executable, "--require-hashes", "-r", str(REQUIREMENTS)]
        else:
            command = [sys.executable, "-m", "pip", "install", "--disable-pip-version-check", "--require-hashes", "-r", str(REQUIREMENTS)]
        self._report("install", 0.02, "")
        self._process = process = await asyncio.create_subprocess_exec(
            *command, stdin=asyncio.subprocess.DEVNULL, stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT)
        last = []
        fraction = 0.02

        async def lines():
            nonlocal fraction
            async for raw in process.stdout:
                text = raw.decode(errors="replace").strip()
                last.append(text)
                del last[:-8]
                # uv prints a line per finished step; that is all there is to know about its progress
                if re.match(r"Resolved|Prepared|Installed", text):
                    fraction = {"R": 0.2, "P": 0.85, "I": 0.97}[text[0]]
                    self._report("install", fraction, "")

        reader = asyncio.create_task(lines())
        try:
            while process.returncode is None:
                try:
                    await asyncio.wait_for(asyncio.shield(reader), 1)
                    await process.wait()
                except asyncio.TimeoutError:
                    fraction += (0.8 - fraction) * 0.02 if fraction < 0.8 else 0     # creeps, never claims done
                    self._report("install", fraction, "")
        finally:
            reader.cancel()
            await self._stop_process()
        if process.returncode != 0:
            print("[phone] voice packages failed to install:\n" + "\n".join(last), file=sys.stderr)
            raise SetupError("install_failed", "Could not install the voice packages. Is the internet on?")
        stamp.touch()
        self._report("install", 1.0, "")

    async def _stop_process(self):
        process, self._process = self._process, None
        if process and process.returncode is None:
            process.terminate()
            try:
                await asyncio.wait_for(process.wait(), 3)
            except asyncio.TimeoutError:
                process.kill()
                await process.wait()
