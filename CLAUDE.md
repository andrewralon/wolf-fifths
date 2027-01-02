# Wolf Fifths

Custom firmware for the M-VAVE FM-1 synth that teaches and quizzes music theory. C, on fm1-base (`base/`, a git
submodule). README.md has the controls. docs/FM-1_CFW.md has the platform: read it before touching audio, storage or
`fm1.toml`.

## Commands

    git submodule update --init --recursive
    base/tools/setup_toolchain.sh        # once; Linux x86-64, or Apple silicon with Docker or Podman
    tests/run.sh                         # everything: theory, sounds, then the app in the simulator
    base/tools/build.py platforms/fm1             # the device; its own checks must all say ok
    base/tools/build.py platforms/fm1 --web       # the browser version
    base/tools/build.py platforms/fm1 --host      # the simulator alone, then:
    platforms/fm1/build/host/wolf-fifths_host platforms/fm1/tests/back.txt OUTDIR   # one script; its "shot" pictures
                                                                                  # go to OUTDIR

The web app (`base/tools/setup_toolchain.sh` has its Zig and Node):

    tools/setup_web.sh                            # once: the pinned TypeScript compiler, into .tools/
    tools/build_web.sh                            # platforms/web/build/app/
    base/.toolchain/node/bin/node platforms/web/tests/core_test.mjs
    tools/build_site.sh SITE                      # the whole website; needs the firmware's browser version too
    base/.toolchain/node/bin/node platforms/web/tests/browser_test.mjs SITE PICTURES     # in Chrome, as a phone; a third
                                                  # word quiz, modes or shapes runs one part, and the parts can run at once
    tools/make_pictures.sh SITE                   # the front page's and README.md's pictures; after a change to the screens
    base/.venv/bin/python tools/make_art.py       # the logo, icons and platforms/fm1/logo.h, after a change to the drawing

`.github/workflows/checks.yml` runs all of this on every push, and publishes the website from `main`. If the website
serves something new, add its licence to `platforms/fm1/site/index.html`.

The three builds write to `platforms/fm1/build/` (`wolf-fifths.fwsc`, `emu/`, `host/`) and share its `gen/`: never run two at
once in one folder.

## One source for every version

A change must reach every version of the app, on whatever it runs. So what it says, asks, plays and offers is written
once, in `src/`: words, lists, their order, colours, lessons, timings, settings, what a button's action means. A
platform draws that and passes on the player's input, and has no copy of it. `tests/one_source.py` looks for copies.
Before you write a text or a rule in `platforms/`, ask whether the other platform needs it too.

## Code

- `src/core/` is portable C without platform code: `theory` (notes, chords, scales, keys), `study` (what the study modes
  show and play), `quiz` (questions), `flow` (the course of a quiz), `common` (modes, colours, words), `learn` (lessons: pages by kind, `LP_*`, with two
  or three tunes each),
  `settings` (after the synth, whose sounds it lists). `src/synth/` has the sounds. `platforms/fm1/` is the
  FM-1 app, `platforms/web/` the web app.
- `platforms/web/core.c` is the web app's C: the page and the audio worklet each run a copy. The page draws from
  `quiz_view()`'s JSON, the type `View` in `src/core.ts`: change both together. No npm packages, no framework.
- In `platforms/web/src/`, `main.ts` has the menu, the tabs, the key, the volume, the piano and the saved data. Each mode
  is a `Panel` (`page.ts`): Quiz and Ear in `quiz.ts`, the rest in `study.ts`. `app_info()`'s JSON has every list and colour.
- The web app opens offline: `src/sw.ts` keeps its files, listed and versioned by `tools/build_web.sh`.
- `platforms/fm1/app.c` includes the core and `synth.c`: one compilation unit with the platform, so order matters and names
  are shared, also with the simulator's own (`base/host/`).
- A set is one of `LEVEL_N` levels in one of `KEY_N` keys, and has `PLACES` places (`quiz_places()`), kept as bits in `progress_t.places`.
  A level asks only what is new in it: `item_level()` in `quiz.c`, and `level` in the tables of `theory.c`. Nothing comes before what
  it is made of. Changing what a level asks moves the places of sets that are begun.
- `flow.c` is the course of a quiz: score, history, when to move on. It gets the time and the player's actions, and
  leaves what to do in `out`. After every call to it, the app calls `q_do()`. After changing a setting or the key,
  call `set_changed()`.
- Notes are positions on the line of fifths (C = 0, G = 1, F = -1). Spelling is addition: never go through MIDI
  numbers to name a note.
- `synth_render` runs in the audio interrupt. No allocation, no waiting, no 64-bit division. The main loop talks to it
  only through the event queue (`synth_on`, `synth_off`).
- Buttons are handled in `pressed()`, knobs in `turned()`, drawing in `draw()` and one function per mode. The help
  pages are the `HELP` table: change it whenever a control changes.
- New sounds go at the end of `SOUND_NAME`, its enum and the `SOUND` table, and anywhere in `SOUND_ORDER`, the order they
  are shown in. Saved settings store the index.
- A key is a tonic and major or minor (`mkey_t`). The chord on a minor key's 5th is asked for as V, major.
- Saved data: `OBJ_SETTINGS`, `OBJ_PANEL` (the platform's), `OBJ_PROGRESS`. Never renumber them or move their offsets.
  When their size changes, convert the old one in `settings_load()` or `progress_load()`: nobody loses progress. The web
  app saves the same bytes.

## Rules

- Never turn off `lcd_panel`: FM-1s sold since autumn 2026 need it.
- Don't edit files in `base/`. It is a pinned dependency.
- Any change to a control needs the simulator scripts in `platforms/fm1/tests/`, the `HELP` table and README.md
  updated with it.
- Look at the screenshots after a drawing change. Text that runs off the screen fails no test.
- A question's choices are names of its level or below, never above, so there are two to four (`choice_n`).
- Answers to choose from use colour and a checkmark, not words such as CORRECT. That was tried and removed.
- Keep on-screen text short.
- On the FM-1 every mode has its own button (`MODE_BTN`), which does the same everywhere. Only in a question are FX, SEL, ENV and
  LFO the answers. Settings (GLO) and help (GLO again) lie over a mode and never end a quiz. Menus and documentation follow the
  order of `MODES` and of the panel.
- `lights()` lights only the buttons that do something on the page, and the mode's own, bright. SELECT is a mode's main knob and K1
  the same, but in Settings. ALGORITHM is the relative key everywhere but in a quiz, which keeps its key, on every platform.
- In a quiz nothing goes on by itself. OCT+ does what EDIT does (`flow_can_enter()`), in the history the next question; OCT- the one before.
- What is to be named from its notes plays as it is asked (`heard()` in `flow.c`). Not where the sound would be the answer.
- ENV in Circle turns to its second page, the progressions (`progression()` in `study.c`). LFO always opens Identify
  on its first page.
- In README.md and on the front page the web app comes first, and both versions are covered.
- Nothing may give a question's answer away: not the lit keys, and not which keys the web app shows (`flow_range()`).
- A tune in a lesson must be free to use: traditional and checked against a score, or our own.

## Making a release

1. Raise the number in `APP_VERSION` (`platforms/fm1/app.h`) and in README.md, and add the version to
   CHANGELOG.md.
2. Run `tests/run.sh`, then build the device and browser versions.
3. Commit, and tag it `vx.y.z`: y for new features, z for fixes. The GitHub release is a full one, not a
   pre-release. `build-1` to `build-13` were test builds.

The simulator can't tell you how the screen or the sound is on a real FM-1. Say what was only simulated.
