# Wolf Fifths: a music theory trainer for the M-VAVE FM-1

Wolf Fifths is custom firmware that turns the [M-VAVE FM-1](https://www.m-vave.com/product?id=fm-1) pocket synth into a music theory trainer.
It teaches and quizzes chords and the notes in them, scales and modes, intervals, key signatures, chords in keys and
the circle of fifths, on the screen, on the keys and by ear.

**[Open it in the browser](https://andrewralon.github.io/wolf-fifths/)**, without an FM-1: the web app, laid out for a phone
or a computer, or the firmware in a simulated FM-1. Both have the same modes, questions and sounds.

<p>
<img src="platforms/fm1/site/pictures/fm1-learn.png" width="240" height="240" alt="Learn: the notes of C Dorian">
<img src="platforms/fm1/site/pictures/fm1-circle.png" width="240" height="240" alt="Circle: A minor and its chords">
<img src="platforms/fm1/site/pictures/fm1-won.png" width="240" height="240" alt="Quiz: a finished set">
</p>

**[Install it from The Firmware Hub](https://thefirmwarehub.com/firmware/wolffifths/)** on an FM-1. Read [Install](#install)
first.

It replaces the synth firmware while it is installed. You can put the original back at any time.

**Version 1.0.0.** It is test build 13, which has been run on an FM-1, with a new version number.

## Modes

HOME opens the menu: turn SELECT, and EDIT opens the mode. HOME again goes back to where you were.

| Mode | What it does |
| --- | --- |
| Explore | Any chord or scale, its notes on the keys, and how it sounds |
| Learn | A lesson for each scale: what it is, its notes, a tune, how to remember it, and four questions |
| Circle | The circle of fifths, major and minor, with the chords of each key |
| Quiz | Play the answer on the keys, or choose one of four |
| Ear | Name the interval, chord or scale you hear |
| Identify | Hold notes, or send them over MIDI, and it names them |
| Progress | Accuracy by topic, streak, what to review |
| Settings | Level, sound, quiz keys, hints, topics |

**The key** is the same in every mode, major or minor, and is shown at the top right. Quiz questions are in random keys, or
stay in yours: Settings, QUIZ KEYS. In a minor key the chord on the 5th note is asked for as V, major. Circle also shows
the minor v.

**A quiz set ends.** What you answer right isn't asked again until you leave. What you miss comes back after a few
others. When a topic is done, it says so, and EDIT starts over.

Settings and progress save themselves.

## Controls

In the order of the panel. These are the same everywhere:

| Control | What it does |
| --- | --- |
| PRESETS | Sound: piano, electric piano, vibraphone, pluck, organ, strings, music box, flute, clarinet, brass, pad |
| MASTER | Volume |
| EDIT | Enter: open, answer, next |
| GLO | The key: K1 turns it, FX relative, SEL parallel, K3 random or your key in the quiz |
| HOME | The menu, and back |
| SAVE | Save now |
| ARP | Help for the mode you are in; a knob turns the pages, any button closes it |
| SEQ | Quiz |
| OCT-, OCT+ | Move the keys |

The rest depends on the mode. The bottom row of the screen says what matters most.

| Mode | Knobs | Buttons |
| --- | --- | --- |
| Explore | K1 root, which is the key; K2 chord or scale; K3 or SELECT shape; K4 inversion | FX chords, SEL scales, PLAY hear it |
| Learn | K1 key, K3 lesson, SELECT page | EDIT next page, PLAY hear it |
| Circle | K1 or SELECT the key, by fifths; K2 chord in the key | FX relative key, SEL parallel key, PLAY hear it |
| Quiz & Ear | K1 or SELECT choose an answer, K2 history, K3 topic, K4 level 1-3 | FX, SEL, ENV, LFO answers 1 to 4; PLAY hear it again; REC show the answer, on questions played on the keys, after a wrong note |
| Identify | | PLAY hear them, REC clear |
| Progress | | Hold REC two seconds to start over |
| Settings | SELECT row, K1 change | EDIT change |

Scales are played upwards and home to the octave. MELODIC MINOR is its rising form, and BLUES is the minor blues scale.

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

**From the browser**, in Chrome or Edge: connect the FM-1 with a USB data cable and press Install on
[The Firmware Hub](https://thefirmwarehub.com/firmware/wolffifths/). It makes no backup, so make one first if you have
anything to keep.

**From a file**: download the `.fwsc` file of the newest version from
[Releases](https://github.com/andrewralon/wolf-fifths/releases), or build it yourself.
Then use [M-Flasher](https://github.com/tidelands/m-flasher): connect the FM-1 with a USB data cable, choose **Install
firmware (.fwsc)** and pick the file. It saves a backup of the whole flash before its first write. Installing
[m-bootloader](https://github.com/tidelands/m-bootloader) first is a good idea: a firmware that doesn't start can then
be replaced by holding REC while you switch the FM-1 on.

To go back, use M-Flasher's **Restore a backup**, install M-VAVE's own `.fwsc`, or press **Back to official V15** on the hub.

Back up first if you come from another custom firmware: all of them save in the same memory. Wolf Fifths can't read another
firmware's projects, presets or samples, and may overwrite them.

Custom firmware is at your own risk. This project isn't made or supported by M-VAVE.

## Test

    tests/run.sh

It checks that no platform has its own copy of what they share, the theory engine (spelling, chords, scales, thousands of generated questions), the tuning and level of
every sound, and then runs the whole firmware in the simulator with the scripts in `platforms/fm1/tests/`. It needs a C
compiler.

## What is where

| Path | What |
| --- | --- |
| `src/core/theory.c` | Notes, chords, scales, keys, naming a chord from its notes |
| `src/core/quiz.c` | Making questions, checking answers, what to review |
| `src/core/flow.c` | The course of a quiz: score, history, when to move on |
| `src/core/common.c` | What every version shares: the modes, their order and colours, words, puns |
| `src/core/settings.c` | The settings, and converting old ones |
| `src/core/learn.c` | The lessons and their tunes |
| `src/core/study.c` | What the study modes show and play |
| `src/synth/synth.c` | The sounds |
| `platforms/web/` | The web app: `core.c` around the same C, and its page in TypeScript |
| `platforms/fm1/app.c` | Modes, controls, screen, saving |
| `platforms/fm1/fm1.toml` | Build settings |
| `platforms/fm1/tests/` | Scripts for the simulator |
| `platforms/fm1/site/` | The website's front page and its pictures |
| `tests/` | Tests of the theory, the quizzes and the sounds |
| `tools/build_site.sh` | Puts the website together |
| `fmhub.json` | [The card on The Firmware Hub](https://thefirmwarehub.com/firmware/wolffifths/), which reads it from `main` |
| `tools/make_art.py`, `tools/make_pictures.sh` | The logo (its other finalists are in `art/finalists/`), and the pictures of the screens |
| `base/` | [fm1-base](https://github.com/tidelands/fm1-base), as a submodule |

[CHANGELOG.md](CHANGELOG.md) lists what each version changed. Versions are tagged `v1.0.0` and so on, the test builds before them
`build-1` to `build-13`.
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
