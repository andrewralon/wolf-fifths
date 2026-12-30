# Wolf Fifths: a music theory trainer for the M-VAVE FM-1

Wolf Fifths is custom firmware that turns the [M-VAVE FM-1](https://www.m-vave.com/product?id=fm-1) pocket synth into a music theory trainer.
It teaches and quizzes chords and the notes in them, scales and modes, intervals, key signatures, chords in keys and
the circle of fifths, on the screen, on the keys and by ear.

[Try it in the browser](https://andrewralon.github.io/wolf-fifths/), without an FM-1: the firmware in a simulated
FM-1, or the web app, which has the same modes laid out for a phone or a computer.

It replaces the synth firmware while it is installed. You can put the original back at any time.

**Status: test build 10.** Builds 1 and 5 to 9 have been run on an FM-1. Builds 2, 3, 4 and 10 have only been checked in
the simulator.

## Modes

In the order of the help pages on the FM-1:

| Button | Mode | What it does |
| --- | --- | --- |
| HOME | Explore | K1 root, K2 (or SEL) chord or scale, K3 (or SELECT) shape, K4 inversion, PLAY to hear it |
| GLO | Circle | K1 (or SELECT) turns the circle of fifths, K2 (or SEL) picks a chord of the key, PLAY to hear it |
| SEQ, ARP | Quiz & Ear | SEQ: play the answer on the keys, or choose one of four. ARP: choose one of four by ear |
| FX | Identify | Hold notes, or send them over MIDI, and it names them. PLAY to hear them, REC to clear |
| ENV | Progress | Accuracy by topic, streak, what to review. Hold REC two seconds to start over |
| EDIT | Settings | SELECT a row, K1 (or SEL) changes it, SAVE keeps it |

LFO opens the help page of the mode you are in. A knob turns to the other pages, and any button closes it.

In Quiz & Ear the buttons change, and HOME comes first to reach the other modes:

| Control | What it does |
| --- | --- |
| FX, SEL, ENV, LFO | Answer 1, 2, 3, 4 |
| K1 or SELECT | Choose an answer without sending it |
| K2 | History: the last questions answered, with their answers |
| K3 or ALGORITHM | Topic |
| K4 | Level 1-3 |
| EDIT | Enter; then the next question |
| PLAY | Hear it again |
| HOME | Explore, and from there the other modes |
| REC | Show the answer: only on questions played on the keys, after a wrong note |
| GLO | Help |

Everywhere: PRESET changes the sound (electric piano, organ, pad, pluck, strings, brass, flute, piano, music box,
vibraphone, clarinet), OCT- and OCT+ move the keys, MASTER is the volume. Scales are played upwards and home to the
octave. MELODIC MINOR is its rising form, and BLUES is the minor blues scale. Questions you miss come back sooner. Quiz progress saves itself.

## Build

You need Linux on x86-64, or an Apple silicon Mac with Docker or Podman running.

    git clone --recursive https://github.com/andrewralon/wolf-fifths
    cd wolf-fifths
    base/tools/setup_toolchain.sh          # once: fetches the pinned compiler and tools into base/.toolchain
    base/tools/build.py platforms/fm1          # the file you install: platforms/fm1/build/wolf-fifths.fwsc
    base/tools/build.py platforms/fm1 --web    # the same firmware in a browser: platforms/fm1/build/emu/

To try the browser version, run `python3 -m http.server 8000` in `platforms/fm1/build/emu`, open
<http://localhost:8000> and press **Switch on**.

## Install

Download the `.fwsc` file of the newest build from
[Releases](https://github.com/andrewralon/wolf-fifths/releases), or build it yourself.

Then use [M-Flasher](https://github.com/tidelands/m-flasher): connect the FM-1 with a USB data cable, choose **Install
firmware (.fwsc)** and pick the file. It saves a backup of the whole flash before its first write. Installing
[m-bootloader](https://github.com/tidelands/m-bootloader) first is a good idea: a firmware that doesn't start can then
be replaced by holding REC while you switch the FM-1 on.

To go back, use M-Flasher's **Restore a backup**, or install M-VAVE's own `.fwsc`.

Custom firmware is at your own risk. This project isn't made or supported by M-VAVE.

## Test

    tests/run.sh

It checks the theory engine (spelling, chords, scales, thousands of generated questions), the tuning and level of
every sound, and then runs the whole firmware in the simulator with the scripts in `platforms/fm1/tests/`. It needs a C
compiler.

## What is where

| Path | What |
| --- | --- |
| `src/core/theory.c` | Notes, chords, scales, keys, naming a chord from its notes |
| `src/core/quiz.c` | Making questions, checking answers, what to review |
| `src/core/flow.c` | The course of a quiz: score, history, when to move on |
| `src/synth/synth.c` | The sounds |
| `platforms/web/` | The web app: `core.c` around the same C, and its page in TypeScript |
| `platforms/fm1/app.c` | Modes, controls, screen, saving |
| `platforms/fm1/fm1.toml` | Build settings |
| `platforms/fm1/tests/` | Scripts for the simulator |
| `tests/` | Tests of the theory, the quizzes and the sounds |
| `tools/build_site.sh` | Puts the website together |
| `base/` | [fm1-base](https://github.com/tidelands/fm1-base), as a submodule |

[CHANGELOG.md](CHANGELOG.md) lists what each build changed; each is tagged `build-1` to `build-9`.
[docs/FM-1_CFW.md](docs/FM-1_CFW.md) explains how to make your own FM-1 firmware.

At the tags up to `build-7`, `base` isn't a submodule yet: the tag only names fm1-base's commit, in `BASE_COMMIT`. To
build an old one, use a separate folder:

    git clone --branch build-3 https://github.com/andrewralon/wolf-fifths build-3
    cd build-3
    git clone https://github.com/tidelands/fm1-base base
    git -C base checkout "$(cat BASE_COMMIT)"
    git -C base submodule update --init --recursive
    base/tools/setup_toolchain.sh
    base/tools/build.py app

## License and credits

The sources are under the [Mozilla Public License 2.0](LICENSE).

Wolf Fifths stands on [fm1-base](https://github.com/tidelands/fm1-base) by Charles Vestal and its contributors, and on
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita, both MPL-2.0. The built firmware also carries
JieLi's AC79 SDK start-up files (Apache-2.0). fm1-base's
[LICENSING.md](https://github.com/tidelands/fm1-base/blob/main/LICENSING.md) and
[CREDITS.md](https://github.com/tidelands/fm1-base/blob/main/CREDITS.md) list every part.
