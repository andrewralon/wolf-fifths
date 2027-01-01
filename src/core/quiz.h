/* SPDX-License-Identifier: MPL-2.0 */
/* The quizzes: what is asked, what counts as right, and what comes back sooner. */
#pragma once
#include "theory.h"

enum { T_INTERVAL, T_CHORD, T_SCALE, T_KEYSIG, T_CIRCLE, T_DIATONIC, T_STEPS, T_N };   /* topics */
enum { A_PLAY, A_CHOICE };                   /* answered on the keys, or from up to four choices */
enum { Q_BUILD, Q_NAME, Q_EAR };             /* play it; name it from its notes; name it from its sound */

typedef struct {
    uint8_t topic, form, answer;             /* T_*, Q_*, A_* */
    uint8_t item, variant;                   /* what is practised (the review box); which question about it */
    note_t root;
    char prompt[2][28];
    uint16_t mask;                           /* A_PLAY: the pitch classes wanted */
    uint8_t ordered, seq_n, seq[TH_MAX + 1]; /* a scale is played in order, from midi[0]: the pitch classes in turn */
    uint8_t choice_n; char choice[4][20];    /* A_CHOICE: 2 .. 4, and only names of this level or below */
    uint8_t right;
    uint8_t want_n; note_t want[TH_MAX + 1]; /* A_PLAY: the notes wanted, spelled, in order */
    uint8_t midi_n, midi[TH_MAX + 1];        /* how it sounds: for the ear quiz and the reveal */
} question_t;

/* A level is what is new in it, and nothing of the levels below: 1 the basics, 2 inside the key, 3 more chords, 4 the modes,
 * 5 the rest. Nothing is asked before what it is made of: a key's vii comes with the diminished triad. It doesn't make the keys harder: a set is one level in one key, PLACES questions long */
#define LEVEL_N 5
#define KEY_N 24
#define PLACES 20
#define ITEMS_MAX 30
#define QUIZ_VERSION 2u
typedef struct {                             /* saved */
    uint32_t version;
    uint8_t box[T_N][ITEMS_MAX];             /* 0 new or missed .. 4 known */
    uint8_t miss[T_N][ITEMS_MAX];            /* times missed, fading as it is answered right */
    uint16_t seen[T_N], hit[T_N];
    uint16_t streak, best;
    uint8_t places[LEVEL_N][KEY_N][3];       /* of each set the places filled, as bits; keys by progress_key(). New in 1.2.0 */
} progress_t;

void progress_reset(progress_t *p);
int progress_valid(const progress_t *p);
#define PROGRESS_OLD 320                     /* bytes, up to build 10, */
#define PROGRESS_1_0 392                     /* up to 1.0.0, */
#define PROGRESS_1_1 456                     /* and up to 1.1.0 */
int progress_load(progress_t *p, const void *saved, int bytes);   /* of this build or an older one; 0: no good, and reset */
mkey_t progress_key(int i);                  /* 0 .. KEY_N - 1: C major .. B major, C minor .. B minor */
int progress_key_at(mkey_t k);               /* and back; F# and Gb are one key */
uint32_t progress_places(const progress_t *p, int level, mkey_t k);
int progress_set(const progress_t *p, int level, int key);      /* places filled, 0 .. PLACES */
int progress_percent(const progress_t *p, int level);           /* of a level, or with 0 of everything */
int progress_key_percent(const progress_t *p, int key);
int topic_items(int topic);
int topic_asked(int topic, int level, int ear);                 /* whether the level has questions about it */

#define ITEM_NAME 28
void item_name(int topic, int item, char out[ITEM_NAME]);   /* for the review list */
int weakest(const progress_t *p, int rank, int *topic, int *item);   /* the most missed; 0 none */

/* What may be asked. A question is a topic, an item and a variant (its root, and whether it is played or named): the
 * same three make the same question again, but for the order of the choices */
typedef struct {
    uint8_t topics, level, ear;              /* bits T_*; 1 .. LEVEL_N; the ear quiz */
    uint8_t in_key;                          /* stay in `key`: every set of the quiz. Else any root (by ear, a lesson) */
    mkey_t key;
    int8_t item;                             /* this one alone (a lesson); -1 all */
} ask_t;
typedef uint64_t variants_t;                 /* a bit for each */
variants_t quiz_variants(const ask_t *a, int topic, int item);
int quiz_make(question_t *q, const ask_t *a, int topic, int item, int variant, uint32_t *rng);

/* What has been answered right since the quiz was entered, which is not asked again, and what was missed, which is:
 * after a few others */
#define AGAIN_N 24
#define AGAIN_AFTER 4u                       /* three others in between */
typedef struct {
    variants_t done[T_N][ITEMS_MAX];
    struct { uint8_t topic, item, variant; uint32_t due; } again[AGAIN_N];
    uint32_t again_n, turn;
} asked_t;
int quiz_left(const ask_t *a, const asked_t *k, uint32_t topics, int *all);   /* questions of these topics not done yet; of how many */
/* the places of a set, each for one thing the level asks for; what is filled is a bit for each */
typedef struct { uint8_t n, topic[PLACES], item[PLACES]; } places_t;
void quiz_places(places_t *s, int level, mkey_t key);
uint32_t quiz_places_of(const places_t *s, uint32_t topics);
uint32_t quiz_place(const places_t *s, uint32_t filled, const question_t *q);   /* the one this question fills, 0 none */
void quiz_keep(progress_t *p, int level, mkey_t key, const places_t *s, uint32_t filled);
/* 0 when there is nothing (left) to ask. s: the set, or 0 for questions without places */
int quiz_next(question_t *q, const progress_t *p, const ask_t *a, asked_t *k, const places_t *s, uint32_t filled, uint32_t *rng);
void quiz_done(asked_t *k, const question_t *q, int correct);
uint32_t quiz_rnd(uint32_t *rng, uint32_t n);    /* 0..n-1 */
void quiz_heard(const question_t *q, char out[40]);   /* once it is answered: the notes of an ear question, the scale of steps played */
void quiz_score(const question_t *q, progress_t *p, int correct);

/* An answer played on the keys, note by note */
typedef struct { uint16_t got; uint8_t at, wrong; } answer_t;
enum { ANS_MORE, ANS_WRONG, ANS_DONE };
int answer_note(answer_t *a, const question_t *q, int midi);
