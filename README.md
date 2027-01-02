# Wolf Fifths: a music theory trainer

Learn music theory by playing it: chords and the notes in them, scales and the steps they are made of, intervals, key
signatures, chords in keys and the circle of fifths, on the screen, on the keys and by ear.

**[Open the web app](https://andrewralon.github.io/wolf-fifths/app/)** on a phone or a computer. It's free, without ads or an
account.

It is also custom firmware for the [M-VAVE FM-1](https://www.m-vave.com/product?id=fm-1) pocket synth. Both have the same modes,
lessons, questions and sounds, made from the same source.

<p>
<img src="platforms/fm1/site/pictures/web-learn.png" width="185" height="360" alt="The web app on a phone, Learn: a tune drawn as notes that go up and down, over a piano">
<img src="platforms/fm1/site/pictures/web-circle.png" width="185" height="360" alt="The web app on a phone, Circle: A minor and its chords">
<img src="platforms/fm1/site/pictures/fm1-learn.png" width="240" height="240" alt="The FM-1, Learn: the notes of C Dorian">
</p>

**Version 1.2.0.** [What is new](CHANGELOG.md)

## Modes

| Mode | What it does |
| --- | --- |
| Explore | Any chord or scale, its notes on the keys, and how it sounds |
| Learn | A lesson for each scale: what it is, its notes, its steps, two or three tunes, how to remember it, and six questions |
| Circle | The circle of fifths, major and minor, with the chords of each key. Its second page has common chord progressions, in any key |
| Quiz | Play the answer on the keys, or choose it |
| Ear | Name the interval, chord or scale you hear |
| Identify | Play some notes, and it names them |
| Progress | How much is complete: each level in each key. Then accuracy by topic, streak, what to review |
| Settings | Level, sound, touch, dim lights (FM-1), key, quiz keys, topics |

**Steps.** W is a whole step, two keys up, and H a half step, the very next key. W W H W W W H is major from any note, and the
same steps begun in another place make Dorian, Mixolydian and the other modes. Learn shows the steps of each scale. The quiz
topic SCALE STEPS asks for them both ways, and has you play them.

**Chord progressions.** Choose Circle again for its second page: the pop loop I V vi IV, the 50s loop, ii V I, the 12-bar blues, the
full circle and others, and in minor keys their own. Each chord lights up on the circle and the keys as it plays, with a song
or a style to know it by.

**The key** is the same in every mode, major or minor. Quiz questions are in random keys, or stay in yours: Settings, QUIZ
KEYS. A quiz keeps its key: choose yours in another mode. In a minor key the chord on the 5th note is asked for as V, major. Circle also shows the minor v.

**Five levels**, from very easy to very hard. Each asks only what is new in it:

| Level | New in it |
| --- | --- |
| 1 Basics | Intervals up to the 5th, and the octave; major and minor chords and scales |
| 2 In the key | The other intervals, the diminished chord, pentatonic scales, key signatures, relative keys, a key's chords by number, the steps of major and minor |
| 3 More chords | Augmented, suspended, dominant 7, major 7 and minor 7 chords; harmonic minor and blues; steps of the pentatonic scales |
| 4 Modes | Dorian, Phrygian, Lydian, Mixolydian and Locrian; half diminished and diminished 7 chords; a key's 7th chords |
| 5 Advanced | 6th and 9th chords, minor major 7; melodic minor, whole tone and diminished scales; augmented and diminished intervals |

**A set is 20 questions**: one level in one key. What you answer right is kept, so you can stop at 12/20 and go on from there
another day. What you miss comes back after a few others. Five levels in 24 keys are 120 sets, and all of them are 100 %. In
random keys the next set is in a key you haven't finished, beginning with those that have the fewest sharps and flats. One
topic alone counts too. Ear has sets of 20 as well, but they don't count toward the 100 %.

**Touch.** Keys sound soft to loud, by how hard you play them, or all the same: Settings, TOUCH. In the web app this is for a
MIDI keyboard.

**Dim lights.** How bright the FM-1's dim buttons and keys are, 1 to 6: Settings, DIM LIGHTS. The bright ones don't change.

Settings and progress save themselves.

Scales are played upwards and home to the octave. MELODIC MINOR is its rising form, and BLUES is the minor blues scale.

## The web app

**[Open it](https://andrewralon.github.io/wolf-fifths/app/)** in any recent browser. Add it to your home screen, and it opens
like an app and works without a network. Your progress stays in that browser.

The modes are in a row at the top, with the volume and the key above them. The piano begins where the scale or the chord does,
so that you can play it upwards: an octave on a phone, two on a wider screen.

| To | On the screen | On a computer's keyboard |
| --- | --- | --- |
| Play notes | The piano | A to ' for the white keys, from the left, and W to [ for the black ones |
| Answer a question with choices | Tap one | 1 to 4 |
| Hear it; while it plays, stop it | Hear, Stop | Space |
| Go on, show the answer, turn a chord over | The coloured button | Enter |
| The one before or after: chord, page, question, key by fifths, progression | ‹ and › | Left and right |

A MIDI keyboard works too, in browsers with Web MIDI, such as Chrome and Edge: **Connect a MIDI keyboard**, on the first
screen and in Settings.

## The FM-1

<p>
<img src="platforms/fm1/site/pictures/fm1-menu.png" width="240" height="240" alt="The menu: the modes, each with its button">
<img src="platforms/fm1/site/pictures/fm1-circle.png" width="240" height="240" alt="Circle: A minor and its chords">
<img src="platforms/fm1/site/pictures/fm1-won.png" width="240" height="240" alt="Quiz: a finished set">
</p>

**[Install it from The Firmware Hub](https://thefirmwarehub.com/firmware/wolffifths/)**, and read [Install](#install) first. Or
[try it in a simulated FM-1](https://andrewralon.github.io/wolf-fifths/play/), in the browser.

It replaces the synth firmware while it is installed. You can put the original back at any time.

### Controls

Every mode has its own button, in the order of the panel:

| Button | Opens |
| --- | --- |
| FX | Explore |
| SEL | Learn |
| ENV | Circle. ENV again: its chord progressions, and back |
| LFO | Identify, always from its first page |
| GLO | Settings. GLO again: help for the mode you are in |
| HOME | The menu, and back |
| SAVE | Progress. Nothing needs saving by hand |
| ARP | Ear |
| SEQ | Quiz |

A question stays until you press EDIT or OCT+, which are lit when there is an answer to send or a next question. While a question is asked, FX, SEL, ENV and LFO are its answers 1 to 4. To go to their modes from there, press HOME first.
Settings and help open over a quiz, and it goes on where it was.

These are the same everywhere, too:

| Control | What it does |
| --- | --- |
| PRESETS | Sound: piano, electric piano, vibraphone, pluck, organ, strings, music box, flute, clarinet, brass, pad, banjo |
| MASTER | Volume |
| EDIT | Enter: open, answer, next. In Quiz and Ear, OCT+ does the same |
| PLAY | Hear it; while it plays, stop it |
| OCT-, OCT+ | Move the keys. In Quiz and Ear: the question before, and the next |

The rest depends on the mode. The bottom row of the screen says what matters most. The mode's own button is bright,
and the other buttons that do something on the page glow. HOME, OCT and the other modes' buttons work everywhere, though
they are dark. The key is at the top right: D is D major, Dm D minor.

| Mode | SELECT, and K1 too but in Settings | Other knobs | Buttons |
| --- | --- | --- | --- |
| Explore | Shape | ALGORITHM relative key; K2 chord or scale; K3 key, which is the root; K4 inversion | PLAY hear it |
| Learn | Page | ALGORITHM relative key; K2 lesson; K3 key | EDIT next page, PLAY hear it |
| Circle | Key, by fifths | ALGORITHM relative key; K2 chord in the key; K3 parallel key | PLAY hear it, ENV progressions |
| Circle, progressions | Chord by chord | ALGORITHM relative key; K2 progression; K3 key | PLAY hear it, ENV the first page |
| Quiz & Ear | Choose an answer | K2 history; K3 topic; K4 level 1-5 | FX, SEL, ENV, LFO answers 1 to 4; EDIT or OCT+ send the chosen one, then go on; OCT- the question before; PLAY hear it again; REC show the answer, on questions played on the keys, after a wrong note |
| Identify | | | Hold notes, or send them over MIDI; PLAY hear them, REC clear |
| Progress | Look at a key | | SAVE the topics, and back; hold REC two seconds to start over |
| Settings | Row | K1 change | EDIT change; on KEY, major or minor |

### Install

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

## Build

The web app, on Linux x86-64 or an Apple silicon Mac with Docker or Podman running:

    git clone --recursive https://github.com/andrewralon/wolf-fifths
    cd wolf-fifths
    base/tools/setup_toolchain.sh              # once: fetches the pinned compiler and tools into base/.toolchain
    tools/setup_web.sh                         # once: the pinned TypeScript compiler
    tools/build_web.sh                         # platforms/web/build/app/

The firmware, after the same `setup_toolchain.sh`:

    base/tools/build.py platforms/fm1          # the file you install: platforms/fm1/build/wolf-fifths.fwsc
    base/tools/build.py platforms/fm1 --web    # the same firmware in a browser: platforms/fm1/build/emu/

The website with both: `tools/build_site.sh SITE`, into a new folder `SITE`. Run `python3 -m http.server 8000` in it, and open
<http://localhost:8000>.

## Test

    tests/run.sh

It checks that no platform has its own copy of what they share, the theory engine (spelling, chords, scales, thousands of generated questions), the tuning and level of
every sound, and then runs the whole firmware in the simulator with the scripts in `platforms/fm1/tests/`. It needs a C
compiler. The web app has its own tests in `platforms/web/tests/`: its core under Node, and the whole app in Chrome, as a phone.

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
