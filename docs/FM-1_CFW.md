# Making custom firmware for the M-VAVE FM-1

A practical guide, from building [Wolf Fifths](../README.md). It uses
[fm1-base](https://github.com/tidelands/fm1-base), which handles the hardware so that you only write an app. Details
were checked against fm1-base commit `ef33f45` (December 2026). It is in beta, so its own docs win where they differ.

## The hardware

| Part | What the FM-1 has |
| --- | --- |
| Chip | JieLi AC791N |
| Flash | 1 MiB, shared by the bootloader, your firmware and saved data |
| Screen | 240 x 240 colour |
| Keys | 27, F3 to G5, with lights (MIDI notes 53 to 79) |
| Buttons | 14: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+ |
| Knobs | 7 endless: SELECT ALGORITHM PRESET K1 K2 K3 K4. MASTER is an ordinary volume knob |
| MIDI | In and out over USB and Bluetooth, in only on the TRS jack |

**Newer units.** FM-1s sold since autumn 2026 have a different screen and flash chip (ID `0xB36014`). fm1-base supports
both. Its `lcd_panel` setting is on by default and must stay on. If a newer unit's screen shows noise, try
`lcd_slow_newer = true` in `fm1.toml`.

## Before you write anything to an FM-1

1. Get [M-Flasher](https://github.com/tidelands/m-flasher) (Windows, macOS, Linux). It saves a backup of the whole
   flash before its first write. Keep that file somewhere safe.
2. Install [m-bootloader](https://github.com/tidelands/m-bootloader) with it. The stock bootloader can't be put into
   download mode from the keys. With m-bootloader you hold a button while switching on:
   - **REC**: download mode, so M-Flasher can install something else.
   - **PLAY**: the recovery menu.
3. Use a USB data cable, connected directly and not through a hub.

A firmware that crashes is then an inconvenience, not a dead synth. Installing M-VAVE's own update puts the stock
bootloader back.

## Set up

You need Linux on x86-64, or an Apple silicon Mac with Docker or Podman (the compiler is a Linux program and runs in a
container there), plus git and Python 3 with Pillow.

    mkdir my-firmware && cd my-firmware && git init
    git submodule add https://github.com/tidelands/fm1-base base
    git submodule update --init --recursive
    base/tools/setup_toolchain.sh
    cp -r base/template app

`setup_toolchain.sh` downloads JieLi's compiler, three files of its SDK, Zig and some tools into `base/.toolchain`, and
checks each against a pinned hash or commit. Nothing goes into your home folder.

## The files of an app

| File | What |
| --- | --- |
| `app/app.h` | Name, splash colour, audio block size, saved objects, and the functions the platform calls |
| `app/app.c` | Your firmware. Other `.c` files can be included from it, as Wolf Fifths does |
| `app/fm1.toml` | Build settings: name, package identity, USB names, optional parts |
| `app/words.tsv` | How a screen reader should say the screen's text |
| `app/tests/*.txt` | Scripts for the simulator |

In `fm1.toml`, change at least:

- `name`, `usb_manufacturer`, `usb_product`.
- `id_prefix`: `FM-1_` and two digits. Every firmware needs its own, so check that nobody in the
  [Firmware Hub catalog](https://thefirmwarehub.com/catalog.json) uses yours.
- `ble = false` if you don't need Bluetooth. It frees a lot of memory. Take `ble_central` out too.
- `font_full = ["M", "L"]` if you want lower case in the big fonts.

fm1-base's README lists the optional parts, from USB audio to Wi-Fi.

## What the platform calls

    void app_init(void);          /* at start: set up, load the saved settings */
    void app_ui_init(void);       /* the first screen */
    void app_frame(void);         /* about 60 times a second: input and drawing */
    void app_input_only(void);    /* between frames: input only */
    void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* sound */
    void app_panic(void);         /* silence at once, before an update */
    void app_say(const char *a, const char *b);   /* a short message */

And what you call, all in `base/include/plat.h`:

| For | Use |
| --- | --- |
| Time | `plat_ms()` |
| Buttons, keys, knobs | `plat_buttons()`, `plat_keys()`, `plat_enc(EN_K1)`. With `#define APP_TOUCH`: `touch_on`, `touch_poll`, `touch_keys`, `touch_vel` for velocity |
| Lights | `plat_lights(...)` |
| MIDI | `plat_midi_in`, `plat_midi_send` |
| Saving | `plat_store_load`, `plat_store_save` |

### Sound

`app_render` fills `n` stereo frames of 24-bit samples at 44.1 kHz. It runs in the audio interrupt, and at 256 frames a
block it has 5.8 ms, which is also taken out of everything else's time.

- Never wait, allocate or save in it.
- Don't change voices from the main loop. Queue note events there and read the queue at the start of the render.
- Use single-precision floats. `fastmath.h` has fast `fm_sinf`, `fm_exp2f` and others. Tables are faster still.
- Limit the sum of the voices softly, or chords will clip.
- Glide the volume. A jump clicks.
- Loud and quiet are relative: measure each sound's level, so that changing sounds doesn't change the volume.

### Screen

Draw into a canvas, then send it: `cv_begin(w, h, colour)`, then `cv_rect`, `cv_text` and so on, then `cv_blit(x, y)`.
Draw the screen in a few strips and only when something changed. `text_w` measures a string; check it before you put
long text in a small box.

### Saving

Each saved object has a number and two 4 KiB sectors, listed in `APP_STORE_MAP`. Keep the numbers and offsets the same
from one release to the next, or people lose their settings. The most an object holds is 3,840 bytes.

- `OBJ_PANEL` belongs to the platform. It must be in your list.
- Start each object with a magic number, and check every value you load. Fall back to defaults if anything is off.
- A save stops the sound for a moment, so save when the player pauses, not on every change.

### Memory

`tools/build.py` prints the use of each region. Without Bluetooth, an app has 98,304 bytes of ordinary RAM and a
344,064-byte pool for big buffers (mark those `PLAT_POOL`). Wolf Fifths uses 36,084 and 102,152.

## Test without the FM-1

**The simulator** runs the same app on your computer and follows a script:

    wait 1500
    tap SEQ
    turn K4 2
    expect level 3
    key 4 down
    shot quiz.png

    base/tools/build.py app --host
    app/build/host/NAME_host app/tests/quiz.txt out/

`expect` can check your own values if you `#define APP_HOST_EXPECT` and write `app_expect`. `#define APP_HOST_CMD` adds
your own commands, such as "answer the question correctly". `reboot` tests saving. The full list of commands is at the
top of `base/host/plat_host.c`.

**The browser version** is good for trying the feel of it:

    base/tools/build.py app --web
    cd app/build/emu && python3 -m http.server 8000

Neither shows real colours, real sound, or whether the render is fast enough on the chip.

## Build and install

    base/tools/build.py app

This writes `app/build/NAME.fwsc` and checks the result: memory, code that must run from RAM, slow maths in the wrong
place. Don't install a build whose checks don't all say `ok`.

Then, in M-Flasher, choose **Install firmware (.fwsc)**. Once an fm1-base firmware is running, you can also update it
over USB MIDI with `python3 base/tools/fm1_install.py app/build/NAME.fwsc` (needs `mido` and `python-rtmidi`).

On the first start, check the screen, every button and knob, the sound at several volumes, and that settings survive a
power-off.

## Things that caught us out

- **The simulator's `reboot` doesn't clear RAM.** Clear your own state in `app_init`, or a test will pass by accident.
- **A copied `id_prefix`.** Our first choice was already taken in the catalog.
- **Detuned voices can cancel.** Two equal voices a little apart fade to silence and back. If the second one is quieter,
  the note never disappears.
- **Text that fits the short words and not the long ones.** Look at a picture of every screen.
- **Sources outside the app's folder.** They build if `include` in `fm1.toml` lists their folders. But the build's
  register-access check and its build number only look at the app's own folder, so neither notices them.
- **Musical spelling.** The black key above C is C# in one key and Db in another. Store notes by position on the circle of
  fifths and the names come out right.

## Release it

- fm1-base is MPL-2.0. Your own files can have any licence, but changes to its files must be published under MPL-2.0.
  Some optional parts have others: Ableton Link makes the whole firmware GPL-3.0. Read its `LICENSING.md`.
- `base/tools/build.py app --release 1.0` makes a release build. It asks for an author, description, tags, install page
  and screenshot in `fm1.toml`.
- Say what you tested on a real FM-1, and on which kind of unit.
- Tell people it replaces the synth, and how to go back.

## Links

- [fm1-base](https://github.com/tidelands/fm1-base): the platform, template, simulator and tools
- [felucca-bsp](https://github.com/hugelton/felucca-bsp): the hardware layer under it
- [Felucca](https://github.com/hugelton/Felucca): a full open firmware (GPL-3.0)
- [M-Flasher](https://github.com/tidelands/m-flasher) and [m-bootloader](https://github.com/tidelands/m-bootloader)
- [The Firmware Hub](https://thefirmwarehub.com): firmware other people have made
