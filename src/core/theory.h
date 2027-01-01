/* SPDX-License-Identifier: MPL-2.0 */
/* Music theory: spelled notes, intervals, chords, scales and modes, keys and the circle of fifths. No platform code,
 * no floating point, no allocation: it runs the same on the FM-1 and in the tests. */
#pragma once
#include <stdint.h>

/* A spelled note is a place on the line of fifths: ... Bb -2, F -1, C 0, G 1, D 2 ... Spelling is then plain
 * addition: a major third is +4, a minor third is -3, whatever the root. */
typedef int8_t note_t;

int note_pc(note_t n);                       /* 0..11, C = 0 */
int note_letter(note_t n);                   /* 0..6, C D E F G A B */
int note_acc(note_t n);                      /* sharps (+) or flats (-) */
void note_name(note_t n, char *out);         /* "F#", "Bb", "Cx", "Ebb"; out: 6 bytes or more */

/* An interval above a root: semitones, and its place on the line of fifths */
typedef struct { int8_t semi, fifths; const char *abbr, *name; } interval_t;
enum { IV_P1, IV_m2, IV_M2, IV_m3, IV_M3, IV_P4, IV_A4, IV_d5, IV_P5, IV_A5, IV_m6, IV_M6, IV_d7, IV_m7, IV_M7, IV_P8,
       IV_m9, IV_M9, IV_A9, IV_P11, IV_A11, IV_M13, IV_N };
extern const interval_t INTERVALS[IV_N];

#define TH_MAX 8                             /* the most notes in a chord or scale */
typedef struct {
    const char *name, *symbol;               /* "MAJOR 7", "maj7" (a scale has no symbol) */
    uint8_t n, level;                        /* notes; the level that asks for it, 1 .. LEVEL_N (quiz.h) */
    uint8_t iv[TH_MAX];                      /* IV_* */
} shape_t;
extern const shape_t CHORDS[], SCALES[];
extern const int CHORD_N, SCALE_N;
int chord_find(const char *symbol);          /* the index, -1 none */
int scale_find(const char *name);

note_t shape_note(const shape_t *s, note_t root, int i);   /* the i-th note, spelled */
uint16_t shape_mask(const shape_t *s, note_t root);        /* its pitch classes, bit pc */
int shape_max_acc(const shape_t *s, note_t root);          /* the most accidentals on one of its notes */

/* A key: its major tonic as fifths, -7 (Cb) .. 7 (C#), which is also its signature */
note_t key_relative_minor(int fifths);
int key_sig_note(int fifths, int i, note_t *out);   /* the i-th sharp or flat, in the order written; 0 none */
note_t key_degree(int fifths, int deg);             /* 0..6 of the major key */
int key_triad(int fifths, int deg, note_t *root);   /* the diatonic triad on it: a CHORDS index */
int key_seventh(int fifths, int deg, note_t *root);
extern const char *const ROMAN[7];                  /* I ii iii IV V vi vii */

/* A key with its mode. Its signature is -7 .. 7 fifths; a minor key's tonic is 3 further on */
typedef struct { int8_t tonic; uint8_t minor; } mkey_t;
int key_sig(mkey_t k);
int key_ok(mkey_t k);
mkey_t key_make(int sig, int minor);
mkey_t key_near(mkey_t k);                          /* spelled so that its signature exists: G# major is Ab major */
mkey_t key_relative(mkey_t k);                      /* the same signature: C major, A minor */
mkey_t key_parallel(mkey_t k);                      /* the same tonic: C major, C minor */
void key_short(mkey_t k, char *out);                /* "D", "Dm"; out: 8 bytes or more */
void key_name(mkey_t k, char *out);                 /* "C MAJOR"; out: 12 bytes or more */
/* The chords in use in a key. Minor has two on its 5th (v V) and two on its 7th (VII vii dim): the raised 7th */
#define KEY_CHORDS 9
int key_chords(mkey_t k);                           /* 7, or 9 in minor */
int key_chord(mkey_t k, int i, int seventh, note_t *root);      /* a CHORDS index */
void key_roman(mkey_t k, int i, int seventh, char *out);        /* "ii7b5", "Imaj7": I7 could be C7; out: 12 bytes or more */

/* Name held notes (MIDI numbers, any order). Returns how many readings, the best first; bass decides the inversion */
typedef struct { note_t root; uint8_t chord, inversion; } reading_t;
int identify(const uint8_t *midi, int n, reading_t *out, int max);
