#!/bin/bash
# Starts the phone server. Usage: phone/start.sh [--fake] [--port 8765] [--host IP]
#
# stdout: only "CONTROL <port> <secret>" (first line). Everything else goes to stderr.
# Exit codes: 0 normal, 3 python/dependency setup failed (usually: no internet on the first run),
#             4 no free port, 5 less than the disk reserve left.
# Everything is installed in ~/Library/Application Support/ChaosCollection/phone/ and nowhere else.
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DATA="${CHAOS_PHONE_DATA:-$HOME/Library/Application Support/ChaosCollection/phone}"
VENV="$DATA/venv"
PY="$VENV/bin/python"
REQ="$HERE/requirements-server.txt"
export CHAOS_PHONE_DATA="$DATA"
export CHAOS_PHONE_PARENT="$PPID"          # the server quits when this process goes away
export PYTHONPATH="$HERE"
export PYTHONPYCACHEPREFIX="$DATA/pycache"
export PYTHONUNBUFFERED=1

log() { echo "[phone] $*" >&2; }
parent_alive() { kill -0 "$CHAOS_PHONE_PARENT" 2>/dev/null; }

CHILD=""
trap 'if [ -n "$CHILD" ]; then kill "$CHILD" 2>/dev/null; fi; exit 143' TERM INT HUP
run() { "$@" >&2 & CHILD=$!; wait "$CHILD"; local rc=$?; CHILD=""; return $rc; }

find_uv() {
  local c
  for c in "$(command -v uv 2>/dev/null)" "$HOME/.local/bin/uv" /opt/homebrew/bin/uv /usr/local/bin/uv \
           /Library/Frameworks/Python.framework/Versions/*/bin/uv; do
    if [ -n "$c" ] && [ -x "$c" ]; then echo "$c"; return 0; fi
  done
  return 1
}

mkdir -p "$DATA" || { log "cannot create $DATA"; exit 3; }
chmod 700 "$DATA"
UV="$(find_uv || true)"
export CHAOS_PHONE_UV="$UV"
STAMP="$VENV/.chaos-server-$(shasum -a 256 "$REQ" | cut -c1-16)"

if [ ! -f "$STAMP" ] || ! "$PY" -c '' 2>/dev/null; then
  FREE_GB=$(df -g "$DATA" | awk 'NR==2 {print $4}')
  if [ "${FREE_GB:-99}" -lt 5 ]; then log "only ${FREE_GB} GB free on disk, at least 5 are kept free"; exit 5; fi
  if ! "$PY" -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; then
    log "creating the private Python environment"
    if [ -n "$UV" ]; then
      run "$UV" venv --quiet --allow-existing --python 3.12 --no-python-downloads "$VENV" 2>/dev/null ||
        UV_PYTHON_INSTALL_DIR="$DATA/python" run "$UV" venv --quiet --allow-existing --python 3.12 "$VENV" || exit 3
    else
      PY3=""
      for c in python3.12 python3.13 python3.11 python3 /opt/homebrew/bin/python3 /usr/local/bin/python3; do
        if command -v "$c" >/dev/null && "$c" -c 'import sys; sys.exit(sys.version_info < (3, 10))' 2>/dev/null; then PY3="$c"; break; fi
      done
      if [ -z "$PY3" ]; then log "no uv and no Python 3.10 or newer found"; exit 3; fi
      run "$PY3" -m venv "$VENV" || exit 3
    fi
  fi
  parent_alive || exit 0
  log "installing the server packages"
  if [ -n "$UV" ]; then
    run "$UV" pip install --quiet --python "$PY" --require-hashes -r "$REQ" || exit 3
  else
    run "$PY" -m pip install --quiet --disable-pip-version-check --require-hashes -r "$REQ" || exit 3
  fi
  rm -f "$VENV"/.chaos-server-*
  touch "$STAMP"
fi
parent_alive || exit 0
trap - TERM INT HUP
exec "$PY" -m server "$@"
