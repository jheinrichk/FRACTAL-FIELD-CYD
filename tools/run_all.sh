#!/bin/bash
# runs every simulator test group: tools/run_all.sh [asan]
cd "$(dirname "$0")/.."
if [ "$1" = "asan" ]; then export FFSIM_EXE=sim/ffsim_asan ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 UBSAN_OPTIONS=print_stacktrace=1; fi
L=/tmp/ffrun; mkdir -p $L
a() { for t in tour test_canvas test_engine test_misc test_clock2; do python3 tools/$t.py > $L/$t.log 2>&1; echo "exit $?" >> $L/$t.log; done; }
b() { for t in test_store test_rf_clock test_pad_game; do python3 tools/$t.py > $L/$t.log 2>&1; echo "exit $?" >> $L/$t.log; done; }
a & b & wait
for f in $L/*.log; do tail -n 2 $f | tr '\n' ' '; echo; done
grep -l "ERROR\|runtime error\|STOPPED\|Traceback" $L/*.log && echo "FAULTS FOUND" || echo "no sanitizer report, no stopped run"
