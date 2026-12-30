/* SPDX-License-Identifier: MPL-2.0 */
/* LEARN: a lesson for each scale. What it is, the scale, a tune, how to recognize it, and a few questions. */
#pragma once
#include "study.h"

enum { LP_WHAT, LP_SCALE, LP_TUNE, LP_TIPS, LP_TRY, LP_N };     /* a lesson's pages */
#define LESSON_LINES 5
#define LESSON_GOAL 4                               /* questions to get right */
typedef struct { int8_t semi; uint8_t len; } beat_t;     /* half steps from the tonic, or REST; how many units long */
#define REST 99
typedef struct {
    const char *scale, *tune;                       /* its name in SCALES; the tune's name */
    const char *what[LESSON_LINES], *tips[LESSON_LINES];
    const beat_t *beats;
    uint8_t n;
    uint16_t unit;                                  /* milliseconds */
} lesson_t;
extern const lesson_t LESSONS[];
extern const int LESSON_N;
extern const char *const LESSON_PAGE[LP_N];
const char *const *lesson_lines(const lesson_t *l, int page);   /* LESSON_LINES of them, up to a 0 */

/* the tune from a tonic, within F3..G5 where it can: MIDI notes with their start and length in ms; returns how many */
int tune_notes(const lesson_t *l, note_t tonic, sound_t out[PLAY_MAX]);
