#!/bin/sh
# Every check: the theory and the quizzes, then the whole app in the simulator (base/: fm1-base).
set -e
cd "$(dirname "$0")/.."
mkdir -p /tmp/wolf-fifths
cc -std=c99 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -o /tmp/wolf-fifths/tt tests/test_theory.c src/core/theory.c src/core/quiz.c
/tmp/wolf-fifths/tt
cc -std=gnu99 -O2 -Wall -Wextra -Wno-unused-function -Ibase/include -o /tmp/wolf-fifths/ts tests/test_synth.c -lm
/tmp/wolf-fifths/ts > /tmp/wolf-fifths/synth.log || { cat /tmp/wolf-fifths/synth.log; exit 1; }
tail -1 /tmp/wolf-fifths/synth.log
base/tools/build.py platforms/fm1 --host >/dev/null 2>&1
for t in basic play back sounds; do platforms/fm1/build/host/wolf-fifths_host platforms/fm1/tests/$t.txt /tmp/wolf-fifths > /tmp/wolf-fifths/$t.log || { grep FAIL /tmp/wolf-fifths/$t.log; exit 1; }; tail -1 /tmp/wolf-fifths/$t.log; done
