/* SPDX-License-Identifier: MPL-2.0 */
/* LEARN: a lesson for each scale. What it is, the scale, its steps, tunes, how to recognize it, and a few questions. */
#pragma once
#include "study.h"

enum { LP_WHAT, LP_SCALE, LP_STEPS, LP_TUNE, LP_TIPS, LP_TRY, LP_N };     /* kinds of page. A lesson has one of each, but for the tunes */
#define TUNES 3                                     /* at most */
#define LESSON_LINES 5
#define LESSON_GOAL 6                               /* questions to get right */
typedef struct { int8_t semi; uint8_t len; } beat_t;     /* half steps from the tonic, or REST; how many units long */
#define REST 99
typedef struct { const char *name; const beat_t *beats; uint8_t n; uint16_t unit; } tune_t;     /* unit: milliseconds */
typedef struct {
    const char *scale;                              /* its name in SCALES */
    const char *what[LESSON_LINES], *steps[LESSON_LINES], *tips[LESSON_LINES];
    tune_t tune[TUNES];
} lesson_t;
extern const lesson_t LESSONS[];
extern const int LESSON_N;
extern const char *const LESSON_PAGE[LP_N];
int lesson_pages(const lesson_t *l);
int lesson_page(const lesson_t *l, int page, const tune_t **tune);      /* LP_*; for a tune, which */
const char *lesson_title(const lesson_t *l, int page);          /* the page's name, or the tune's */
const char *const *lesson_lines(const lesson_t *l, int kind);   /* of LP_*: LESSON_LINES of them, up to a 0 */

/* the tune from a tonic, within F3..G5 where it can: MIDI notes with their start and length in ms; returns how many */
int tune_notes(const tune_t *l, note_t tonic, sound_t out[PLAY_MAX]);
