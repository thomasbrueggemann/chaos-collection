"""Pinned, resumable, checksummed model downloads. Standard library only."""
from __future__ import annotations

import hashlib
import os
import shutil
import ssl
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path

from . import EngineError

KEEP_FREE = 5_000_000_000  # never fill the disk beyond this
CHUNK = 1 << 20
RETRIES = 8


@dataclass(frozen=True)
class RemoteFile:
    path: str
    size: int
    sha256: str


@dataclass(frozen=True)
class ModelSpec:
    folder: str
    repo: str
    revision: str
    files: tuple

    @property
    def size(self):
        return sum(f.size for f in self.files)


HARU = ModelSpec("haru-4b-8bit", "nano16/Haru-4B-mlx-8bit", "6a51b3878088c3bd2371c5035d42011bf7bd6a2c", (
    RemoteFile("config.json", 2735, "ff29b2dab25780d33fe1ea8efc3d1364d31e7bef95b0b08514b935305ba2f427"),
    RemoteFile("quant.json", 61, "3b9d948de8f2d3365354d4a36cfb5e9ac2f336c41991861891830dba8b2acf42"),
    RemoteFile("tokenizer.json", 19989325, "06b9509352d2af50381ab2247e083b80d32d5c0aba91c272ca9ff729b6a0e523"),
    RemoteFile("model.safetensors", 6598478024, "5c3da2f1ea5790b0970482f8b2874d707506362b9d3a040c7312630d7f3ff064"),
))

WHISPER = ModelSpec("whisper-turbo-4bit", "mlx-community/whisper-large-v3-turbo-4bit",
                    "0f058d38170d183f9fdee07908f5b515d91793a8", (
    RemoteFile("config.json", 341, "538e24557b8f9bc504700add5e7bbe32087c2353001ff563e64772ad4398671a"),
    RemoteFile("multilingual.tiktoken", 816730, "b34b360dbb493e781e479794586d661700670d65564001f23024971d1f2fa126"),
    RemoteFile("model.safetensors", 463462982, "e2d6146b49644c13ed7467060d3c43c402bbdfca1f01f1c21f6fbeda23b6567e"),
))
# Writes new lines. Optional: without it the characters say the ready-made ones.
WRITER = ModelSpec("qwen3.5-4b-4bit", "mlx-community/Qwen3.5-4B-MLX-4bit",
                   "32f3e8ecf65426fc3306969496342d504bfa13f3", (
    RemoteFile("config.json", 3366, "f3efc81b2ea8d96a45301037d3ccccbcccdef44a961845c87f286aaddbc6eaaa"),
    RemoteFile("tokenizer.json", 19989343, "87a7830d63fcf43bf241c3c5242e96e62dd3fdc29224ca26fed8ea333db72de4"),
    RemoteFile("model.safetensors", 3034300695, "5fb9acd0246866381cf8c5c354c6db1019f6498eec4ccb4f5edcc71ffeacb2db"),
))
MODELS = (HARU, WHISPER)


def _context():
    try:
        import certifi
        return ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        return ssl.create_default_context()


def missing_bytes(spec, models_dir):
    total = 0
    for item in spec.files:
        target = Path(models_dir) / spec.folder / item.path
        if not (target.exists() and target.stat().st_size == item.size):
            part = target.with_name(target.name + ".part")
            total += item.size - (part.stat().st_size if part.exists() else 0)
    return max(0, total)


def fetch(spec, models_dir, report):
    """Bring `spec` into models_dir/folder. report(done_bytes, total_bytes). Returns the folder."""
    folder = Path(models_dir) / spec.folder
    folder.mkdir(parents=True, exist_ok=True)
    missing = missing_bytes(spec, models_dir)
    if missing:
        free = shutil.disk_usage(folder).free
        if free - missing < KEEP_FREE:
            need = (missing + KEEP_FREE - free) / 1e9
            raise EngineError("disk_full", f"Not enough free disk space: please free up {need:.1f} GB more.")
    done = 0
    for item in spec.files:
        target = folder / item.path
        if not (target.exists() and target.stat().st_size == item.size):
            _fetch_file(spec, item, target, lambda n, base=done: report(base + n, spec.size))
        done += item.size
        report(done, spec.size)
    return folder


def _fetch_file(spec, item, target, report):
    url = f"https://huggingface.co/{spec.repo}/resolve/{spec.revision}/{item.path}"
    part = target.with_name(target.name + ".part")
    digest = hashlib.sha256()
    have = 0
    if part.exists():
        with open(part, "rb") as handle:
            while block := handle.read(CHUNK):
                digest.update(block)
                have += len(block)
    failures = 0
    while have < item.size:
        before = have
        try:
            request = urllib.request.Request(url, headers={"Range": f"bytes={have}-",
                                                           "User-Agent": "chaos-collection"})
            with urllib.request.urlopen(request, timeout=30, context=_context()) as response:
                if have and response.status != 206:
                    raise OSError("server does not resume")
                with open(part, "ab") as handle:
                    while block := response.read(CHUNK):
                        handle.write(block)
                        digest.update(block)
                        have += len(block)
                        report(min(have, item.size))
        except (OSError, urllib.error.URLError) as error:
            if have > before:
                failures = 0
            failures += 1
            if failures > RETRIES:
                raise EngineError("download", f"The download stopped: {error}") from error
            time.sleep(min(20, 2 ** failures))
    if have != item.size or digest.hexdigest() != item.sha256:
        part.unlink(missing_ok=True)
        raise EngineError("checksum", f"{item.path} arrived damaged. Please try again.")
    os.replace(part, target)
