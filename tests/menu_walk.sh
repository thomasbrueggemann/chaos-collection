#!/bin/zsh
# menu_walk.sh CHAOS OUTDIR [walk...] : plays the scripts in tests/menus in hidden windows, each with fresh settings of its own.
# Needs the graphics card, so it is not part of ctest. GPU_LOCK=dir waits for and holds that lock during each walk.
here=${0:A:h}; bin=$1; out=$2; shift 2; walks=($@); [[ $#walks == 0 ]] && walks=($here/menus/*.txt(:t:r)); bad=0
for w in $walks; do
  o=$out/$w; rm -rf $o; mkdir -p $o/config
  [[ -n $GPU_LOCK ]] && { until mkdir $GPU_LOCK 2>/dev/null; do sleep 3; done; echo "menu_walk $$" > $GPU_LOCK/who; }
  $bin --keys $here/menus/$w.txt --out $o --config-dir $o/config --width 1280 --height 720 --seed 7 --phone-fake > $o/log.txt 2>&1; r=$?
  [[ -n $GPU_LOCK ]] && { rm -f $GPU_LOCK/who; rmdir $GPU_LOCK; }
  (( r )) && { bad=1; echo "FAIL $w"; grep FAIL $o/log.txt; } || echo "ok   $w"
done
exit $bad
