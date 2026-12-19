"""One picture with every character the game knows: python cast.py OUTPUT.png"""
import asyncio
import json
import pathlib
import sys

from browser import Browser
from fake_game import Game

IDS = list(json.loads((pathlib.Path(__file__).resolve().parents[2] / "personas/characters.json").read_text())["characters"])


async def main(target):
    game = await asyncio.to_thread(Game, ["--fake"])
    try:
        url = game.wait("qr")["url"]
        async with Browser() as browser:
            page = await browser.page(1200, 860)
            await page.send("Page.navigate", url=url)
            await page.until("document.querySelector('#toys .toy')")
            await page.js("""import('./faces.js').then(({ draw }) => {
                document.body.innerHTML = '<div></div>';   // inline styles are forbidden on this page
                document.body.firstChild.style.cssText = 'position:fixed;inset:0;display:grid;grid-template-columns:repeat(6,1fr);gap:8px;background:#9fd6ea;text-align:center';
                for (const id of %s) { const d = document.createElement('div'), n = document.createElement('p'), f = document.createElement('div');
                  f.style.height = '240px'; n.textContent = id; f.className = 'portrait'; d.append(f, n); document.body.firstChild.append(d); draw(f, id)(0); }
            })""" % json.dumps(IDS))
            await asyncio.sleep(0.3)
            await page.shot(target)
    finally:
        game.close()


asyncio.run(main(sys.argv[1]))
