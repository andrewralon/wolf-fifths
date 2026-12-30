/* SPDX-License-Identifier: MPL-2.0 */
/* The course of a quiz: asking, answering, the score, the history, and when to move on. No platform code: the caller
 * passes the time in milliseconds and the player's actions, and after each call does what `out` asks for. */
#pragma once
#include "quiz.h"

enum { QS_ASK, QS_RIGHT, QS_WRONG };

/* flow_t.out: to do now, in this order. The caller clears it */
enum {
    FLOW_DRAW = 1,                                  /* something changed */
    FLOW_STOP = 2,                                  /* silence what is playing */
    FLOW_BACK = 4,                                  /* a question from the history is shown */
    FLOW_HEAR = 8,                                  /* play the question's notes */
    FLOW_SCORED = 16,                               /* the progress changed: save it some time */
    FLOW_ASK = 32,                                  /* read the question out */
    FLOW_VERDICT = 64                               /* say how it went */
};

/* a question answered, as it was left */
typedef struct { question_t q; answer_t a; uint8_t live, state, pick, chosen, missed, shown; } card_t;
#define HIST_N 32u

typedef struct {
    question_t q;
    answer_t a;
    uint8_t live, state, pick, chosen, missed, shown;   /* missed: scored wrong already; shown: the answer given up */
    int8_t drill;                                   /* -1 every topic of `topics`, else one */
    uint16_t done, right;
    int16_t bad_key;                                /* the last wrong note, shown a moment; -1 none */
    uint32_t bad_until, next_at, hear_at;
    uint8_t ear, level, topics;                     /* the caller sets level and topics */
    uint8_t out;                                    /* FLOW_* */
    uint32_t rng;                                   /* the caller may stir it */
    progress_t *prog;
    card_t hist[HIST_N];                            /* since the quiz was entered, and after them the one being asked */
    uint32_t hist_n, hist_at;                       /* how many; the one on the screen (hist_n > 0) */
} flow_t;

void flow_init(flow_t *f, progress_t *prog);
void flow_start(flow_t *f, int ear, uint32_t now);  /* enter the quiz, or the ear quiz: the count and history begin again */
void flow_tick(flow_t *f, uint32_t now, int hold);  /* often, while in it; hold: do not go on to the next question */
void flow_new(flow_t *f, uint32_t now);             /* another question */
void flow_drill(flow_t *f, int e, uint32_t now);    /* turn to another topic */
void flow_history(flow_t *f, int e, uint32_t now);  /* back (e < 0) or forward */
void flow_enter(flow_t *f, uint32_t now);           /* send the choice; once answered, go on */
int flow_turn(flow_t *f, int e);                    /* move the choice; 0 when there is none to make */
void flow_pick(flow_t *f, int i, uint32_t now);     /* answer with choice i */
void flow_note(flow_t *f, int midi, uint32_t now);  /* a note played */
void flow_reveal(flow_t *f, uint32_t now);          /* give up, where flow_can_reveal */
void flow_resume(flow_t *f, uint32_t now);          /* after a hold: the moment before the next question starts over */

int flow_choosing(const flow_t *f);                 /* four choices, not answered yet */
int flow_can_reveal(const flow_t *f);               /* only where it is played on the keys, and only after a miss */
int flow_in_history(const flow_t *f);
uint32_t flow_answered(const flow_t *f);            /* how many questions the history has */
