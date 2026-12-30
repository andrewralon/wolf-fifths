# FIFTHS: a music theory trainer for the M-VAVE FM-1

Test build 7. It replaces the synth firmware while it is installed.

| Button | Mode | What it does |
| --- | --- | --- |
| HOME | Explore | K1 root, K2 chord or scale, K3 (or SELECT) shape, K4 inversion, PLAY to hear it |
| GLO | Circle | K1 (or SELECT) turns the circle of fifths, K2 picks a chord of the key, PLAY to hear it |
| SEQ | Quiz | Play the answer on the keys, or choose one of four |
| ARP | Ear | Choose one of four by ear |
| FX | Identify | Hold notes, or send them over MIDI, and it names them |
| ENV | Progress | Accuracy by topic, streak, what to review. Hold REC two seconds to start over |
| EDIT | Settings | SELECT a row, K1 changes it, SAVE keeps it |
| LFO | Help | What the controls do in this mode. A knob turns to the other modes, any button closes it |

In Quiz and Ear the controls change, and HOME comes first to reach the other modes:

| Control | What it does |
| --- | --- |
| FX, SEL, ENV, LFO | Answer 1, 2, 3, 4 |
| K1 or SELECT | Choose an answer without sending it |
| EDIT | Enter; then the next question |
| K2 | History: the last questions answered, with their answers |
| K3 or ALGORITHM | Topic |
| K4 | Level 1-3 |
| PLAY | Hear it again |
| REC | Show the answer: only on questions played on the keys, after a wrong note |
| GLO | Help |

Everywhere: PRESET changes the sound (electric piano, organ, pad, pluck, strings, brass, flute, piano, music box, vibraphone, clarinet), OCT- and OCT+ move the keys, MASTER is the volume.
Scales are played upwards and home to the octave. Quiz progress saves itself.

## Build and test

`base` is a clone of https://github.com/tidelands/fm1-base (with its submodule), its tools set up as its README says.

    base/tools/build.py app          # app/build/fifths.fwsc
    tests/run.sh                     # the theory checks, then the app in the simulator

Sources are MPL-2.0. fm1-base and felucca-bsp are MPL-2.0; see their LICENSING.md and CREDITS.md.
