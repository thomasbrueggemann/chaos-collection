# Phone server and page: how to run it, what can't work

    phone/start.sh [--fake] [--port 8765] [--host IP]
    python3 phone/tests/server/fake_game.py --fake        a pretend game in the terminal, with QR code

Tests (in `phone/tests/server`, with `~/Library/Application Support/ChaosCollection/phone/venv/bin/python`):
`-m unittest test_server test_browser`, and `node worklet_test.mjs`. Pictures: `screenshots.py DIR`, `cast.py FILE`.

Everything is in English, whatever language the phone uses (docs/PHONE.md, last section).

## First connection
- The phone and the computer must be on the same network. Guest Wi-Fi often keeps devices apart: nothing can be done about that here.
- **Certificate warning**, once per phone and address. iPhone: *Show Details > visit this website > Visit Website*.
  Android: *Advanced > Proceed*. It returns when the computer gets another address, because the certificate names the address.
- **macOS firewall**: if it is on, macOS may ask whether "python3.12" may accept incoming connections. Say *Allow*; after *Deny* the
  phone just keeps loading (System Settings > Network > Firewall > Options puts it right). The server never changes this setting.
  Listening doesn't need the "Local Network" permission.
- With a VPN the QR code still shows the Wi-Fi address. A VPN that blocks local traffic blocks the phone too. `CHAOS_PHONE_HOST` or
  `--host` overrides the address.

## What a web page can't do
- **Ring while the phone is locked or the browser is in the background.** iOS freezes the page at once, Android after a while. The page
  keeps the screen on (wake lock) and tells the player to leave it open. A call that can't ring counts as missed.
- Keep the screen on in low-power mode, or on iOS before 16.4.
- Use the ear speaker or switch the screen off at the ear. It always plays on the loudspeaker.
- Vibrate on an iPhone.
- The ringtone is a media element because that plays in spite of the iPhone's silent switch. The volume buttons still count:
  hence the test ring.

## Certificates and WebSockets
Some Safari versions don't extend an accepted certificate to WebSockets. If the socket is refused twice while ordinary requests work,
the page switches to plain requests (`GET down`, `POST up`) with the same messages. Nothing to configure.

## Processes
The server quits when the control connection closes, its parent process disappears, or no game connects for 30 s.
If it is killed hard during the package installation, uv finishes that one step and exits by itself.
