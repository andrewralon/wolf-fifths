/* SPDX-License-Identifier: MPL-2.0 */
/* What the study modes show and play: chords and scales on a root, the circle of fifths, held notes in words. */
#pragma once
#include "theory.h"

#define NROOTS 18
extern const note_t ROOTS[NROOTS];                  /* by pitch from C, each with the spellings in use */
extern const char *const DEGREE[IV_N];              /* a degree as musicians write it: "b3" */
extern const char *const INVERSION[5];

int root_midi(note_t r);                            /* in F3..E4, so a chord fits above it on the FM-1's keys */
int voicing(const shape_t *s, note_t root, int inv, uint8_t m[TH_MAX]);        /* MIDI notes; returns how many */
int example(const shape_t *s, note_t root, int inv, int scale, uint8_t m[TH_MAX + 1]);   /* upwards; a scale to its octave */
void scale_steps(const shape_t *s, char out[40]);   /* "W W H W W W H" */
void chord_label(const shape_t *s, note_t root, int inv, char out[24]);        /* "Dmaj7/F#" */

note_t circle_key(int key, int place);              /* what is at a place (C 0, G 1 .. 11), beside the key as it spells it */
int circle_wrap(int key);                           /* past C# or Cb the circle closes: G# is Ab, Fb is E */

note_t plain_note(int midi);                        /* a note with nothing around it to spell it by */
const char *interval_between(int semitones);
void interval_spell(int low, int high, note_t out[2]);  /* two MIDI notes, spelled as the interval they are called */
