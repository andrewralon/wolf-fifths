# FIFTHS: a music theory trainer for the M-VAVE FM-1

Test build 2. It replaces the synth firmware while it is installed.

| Button | Mode | What it does |
| --- | --- | --- |
| HOME | Explore | K1 root, K2 chord or scale, K3 (or SELECT) shape, K4 inversion, PLAY to hear it |
| GLO | Circle | K1 (or SELECT) turns the circle of fifths, K2 picks a chord of the key, PLAY to hear it |
| SEQ | Quiz | Play the answer on the keys, or choose with SELECT and SEL. REC shows the answer. K1 back returns to earlier questions, K1 on goes forward and then to the next topic. ALGORITHM topic, K2 level |
| ARP | Ear | The same by ear. PLAY to hear it again |
| FX | Identify | Hold notes, or send them over MIDI, and it names them |
| ENV | Progress | Accuracy by topic, streak, what to review. Hold REC two seconds to start over |
| EDIT | Settings | SELECT a row, K1 changes it, SAVE keeps it |

Everywhere: PRESET changes the sound, OCT- and OCT+ move the keys, MASTER is the volume.
Scales are played upwards and home to the octave. Quiz progress saves itself.

## Build and test

`base` is a clone of https://github.com/tidelands/fm1-base (with its submodule), its tools set up as its README says.

    base/tools/build.py app          # app/build/fifths.fwsc
    tests/run.sh                     # the theory checks, then the app in the simulator

Sources are MPL-2.0. fm1-base and felucca-bsp are MPL-2.0; see their LICENSING.md and CREDITS.md.
