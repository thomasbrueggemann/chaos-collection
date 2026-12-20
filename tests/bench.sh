#!/bin/zsh
# bench.sh CHAOS [SIZE...] : measures every picture of the normal game and of its worst moments (two players, split screen, hidden window).
# SIZE: 1080 (1920x1080) or 4k (3840x2160, how a 4K TV gets it). ONLY=name picks scenes, SECONDS_EACH the length. About a minute per size.
bin=$1; shift; sizes=($@); [[ $#sizes == 0 ]] && sizes=(1080 4k); n=${SECONDS_EACH:-25}
go() { local name=$1; shift; [[ -n $ONLY && $name != ${~ONLY} ]] && return; pgrep -f stage2/build/chaos >/dev/null && { echo "the game is being played: $name left out"; return; }; echo "== $name"; env $vars $bin --bench $n --seed 11 --width 1920 --height 1080 $hi $@; }
for s in $sizes; do
  hi=(); [[ $s == 4k ]] && hi=(--hidpi)
  vars=(A=1); go morning --scene shift --shift 1; go autumn --scene shift --shift 2; go night --scene shift --shift 3
  go fire --scene fire --shift 1; go fire-night --scene fire --shift 3; go boom --scene explosion --shift 3
  vars=(CC_LIFT=99); go house --scene lift --shift 1
  vars=(CC_SIT=12 CC_PLAYCAM=1); go police --scene phonefx --shift 1; vars=(CC_SIT=13 CC_PLAYCAM=1); go penguins --scene phonefx --shift 3
done
