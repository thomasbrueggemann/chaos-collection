"""The page in a real headless Chrome with a fake microphone: python -m unittest -v test_browser"""
import asyncio
import os
import pathlib
import statistics
import sys
import unittest

from browser import CHROME, Browser
from fake_game import Game, START

HERE = pathlib.Path(__file__).resolve().parent
PATCH_AUDIO = """
// The test keeps the page's AudioContext, gives it a synthetic microphone that clicks, and records in one clock
// what the browser hands to the page as microphone and what the page hands to the loudspeaker.
(() => {
  const Real = window.AudioContext;
  window.AudioContext = class extends Real { constructor(o) { super(o); window.__ctx = this; } };
  const Node = window.AudioWorkletNode;
  window.AudioWorkletNode = class extends Node { constructor(c, n, o) { super(c, n, o); window.__stats = [];
    if (n === 'playback') this.port.addEventListener('message', (e) => window.__stats.push([e.data.waiting, e.data.margin, e.data.dry])); } };
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function (to, ...rest) {
    if (window.__tap && to === window.__ctx.destination && this instanceof AudioWorkletNode) connect.call(this, window.__tap, 0, 1);
    if (window.__tap && this instanceof MediaStreamAudioSourceNode) connect.call(this, window.__tap, 0, 0);
    return connect.call(this, to, ...rest);
  };
  navigator.mediaDevices.getUserMedia = async () => {
    const ctx = window.__ctx, out = ctx.createMediaStreamDestination();
    const clicks = ctx.createBuffer(1, ctx.sampleRate * 0.7, ctx.sampleRate), d = clicks.getChannelData(0);
    for (let i = 0; i < ctx.sampleRate * 0.01; i++) d[i] = 0.8 * Math.sin(2 * Math.PI * 1000 * i / ctx.sampleRate);
    const s = ctx.createBufferSource(); s.buffer = clicks; s.loop = true; s.start();
    s.connect(out);
    window.__tap = ctx.createChannelMerger(2);
    const rec = ctx.createScriptProcessor(1024, 2, 1);
    window.__rec = [[], []];
    rec.onaudioprocess = (e) => [0, 1].forEach((c) => window.__rec[c].push(...e.inputBuffer.getChannelData(c)));
    connect.call(window.__tap, rec); connect.call(rec, ctx.destination);
    return out.stream;
  };
})();
"""
DELAYS = """(() => {
  const [a, b] = window.__rec, rate = window.__ctx.sampleRate;
  const starts = (x) => { const out = []; for (let i = 0; i < x.length; i++) if (Math.abs(x[i]) > 0.15) { out.push(i); i += rate * 0.3; } return out; };
  const said = starts(a), heard = starts(b);
  return heard.map((h) => { const s = said.filter((x) => x <= h).pop(); return s === undefined ? null : (h - s) / rate * 1000; }).filter((x) => x !== null);
})()"""


