"""python3 -m unittest phone/tests/engine/test_fake.py  (standard library only)"""
import asyncio
import os
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from engine import create_engine  # noqa: E402

CALL = {"t": "ring", "id": 1, "character": "neighbour", "name": "Mr. Plop", "situation": "stuck_in_bin",
        "opening": {"en": "Shall we call an ambulance?"},
        "options": [{"id": "ambulance", "label": {"en": "Ambulance"}},
                    {"id": "pull", "label": {"en": "Pull"}},
                    {"id": "straw", "label": {"en": "Straw"}}]}


async def run(call, choose=None):
    stages = []
    engine = create_engine(fake=True, on_progress=lambda *a: stages.append(a))
    await engine.prepare()
    session = await engine.start_call(call, "en")
    events = []
    async for event in session.events():
        events.append(event)
        session.push_audio(b"\0" * 640)
        if choose and len(events) == 5:
            session.choose(choose)
    return stages, events, await session.close()


class FakeEngineTest(unittest.TestCase):
    def setUp(self):
        os.environ["CHAOS_PHONE_FAKE_SPEED"] = "100"

    def test_script(self):
        stages, events, result = asyncio.run(run({**CALL, "fake_decision": "straw"}))
        self.assertEqual(stages[-1][0], "ready")
        kinds = [e["t"] for e in events]
        self.assertEqual(kinds[-1], "end")
        self.assertLess(kinds.index("decision"), kinds.index("wrapup"))
        self.assertTrue(all(len(e["pcm"]) == 6400 for e in events if e["t"] == "audio"))
        self.assertEqual(result["option"], "straw")

    def test_number_none_button(self):
        self.assertEqual(asyncio.run(run({**CALL, "fake_decision": 2}))[2]["option"], "pull")
        self.assertIsNone(asyncio.run(run({**CALL, "fake_decision": "none"}))[2]["option"])
        _, events, result = asyncio.run(run({**CALL, "fake_decision": "none"}, "ambulance"))
        self.assertEqual((result["option"], result["confidence"]), ("ambulance", 1.0))
        self.assertIn("Ambulance", "".join(e.get("text", "") for e in events))


if __name__ == "__main__":
    unittest.main()
