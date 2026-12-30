/* SPDX-License-Identifier: MPL-2.0 */
/* The quizzes: what is asked, what counts as right, and what comes back sooner. */
#pragma once
#include "theory.h"

enum { T_INTERVAL, T_CHORD, T_SCALE, T_KEYSIG, T_CIRCLE, T_DIATONIC, T_N };   /* topics */
enum { A_PLAY, A_CHOICE };                   /* answered on the keys, or from four choices */
enum { Q_BUILD, Q_NAME, Q_EAR };             /* play it; name it from its notes; name it from its sound */

typedef struct {
    uint8_t topic, form, answer;             /* T_*, Q_*, A_* */
    uint8_t item, sub;                       /* what is practised (the review box); a further detail (a degree) */
    note_t root;
    char prompt[2][28];
    uint16_t mask;                           /* A_PLAY: the pitch classes wanted */
    uint8_t ordered, seq_n, seq[TH_MAX + 1]; /* a scale is played in order: the pitch classes in turn */
    char choice[4][20];                      /* A_CHOICE */
    uint8_t right;
    uint8_t want_n; note_t want[TH_MAX + 1]; /* A_PLAY: the notes wanted, spelled, in order */
    uint8_t midi_n, midi[TH_MAX + 1];        /* how it sounds: for the ear quiz and the reveal */
} question_t;

#define ITEMS_MAX 24
#define QUIZ_VERSION 1u
typedef struct {                             /* saved */
    uint32_t version;
    uint8_t box[T_N][ITEMS_MAX];             /* 0 new or missed .. 4 known */
    uint8_t miss[T_N][ITEMS_MAX];            /* times missed, fading as it is answered right */
    uint16_t seen[T_N], hit[T_N];
    uint16_t streak, best;
} progress_t;

void progress_reset(progress_t *p);
int progress_valid(const progress_t *p);
int topic_items(int topic, int level);       /* how many items the level brings (they come first in the item order) */
int topic_item(int topic, int level, int i); /* the i-th one's item number */

void item_name(int topic, int item, char *out);   /* for the review list; out: 20 bytes */
int weakest(const progress_t *p, int rank, int *topic, int *item);   /* the most missed; 0 none */

/* topics: bit T_*; ear: the ear quiz. 0 when the topics chosen have nothing to ask */
int quiz_next(question_t *q, const progress_t *p, uint32_t topics, int level, int ear, uint32_t *rng);
void quiz_heard(const question_t *q, char out[40]);   /* the notes of an ear question, for once it is answered */
void quiz_score(const question_t *q, progress_t *p, int correct);

/* An answer played on the keys, note by note */
typedef struct { uint16_t got; uint8_t at, wrong; } answer_t;
enum { ANS_MORE, ANS_WRONG, ANS_DONE };
int answer_note(answer_t *a, const question_t *q, int midi);
