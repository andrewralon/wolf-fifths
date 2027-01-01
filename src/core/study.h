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
/* notes to play, with their times in milliseconds: the same on everything */
#define PLAY_MAX 48
typedef struct { uint8_t note; uint16_t at, len; } sound_t;
int play_line(const uint8_t *m, int n, int step, int together, sound_t out[PLAY_MAX]);   /* one by one, and then together */
int play_shape(const shape_t *s, note_t root, int inv, int scale, sound_t out[PLAY_MAX]);
void keys_range(const uint8_t *m, int n, uint8_t from_to[2]);    /* an octave up from the lowest, or to the highest; none: from C */
#define PLAY_HELD 190                               /* the step for held notes */
void scale_steps(const shape_t *s, char out[40]);   /* "W W H W W W H" */
void chord_label(const shape_t *s, note_t root, int inv, char out[24]);        /* "Dmaj7/F#" */

note_t circle_key(int key, int place);              /* what is at a place (C 0, G 1 .. 11), beside the key as it spells it */
int circle_wrap(int key);                           /* past C# or Cb the circle closes: G# is Ab, Fb is E */
mkey_t key_fifth(mkey_t k, int e);                  /* e 5ths on, around the circle */
mkey_t key_up(mkey_t k, int e);                     /* e on by pitch, through the keys there are */
void key_about(mkey_t k, char out[24]);             /* "3 FLATS" */

typedef struct { int8_t chord, inversion; note_t root; char title[40], name[32], line[40]; } heard_t;     /* chord: -1 none */
void notes_name(const uint8_t *m, int n, heard_t *h);   /* what up to 8 notes are, from the lowest, in words */

/* common chord progressions, for major keys and for minor ones */
#define PG_CHORDS 12
#define PG_STEP 750                                 /* milliseconds for each chord */
typedef struct { const char *name, *heard[2]; uint8_t n, chord[PG_CHORDS]; } progression_t;      /* chord: as key_chord() numbers them; heard: two lines, one for 8 chords */
int progressions(mkey_t k);                         /* how many for this kind of key */
const progression_t *progression(mkey_t k, int i);
int progression_chord(mkey_t k, int i, int step, note_t *root, uint8_t m[TH_MAX]);      /* its CHORDS number; its 3 notes, close to the chord before's */
int progression_play(mkey_t k, int i, sound_t out[PLAY_MAX]);      /* 3 notes for each chord in turn */
int circle_place(int chord, note_t root, int *inner);   /* where a chord is on the circle: 0..11, inner for minor; -1 diminished, not there */

note_t plain_note(int midi);                        /* a note with nothing around it to spell it by */
const char *interval_between(int semitones);
void interval_spell(int low, int high, note_t out[2]);  /* two MIDI notes, spelled as the interval they are called */
