#!/bin/sh
# Builds the simulator, runs every script side by side, and puts the screens on one sheet.
cd "$(dirname "$0")/../.." || exit 1
: "${PYTHON:=python3}"
mkdir -p app/build
"$PYTHON" base/tools/build.py app --host > app/build/host.log 2>&1 || { tail -20 app/build/host.log; exit 1; }
grep -E 'app/[a-z]+\.[ch].*(warning|error)' app/build/host.log
"$PYTHON" app/tests/mkpresets.py; rm -f app/build/presets/*.wav app/build/audio/*.wav app/build/step/*.png app/build/controls/*.png app/build/beat/*.png app/build/fx/* app/build/clips/* app/build/song/* app/build/lock/* app/build/long/* app/build/mod/* app/build/key/* app/build/arp/*
"$PYTHON" app/tests/labels.py || exit 1
for t in app/tests/*.txt; do n=$(basename "$t" .txt); mkdir -p "app/build/$n"
  ( perl -e 'alarm 60; exec @ARGV' app/build/host/octo_host "$t" "app/build/$n" > "app/build/$n/log.txt" 2>&1; echo $? > "app/build/$n/rc" ) & done; wait
bad=0
for t in app/tests/*.txt; do n=$(basename "$t" .txt); rc=$(cat "app/build/$n/rc"); echo "$n: exit $rc, $(grep -c '^ *ok' "app/build/$n/log.txt") ok"; grep FAIL "app/build/$n/log.txt"; [ "$rc" = 0 ] || bad=1; done
exit $bad
