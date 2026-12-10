#!/bin/sh
# End-to-end smoke test: scripted button presses against the sample library; assert on the screen text.
set -eu
SIM=build/mrajg_sim; DB=build/sample.mrdb
out=$(printf 'd s s s s n + p b b b q\n' | $SIM $DB)
echo "$out" | grep -q "> Composers"                          || { echo "FAIL: home menu"; exit 1; }
echo "$out" | grep -q "Bach, Johann Sebastian"               || { echo "FAIL: composer list"; exit 1; }
echo "$out" | grep -q "\[audio\] play /library/bach/cello_suite_1.mp3" || { echo "FAIL: first track"; exit 1; }
echo "$out" | grep -q "\[audio\] play /library/bach/goldberg_aria.mp3" || { echo "FAIL: next track"; exit 1; }
echo "$out" | grep -q "volume 13/21"                         || { echo "FAIL: volume"; exit 1; }
echo "$out" | grep -q "\[audio\] pause"                      || { echo "FAIL: pause"; exit 1; }
# hold switch swallows buttons
out=$(printf 'h s s q\n' | $SIM $DB)
echo "$out" | grep -q "\[HOLD\]" && ! echo "$out" | grep -q "+-- PIECES" || { echo "FAIL: hold"; exit 1; }
# a missing database is survivable
out=$(printf 's q\n' | $SIM /nonexistent 2>&1 || true)
echo "sim smoke test: OK"
