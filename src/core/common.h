/* SPDX-License-Identifier: MPL-2.0 */
/* What every version of Wolf Fifths has in common, whatever it runs on: the modes and their order, names, colours,
 * the words of a verdict, the celebration. A platform draws these; it never has its own copy. */
#pragma once
#include "quiz.h"

enum { M_EXPLORE, M_LEARN, M_CIRCLE, M_QUIZ, M_EAR, M_IDENT, M_PROGRESS, M_SETTINGS, M_N };
typedef struct { const char *name, *about; uint32_t rgb; } mode_info_t;
extern const mode_info_t MODES[M_N];                /* in the order of every menu and of the documentation */
extern const char *const TOPIC_NAME[T_N];

/* colours, 0xRRGGBB */
#define C_ROOT 0xFFB040u
#define C_TONE 0x50BEFFu
#define C_GOOD 0x5ADC78u
#define C_BAD 0xF05046u
#define C_PANEL 0x1A1C24u
#define C_PAPER 0xD6D6DCu
#define C_HELD 0xFFEB78u

extern const char SAID_RIGHT[], SAID_SHOWN[], SAID_SLIP[], SAID_MISS[], SAID_PLAY[], SAID_UP[], SAID_AGAIN[], SAID_LISTEN[], SAID_NONE[];
extern const char SAID_HOLD[], SAID_LEARNED[], SAID_REVIEW[], SAID_NO_REVIEW[], SAID_STREAK[], SAID_BEST[], SAID_ALL[];
extern const char SAID_NEXT_LESSON[], SAID_NEXT_KEY[], SAID_OVER[], SAID_COMPLETE[];
extern const char *const LEVEL_NAME[LEVEL_N];       /* what is new in each */
uint32_t fill_rgb(uint32_t n, uint32_t all);        /* a set in the progress: brighter as it fills */
uint32_t score_rgb(uint32_t percent);               /* good, fair, poor */

#define PUN_N 44
typedef struct { const char *say, *aside[2]; } pun_t;   /* no exclamation marks; aside: small, left and right of the logo, or 0 */
extern const pun_t PUNS[PUN_N];
#define FANFARE_N 7
#define FANFARE_MS 110
extern const uint8_t FANFARE[FANFARE_N];            /* MIDI notes, one after another and then together */
