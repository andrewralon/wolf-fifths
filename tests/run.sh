#!/bin/sh
# Every check: the theory and the quizzes, then the whole app in the simulator (base/: fm1-base).
set -e
cd "$(dirname "$0")/.."
mkdir -p /tmp/fifths
cc -std=c99 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -o /tmp/fifths/tt tests/test_theory.c app/theory.c app/quiz.c
/tmp/fifths/tt
base/tools/build.py app --host >/dev/null 2>&1
app/build/host/fifths_host app/tests/basic.txt /tmp/fifths | tail -1
app/build/host/fifths_host app/tests/play.txt /tmp/fifths | tail -1
