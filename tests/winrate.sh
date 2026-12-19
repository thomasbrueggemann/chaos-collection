#!/bin/bash
# usage: winrate.sh <chaos-binary> <shift> <min_wins> <seeds> <extra args...>
# Runs the headless sim for seeds 11..(10+seeds) and fails if fewer than min_wins end in a win,
# or if any run trips an invariant (NaN, truck stuck, player out of the world, crash).
BIN="$1"; SHIFT="$2"; MIN="$3"; N="$4"; shift 4
wins=0
for ((i = 0; i < N; i++)); do
  seed=$((11 + i))
  out=$("$BIN" --headless --shift "$SHIFT" --seed "$seed" --seconds 1500 "$@" 2>&1)
  rc=$?
  if [ $rc -ne 0 ]; then echo "seed $seed shift $SHIFT: exit code $rc"; echo "$out" | tail -3; exit 1; fi
  if echo "$out" | grep -q '"outcome":"win"'; then wins=$((wins + 1)); fi
done
echo "shift $SHIFT: $wins/$N wins (need >= $MIN) args: $*"
[ "$wins" -ge "$MIN" ]
