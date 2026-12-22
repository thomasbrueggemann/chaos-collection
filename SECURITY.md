# Security

## Reporting a problem

Please report security problems privately: on the repository page, open **Security** and choose **Report a vulnerability**.
Do not open a public issue for them. This is a hobby project, so answers may take a while, and only the newest
version on `main` gets fixes.

## What the game opens on your network

The phone feature starts a small web server on your computer, reachable from your local network:

- It runs only while the game does, and only after the PHONE screen started it.
- HTTPS with a certificate your computer makes itself. The browser warns about it; accept the warning only for the
  address in the code on your own screen.
- Every start creates a new secret address. Requests without it, for another host name or from another web page are refused.
- The game talks to the server over `127.0.0.1` with a second secret.
- What is said on a call is not written to disk or logged.

Use it on a network you trust. PHONE CALLS in Settings switches the feature off.

## What gets downloaded

Python packages (pinned with hashes in `phone/requirements-*.txt`), the voice models (fixed revisions and checksums in
`phone/engine/download.py`), and, when building, raylib and SDL2 (fixed commits in `CMakeLists.txt`).
