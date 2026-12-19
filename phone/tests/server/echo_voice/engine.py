"""A voice engine that says back what it hears. For measuring delay. ECHO_JITTER_MS makes the line stutter."""
import asyncio
import os
import random

JITTER = float(os.environ.get("ECHO_JITTER_MS", 0)) / 1000


class Engine:
    async def prepare(self):
        pass

    async def start_call(self, call, lang):
        return Call()


class Call:
    def __init__(self):
        self.queue, self.bytes = asyncio.Queue(), 0

    def push_audio(self, pcm):
        self.bytes += len(pcm)
        self.queue.put_nowait(pcm)

    def choose(self, option):
        self.queue.put_nowait(None)

    async def events(self):
        while (pcm := await self.queue.get()) is not None:
            if JITTER and random.random() < 0.2:
                await asyncio.sleep(random.uniform(0, JITTER))
            yield {"t": "audio", "pcm": pcm}
        yield {"t": "end"}

    async def close(self):
        # the test reads the number of heard seconds from the confidence
        return {"option": None, "confidence": 0.0, "seconds": self.bytes / 48000}


def create_engine(fake, models_dir, on_progress):
    return Engine()
