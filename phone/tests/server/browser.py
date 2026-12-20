"""Drives a headless Chrome with a fake microphone and a throw-away profile. Needs only aiohttp (it is in the venv)."""
import asyncio
import base64
import itertools
import json
import os
import pathlib
import shutil
import tempfile

import aiohttp

CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")


class Page:
    def __init__(self, socket):
        self.socket, self.numbers, self.waiting = socket, itertools.count(1), {}
        self.errors = []
        self.reader = asyncio.create_task(self._read())

    async def _read(self):
        async for message in self.socket:
            data = json.loads(message.data)
            if data.get("id") in self.waiting:
                self.waiting.pop(data["id"]).set_result(data)
            elif data.get("method") == "Runtime.exceptionThrown":
                detail = data["params"]["exceptionDetails"]
                self.errors.append(detail.get("exception", {}).get("description") or detail["text"])
            elif data.get("method") == "Log.entryAdded" and data["params"]["entry"]["level"] == "error":
                self.errors.append(data["params"]["entry"]["text"])

    async def send(self, method, **params):
        number = next(self.numbers)
        self.waiting[number] = asyncio.get_running_loop().create_future()
        await self.socket.send_json({"id": number, "method": method, "params": params})
        answer = await asyncio.wait_for(self.waiting[number], 20)
        if "error" in answer:
            raise RuntimeError(f"{method}: {answer['error']}")
        return answer["result"]

    async def js(self, code):
        result = await self.send("Runtime.evaluate", expression=code, awaitPromise=True, returnByValue=True, userGesture=True)
        if "exceptionDetails" in result:
            raise RuntimeError(result["exceptionDetails"].get("exception", {}).get("description"))
        return result["result"].get("value")

    async def until(self, code, seconds=10):
        for _ in range(int(seconds * 20)):
            if await self.js(f"!!({code})"):
                return
            await asyncio.sleep(0.05)
        raise TimeoutError(f"never true: {code}; state {await self.js('document.body.dataset.state')}; errors {self.errors}")

    async def state(self, name, seconds=10):
        await self.until(f"document.body.dataset.state === '{name}'", seconds)

    async def tap(self, selector):
        x, y = await self.js(f"""(() => {{ const r = document.querySelector({json.dumps(selector)}).getBoundingClientRect();
            return [r.x + r.width / 2, r.y + r.height / 2]; }})()""")
        for kind in ("mousePressed", "mouseReleased"):
            await self.send("Input.dispatchMouseEvent", type=kind, x=x, y=y, button="left", clickCount=1)

    async def size(self, width, height):
        await self.send("Emulation.setDeviceMetricsOverride", width=width, height=height, deviceScaleFactor=2, mobile=True)

    async def shot(self, path):
        data = await self.send("Page.captureScreenshot", format="png")
        pathlib.Path(path).parent.mkdir(parents=True, exist_ok=True)
        pathlib.Path(path).write_bytes(base64.b64decode(data["data"]))


class Browser:
    def __init__(self, *flags, accept_certificate=True, allow_mic=True, sound=None, film=None):
        self.flags = list(flags)
        if accept_certificate:
            self.flags.append("--ignore-certificate-errors")
        if allow_mic:
            self.flags.append("--use-fake-ui-for-media-stream")
        if sound:
            self.flags.append(f"--use-file-for-fake-audio-capture={sound}")
        if film:
            self.flags.append(f"--use-file-for-fake-video-capture={film}")

    async def __aenter__(self):
        self.profile = tempfile.mkdtemp(prefix="chaos-phone-chrome-")
        self.process = await asyncio.create_subprocess_exec(
            CHROME, "--headless=new", f"--user-data-dir={self.profile}", "--remote-debugging-port=0", "--no-first-run",
            "--no-default-browser-check", "--mute-audio", "--use-fake-device-for-media-stream", "--disable-sync",
            "--disable-background-networking", "--disable-component-update", "--lang=en", *self.flags, "about:blank",
            stdout=asyncio.subprocess.DEVNULL, stderr=asyncio.subprocess.DEVNULL)
        port_file = pathlib.Path(self.profile) / "DevToolsActivePort"
        for _ in range(200):
            if port_file.exists() and port_file.read_text().strip():
                break
            await asyncio.sleep(0.05)
        self.port = port_file.read_text().split()[0]
        self.http = aiohttp.ClientSession()
        return self

    async def page(self, width=390, height=844):
        async with self.http.put(f"http://127.0.0.1:{self.port}/json/new?about:blank") as answer:
            target = await answer.json()
        page = Page(await self.http.ws_connect(target["webSocketDebuggerUrl"], max_msg_size=0))
        for domain in ("Page", "Runtime", "Log"):
            await page.send(domain + ".enable")
        await page.size(width, height)
        return page

    async def __aexit__(self, *_):
        await self.http.close()
        self.process.terminate()
        try:
            await asyncio.wait_for(self.process.wait(), 5)
        except asyncio.TimeoutError:
            self.process.kill()
        await asyncio.sleep(0.2)
        shutil.rmtree(self.profile, ignore_errors=True)