@unittest.skipUnless(os.path.exists(CHROME), "Google Chrome is not installed")
class PageTest(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.games = []

    async def asyncTearDown(self):
        for game in self.games:
            game.close()

    async def game(self, command=None, **environment):
        game = await asyncio.to_thread(Game, ["--fake"], {"CHAOS_PHONE_FAKE_DELAY": "2", **environment}, True, None, command)
        self.games.append(game)
        game.url = (await self.hear(game, "qr"))["url"]
        return game

    @staticmethod
    async def hear(game, kind, seconds=15, **fields):
        return await asyncio.to_thread(game.wait, kind, seconds, **fields)

    async def open(self, browser, game, script=None):
        page = await browser.page()
        if script:
            await page.send("Page.addScriptToEvaluateOnNewDocument", source=script)
        await page.send("Page.navigate", url=game.url)
        return page

    async def to_idle(self, page, game):
        await page.until("document.readyState === 'complete' && document.querySelector('#toys .toy')")
        await page.tap("#go")
        await page.state("test", 20)
        self.assertTrue(await page.js("!document.getElementById('ringer').paused"))
        await page.tap("#test-ok")
        await page.state("idle")
        await self.hear(game, "ready")
        self.assertTrue(await page.js("document.getElementById('ringer').paused"))

    async def whole_call(self, page, game):
        number = game.ring(0)
        await page.state("ring")
        await page.until("(r => !r.paused && r.currentTime > 0.1 && r.loop)(document.getElementById('ringer'))")
        await page.tap("#answer")
        await self.hear(game, "answered", id=number)
        await page.state("call")
        self.assertTrue(await page.js("document.getElementById('ringer').paused"))
        await page.until("document.querySelector('#call-face .open').getAttribute('visibility') === 'visible'")
        await page.until("[...document.querySelectorAll('#meter i')].some(i => !i.style.transform.includes('0.18'))")
        await page.until("document.querySelector('.option.picked')")
        await page.state("ended")
        result = await self.hear(game, "result", id=number)
        self.assertEqual((result["option"], result["by"]), ("ambulance", "voice"))
        game.send(t="outcome", id=number, text={"en": "All fine <b>here</b>"})
        await page.until("!document.getElementById('paper').hidden")
        self.assertEqual(await page.js("document.getElementById('paper-text').textContent"), "All fine <b>here</b>")
        await page.tap("#ended-ok")
        await page.state("idle")

    async def test_call_after_accepting_the_certificate_warning(self):
        """A German phone. Nothing is switched off here: the warning page comes up, gets clicked through, and WSS, microphone and wake lock work."""
        game = await self.game()
        async with Browser(accept_certificate=False) as browser:
            page = await self.open(browser, game, "Object.defineProperty(navigator, 'language', { get: () => 'de-DE' });")
            await page.send("Emulation.setLocaleOverride", locale="de-DE")
            await page.until("document.getElementById('proceed-link')")
            await page.js("document.getElementById('proceed-link').click()")
            await page.until("document.getElementById('go')")
            await self.to_idle(page, game)
            self.assertEqual(await page.js("document.querySelector('[data-t=tap]').textContent"), "Tap the green button!")
            self.assertTrue(await page.js("isSecureContext && !!navigator.wakeLock"))
            await self.whole_call(page, game)
            await self.whole_call(page, game)
            self.assertEqual([e for e in page.errors if "ERR_CERT" not in e], [])

    async def test_a_photo_of_the_tv_decides(self):
        """The camera films what a phone would see of the TV: tilted, blurred, with a colour cast (film/*.mjpeg)."""
        options = [{"id": i, "icon": e, "label": {"en": i}, "hints": {"en": [i]}} for i, e in (("star", "⭐"), ("gate", "🚪"), ("magnet", "🧲"))]
        for film, wanted in (("red", "star"), ("green", "gate"), ("blue", "magnet")):
            game = await self.game()
            async with Browser(film=pathlib.Path(__file__).parent / "film" / f"{film}.mjpeg") as browser:
                page = await self.open(browser, game)
                await self.to_idle(page, game)
                number = game.ring(0, situation="news_photo", character="flash_news", name="Flash from the News", photo=True, options=options, fake_decision="none", fake_delay=12)
                await page.state("ring")
                await page.tap("#answer")
                await page.state("call")
                await page.until("!document.getElementById('snap-open').hidden")
                if os.environ.get("SHOTS"):
                    await page.shot(os.path.join(os.environ["SHOTS"], f"{film}_call.png"))
                await page.tap("#snap-open")
                await page.until("document.getElementById('finder').dataset.sees >= 0")
                if os.environ.get("SHOTS"):
                    await page.shot(os.path.join(os.environ["SHOTS"], f"{film}_finder.png"))
                await page.tap("#shutter")
                await page.until("document.getElementById('finder').hidden && !document.getElementById('finder-view').srcObject")
                result = await self.hear(game, "result", id=number)
                self.assertEqual((result["option"], result["by"]), (wanted, "button"))
                game.send(t="outcome", id=number, text={"en": "SUPERSTAR TRUCK! Everybody wants to see it. Double points!"})
                await page.until("document.querySelector('#paper-photo canvas')")
                if os.environ.get("SHOTS"):
                    await asyncio.sleep(1)
                    await page.shot(os.path.join(os.environ["SHOTS"], f"{film}_paper.png"))
                await page.tap("#ended-ok")
                await page.state("idle")
                self.assertEqual(page.errors, [])

    async def test_gadgets_and_the_stick(self):
        async with Browser() as browser:
            game = await self.game()
            page = await self.open(browser, game)
            await self.to_idle(page, game)
            game.send(t="play", mode="street", energy=2, wait=False)
            await page.state("street")
            self.assertEqual(await page.js("document.querySelectorAll('#stars i.on').length"), 2)
            await page.tap('.gadget[data-id="disco"]')                  # too expensive: nothing is sent
            await page.tap('.gadget[data-id="rain"]')
            self.assertEqual((await self.hear(game, "gadget"))["id"], "rain")
            game.send(t="play", mode="mini", game=1, name="TRASH DASH", rule="Win!", button="GO", phase="play", place=2, score=-1, item="banana")
            await page.state("mini")
            await asyncio.sleep(0.6)
            self.assertFalse([m for _, m in game.log if m["t"] == "pad"])     # nobody touched it: the robot drives
            touch = """(kind, id, dx, dy) => { const e = document.getElementById(id), r = e.getBoundingClientRect();
              e.dispatchEvent(new PointerEvent(kind, { pointerId: 5, bubbles: true, cancelable: true, clientX: r.left + r.width / 2 + dx * r.width, clientY: r.top + r.height / 2 + dy * r.height })); }"""
            await page.js(f"({touch})('pointerdown', 'stick', 0, 0); ({touch})('pointermove', 'stick', 0.4, 0)")
            pad = await self.hear(game, "pad", x=1)
            self.assertEqual((pad["y"], pad["a"]), (0, False))
            await page.js(f"({touch})('pointerdown', 'action', 0, 0)")
            await self.hear(game, "pad", a=True)
            await page.js(f"({touch})('pointerup', 'action', 0, 0); ({touch})('pointerup', 'stick', 0, 0)")
            await self.hear(game, "pad", x=0, a=False)
            number = game.ring(0)                                       # a call always comes first
            await page.state("ring")
            await page.tap("#decline")
            await self.hear(game, "missed", id=number)
            game.send(t="play", mode="off")
            await page.state("idle", 15)

    async def test_no_camera_leaves_the_pictures_to_tap(self):
        game = await self.game()
        block = "const real = MediaDevices.prototype.getUserMedia; MediaDevices.prototype.getUserMedia = function (w) { return w.video ? Promise.reject(new DOMException('no', 'NotAllowedError')) : real.call(this, w); };"
        async with Browser() as browser:
            page = await self.open(browser, game, block)
            await self.to_idle(page, game)
            number = game.ring(0, photo=True, fake_decision="none", fake_delay=12)
            await page.state("ring")
            await page.tap("#answer")
            await page.until("!document.getElementById('snap-open').hidden")
            await page.tap("#snap-open")
            await page.until("document.getElementById('finder').hidden && document.getElementById('snap-open').hidden")
            await page.tap("#options .option:nth-child(2)")
            self.assertEqual((await self.hear(game, "result", id=number))["option"], "pull")

    async def test_call_without_websocket(self):
        game = await self.game()
        async with Browser() as browser:
            page = await self.open(browser, game, "window.WebSocket = class { constructor() { setTimeout(() => this.onerror && this.onerror(), 5); } close() {} };")
            await self.to_idle(page, game)
            await self.whole_call(page, game)
            self.assertEqual(page.errors, [])

    async def test_microphone_refused(self):
        game = await self.game(CHAOS_PHONE_FAKE_DELAY="40")
        async with Browser() as browser:
            page = await self.open(browser, game, "navigator.mediaDevices.getUserMedia = () => Promise.reject(new DOMException('no', 'NotAllowedError'));")
            await page.until("document.getElementById('go') && document.querySelector('#toys .toy')")
            await page.tap("#go")
            await page.state("nomic")
            await page.tap("#mic-skip")
            await page.state("test", 15)
            await page.tap("#test-ok")
            number = game.ring(1)
            await page.state("ring")
            await page.tap("#answer")
            await page.state("call")
            await asyncio.sleep(6)                                  # longer than the silence limit: the page still reports in
            await page.tap(".option:nth-child(2)")
            result = await self.hear(game, "result", id=number)
            self.assertEqual((result["option"], result["by"]), ("king", "button"))

    async def test_reconnects_during_a_call_and_notices_the_end(self):
        game = await self.game(CHAOS_PHONE_FAKE_DELAY="5")
        patch = "const W = WebSocket; window.WebSocket = class extends W { constructor(...a) { super(...a); window.__ws = this; } };"
        async with Browser() as browser:
            page = await self.open(browser, game, patch)
            await self.to_idle(page, game)
            number = game.ring(0)
            await page.state("ring")
            await page.tap("#answer")
            await asyncio.sleep(1)
            await page.js("window.__ws.close()")
            await self.hear(game, "phone", connected=False)
            await self.hear(game, "phone", connected=True)
            self.assertEqual(await page.js("document.body.dataset.state"), "call")
            self.assertEqual((await self.hear(game, "result", id=number))["option"], "ambulance")
            game.send(t="quit")
            await page.state("gone")

    async def test_old_code(self):
        """The game was restarted on the same port; the page left open from last time asks for the new code."""
        game = await self.game()
        patch = ("const W = WebSocket, F = fetch; window.WebSocket = class extends W { constructor(u) { super(window.__old ? u.replace(/p.[^/]+.ws/, 'p/old/ws') : u); window.__ws = this; } };"
                 "window.fetch = (u, o) => F(window.__old ? String(u).replace(/p.[^/]+.ping/, 'p/old/ping') : u, o);")
        async with Browser() as browser:
            page = await self.open(browser, game, patch)
            await self.to_idle(page, game)
            await page.js("window.__old = true; window.__ws.close()")
            await page.state("gone", 5)
            self.assertIn("old", await page.js("document.getElementById('gone-text').textContent"))

    async def measure(self, jitter, limit):
        command = [sys.executable, "-m", "server", "--fake"]
        game = await self.game(command, PYTHONPATH=os.pathsep.join([str(HERE / "echo_voice"), str(START.parent)]), ECHO_JITTER_MS=str(jitter))
        async with Browser() as browser:
            page = await self.open(browser, game, PATCH_AUDIO)
            await self.to_idle(page, game)
            number = game.ring(1)
            await page.state("ring")
            await page.tap("#answer")
            await page.state("call")
            await asyncio.sleep(16)
            delays = await page.js(DELAYS)
            hardware = await page.js("((window.__ctx.outputLatency || 0) + (window.__ctx.baseLatency || 0)) * 1000")
            stats = await page.js("window.__stats.filter((_, i) => i % 15 === 0)")
            await page.tap("#hangup")
            await self.hear(game, "result", id=number)
        if os.environ.get("VERBOSE"):
            print([[round(w * 1000), round(m * 1000), d] for w, m, d in stats], [round(d) for d in delays], file=sys.stderr)
        settled = delays[4:]
        print(f"\nmicrophone -> page -> server -> page -> speaker, {jitter} ms jitter: median {statistics.median(settled):.0f} ms, "
              f"max {max(settled):.0f} ms over {len(settled)} clicks (plus about {hardware:.0f} ms for this computer's sound output)", file=sys.stderr)
        self.assertGreater(len(settled), 8)
        self.assertLess(statistics.median(settled), limit)

    async def test_delay(self):
        await self.measure(0, 620)      # 250 ms of that is the reserve that keeps the voice smooth

    async def test_delay_with_a_stuttering_line(self):
        # a bad line, worse than normal Wi-Fi: every fifth packet is held up for as much as 60 ms, and all behind it
        await self.measure(60, 750)


if __name__ == "__main__":
    unittest.main()
