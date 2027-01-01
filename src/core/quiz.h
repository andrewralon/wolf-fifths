/* SPDX-License-Identifier: MPL-2.0 */
/* The quizzes: what is asked, what counts as right, and what comes back sooner. */
#pragma once
#include "theory.h"

enum { T_INTERVAL, T_CHORD, T_SCALE, T_KEYSIG, T_CIRCLE, T_DIATONIC, T_STEPS, T_N };   /* topics */
enum { A_PLAY, A_CHOICE };                   /* answered on the keys, or from four choices */
enum { Q_BUILD, Q_NAME, Q_EAR };             /* play it; name it from its notes; name it from its sound */

typedef struct {
    uint8_t topic, form, answer;             /* T_*, Q_*, A_* */
    uint8_t item, variant;                   /* what is practised (the review box); which question about it */
    note_t root;
    char prompt[2][28];
    uint16_t mask;                           /* A_PLAY: the pitch classes wanted */
    uint8_t ordered, seq_n, seq[TH_MAX + 1]; /* a scale is played in order, from midi[0]: the pitch classes in turn */
    char choice[4][20];                      /* A_CHOICE */
    uint8_t right;
    uint8_t want_n; note_t want[TH_MAX + 1]; /* A_PLAY: the notes wanted, spelled, in order */
    uint8_t midi_n, midi[TH_MAX + 1];        /* how it sounds: for the ear quiz and the reveal */
} question_t;

#define ITEMS_MAX 30
#define QUIZ_VERSION 2u
typedef struct {                             /* saved */
    uint32_t version;
    uint8_t box[T_N][ITEMS_MAX];             /* 0 new or missed .. 4 known */
    uint8_t miss[T_N][ITEMS_MAX];            /* times missed, fading as it is answered right */
    uint16_t seen[T_N], hit[T_N];
    uint16_t streak, best;
} progress_t;

void progress_reset(progress_t *p);
int progress_valid(const progress_t *p);
#define PROGRESS_OLD 320                     /* bytes, up to build 10, */
#define PROGRESS_1_0 392                     /* and up to 1.0.0 */
int progress_load(progress_t *p, const void *saved, int bytes);   /* of this build or an older one; 0: no good, and reset */
int topic_items(int topic, int level);       /* how many items the level brings (they come first in the item order) */
int topic_item(int topic, int level, int i); /* the i-th one's item number */

#define ITEM_NAME 28
void item_name(int topic, int item, char out[ITEM_NAME]);   /* for the review list */
int weakest(const progress_t *p, int rank, int *topic, int *item);   /* the most missed; 0 none */

/* What may be asked. A question is a topic, an item and a variant (its root, and whether it is played or named): the
 * same three make the same question again, but for the order of the choices */
typedef struct {
    uint8_t topics, level, ear;              /* bits T_*; 1..3; the ear quiz */
    uint8_t in_key;                          /* stay in `key`, where the topic can; else any key of the level */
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
/* 0 when there is nothing (left) to ask */
int quiz_next(question_t *q, const progress_t *p, const ask_t *a, asked_t *k, uint32_t *rng);
void quiz_done(asked_t *k, const question_t *q, int correct);
uint32_t quiz_rnd(uint32_t *rng, uint32_t n);    /* 0..n-1 */
void quiz_heard(const question_t *q, char out[40]);   /* once it is answered: the notes of an ear question, the scale of steps played */
void quiz_score(const question_t *q, progress_t *p, int correct);

/* An answer played on the keys, note by note */
typedef struct { uint16_t got; uint8_t at, wrong; } answer_t;
enum { ANS_MORE, ANS_WRONG, ANS_DONE };
int answer_note(answer_t *a, const question_t *q, int midi);
