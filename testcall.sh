#!/bin/bash
# Test calls to your real phone without the game. Options: --here (no phone needed), --who NAME, --list, --fake
cd "$(dirname "$0")" && exec python3 -u phone/testcall.py "$@"
