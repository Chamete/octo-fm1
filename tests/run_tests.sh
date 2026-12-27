#!/bin/sh
# Every script in the simulator, the sounds, the projects in the flash, and another firmware's data in it.
cd "$(dirname "$0")/.." || exit 1
[ -n "$PYTHON" ] || { [ -x base/.venv/bin/python ] && PYTHON=base/.venv/bin/python || PYTHON=python3; }
export PYTHON
NP=$PYTHON; "$NP" -c 'import numpy' 2>/dev/null || NP=python3        # check_wavs needs numpy
sh app/tests/run.sh || exit 1
bad=0
for t in check_wavs projects_check room_check; do
  "$NP" app/tests/$t.py > app/build/$t.log 2>&1 || bad=1
  echo "$t: $(grep -c '^ok' app/build/$t.log) ok"; grep -v '^ok' app/build/$t.log
done
exit $bad
