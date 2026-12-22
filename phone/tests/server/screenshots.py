"""Pictures of every state of the phone page: python screenshots.py OUTPUT_DIRECTORY"""
import asyncio
import pathlib
import sys

from browser import Browser
from fake_game import Game

SIZES = [(390, 844), (360, 740)]


async def main(target):
    environment = {"CHAOS_PHONE_FAKE_DELAY": "60", "CHAOS_PHONE_FAKE_SETUP": "5"}
    for width, height in SIZES:
        game = await asyncio.to_thread(Game, ["--fake"], environment, False)
        wait = lambda *a, **k: asyncio.to_thread(game.wait, *a, **k)
        folder = pathlib.Path(target) / f"{width}x{height}"
        try:
            url = (await wait("qr"))["url"]
            async with Browser() as browser:
                page = await browser.page(width, height)
                shot = lambda name: page.shot(folder / f"{name}.png")
                await page.send("Page.navigate", url=url)
                await page.until("document.readyState === 'complete' && !!document.querySelector('#toys .toy')")
                await page.js("document.fonts.ready.then(() => 1)")
                await asyncio.sleep(0.4)
                await shot("01-start")
                for number, state in (("02", "asking"), ("03", "nomic")):
                    await page.js(f"document.body.dataset.state = '{state}'")
                    await asyncio.sleep(0.2)
                    await shot(f"{number}-{state}")
                await page.js("document.body.dataset.state = 'start'")
                await page.tap("#go")
                await page.state("setup")
                await asyncio.sleep(0.8)
                await shot("04-setup")
                await page.state("test", 20)
                await asyncio.sleep(0.6)
                await shot("05-test-ring")
                await page.tap("#test-ok")
                await page.state("idle")
                await asyncio.sleep(0.3)
                await shot("06-idle")
                await page.tap("#toys .toy:nth-child(5)")
                await asyncio.sleep(0.35)
                await shot("07-idle-toy")
                await asyncio.sleep(2.5)
                game.send(t="play", mode="street", energy=2, wait=False)
                await page.state("street")
                await asyncio.sleep(0.5)
                await shot("07-street")
                game.send(t="play", mode="mini", game=1, name="TRASH DASH", rule="First kart to the finish line wins!", button="USE SURPRISE", phase="play", place=2, score=-1, item="banana")
                await page.state("mini")
                await asyncio.sleep(1.2)
                await shot("07-mini")
                game.send(t="play", mode="off")
                await page.state("idle")
                for which, name in enumerate(("neighbour", "gary", "raccoon")):
                    game.ring(which)
                    await page.state("ring")
                    await asyncio.sleep(0.7)
                    await shot(f"08-ring-{name}")
                    await page.tap("#answer")
                    await page.state("call")
                    await asyncio.sleep(2.2)
                    await shot(f"09-call-{name}")
                    await asyncio.sleep(0.8)
                    await shot(f"09-listen-{name}")      # the character waits: "Talk! I am listening"
                    await page.tap(".option:nth-child(2)")
                    await asyncio.sleep(0.4)
                    await shot(f"10-picked-{name}")
                    await wait("result")
                    await asyncio.sleep(0.5)
                    if which == 0:
                        await shot("11-ended")
                        text = {"en": "Two ducks pulled him out. He now lives with the ducks."}
                        game.send(t="outcome", id=game.number, text=text)
                        await asyncio.sleep(0.9)
                        await shot("12-outcome")
                        await page.tap("#ended-ok")
                game.ring(0, ring_seconds=1)
                await wait("missed")
                await asyncio.sleep(0.6)
                await shot("13-missed")
                await page.js("document.getElementById('lost').hidden = false; document.body.dataset.state = 'idle'")
                await asyncio.sleep(0.2)
                await shot("14-reconnecting")
                await page.js("document.getElementById('lost').hidden = true; document.body.dataset.state = 'trouble'")
                await shot("15-trouble")
                second = await browser.page(width, height)
                await second.send("Page.navigate", url=url)
                await second.state("gone")
                await asyncio.sleep(0.4)
                await second.shot(folder / "16-busy.png")
                game.send(t="quit")
                await page.state("gone")
                await asyncio.sleep(0.3)
                await shot("17-game-closed")
                if page.errors:
                    print("browser errors:", page.errors)
        finally:
            game.close()
        print(folder)


asyncio.run(main(sys.argv[1]))
