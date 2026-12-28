#!/bin/sh
# Every check: the theory and the quizzes, then the whole app in the simulator (base/: fm1-base).
set -e
cd "$(dirname "$0")/.."
mkdir -p /tmp/fifths
cc -std=c99 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -o /tmp/fifths/tt tests/test_theory.c app/theory.c app/quiz.c
/tmp/fifths/tt
base/tools/build.py app --host >/dev/null 2>&1
for t in basic play back; do app/build/host/fifths_host app/tests/$t.txt /tmp/fifths > /tmp/fifths/$t.log || { grep FAIL /tmp/fifths/$t.log; exit 1; }; tail -1 /tmp/fifths/$t.log; done
