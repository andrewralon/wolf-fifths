#!/bin/sh
# Every check: that nothing is written twice, the theory, the quizzes and their course, then the whole app in the simulator (base/: fm1-base).
set -e
cd "$(dirname "$0")/.."
mkdir -p /tmp/wolf-fifths
python3 tests/one_source.py
cc -std=c99 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -o /tmp/wolf-fifths/tt tests/test_theory.c src/core/theory.c src/core/study.c src/core/quiz.c src/core/learn.c
/tmp/wolf-fifths/tt
cc -std=c99 -O1 -g -Wall -Wextra -Wno-misleading-indentation -fsanitize=address,undefined -o /tmp/wolf-fifths/tf tests/test_flow.c src/core/flow.c src/core/common.c src/core/quiz.c src/core/study.c src/core/theory.c
/tmp/wolf-fifths/tf
cc -std=gnu99 -O2 -Wall -Wextra -Wno-unused-function -Ibase/include -o /tmp/wolf-fifths/ts tests/test_synth.c -lm
/tmp/wolf-fifths/ts > /tmp/wolf-fifths/synth.log || { cat /tmp/wolf-fifths/synth.log; exit 1; }
tail -1 /tmp/wolf-fifths/synth.log
base/tools/build.py platforms/fm1 --host >/dev/null 2>&1
for t in basic play back sounds learn key win old steps circle lights sets; do platforms/fm1/build/host/wolf-fifths_host platforms/fm1/tests/$t.txt /tmp/wolf-fifths > /tmp/wolf-fifths/$t.log || { grep FAIL /tmp/wolf-fifths/$t.log; exit 1; }; tail -1 /tmp/wolf-fifths/$t.log; done
