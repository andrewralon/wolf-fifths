/* SPDX-License-Identifier: MPL-2.0 */
/* The course of a quiz: asking, answering, the score, the history, and when to move on. No platform code: the caller
 * passes the time in milliseconds and the player's actions, and after each call does what `out` asks for. */
#pragma once
#include "quiz.h"
#include "study.h"

enum { QS_ASK, QS_RIGHT, QS_WRONG };

/* flow_t.out: to do now, in this order. The caller clears it */
enum {
    FLOW_DRAW = 1,                                  /* something changed */
    FLOW_STOP = 2,                                  /* silence what is playing */
    FLOW_BACK = 4,                                  /* a question from the history is shown */
    FLOW_HEAR = 8,                                  /* play the question's notes */
    FLOW_SCORED = 16,                               /* the progress changed: save it some time */
    FLOW_ASK = 32,                                  /* read the question out */
    FLOW_VERDICT = 64,                              /* say how it went */
    FLOW_WON = 128                                  /* celebrate: a set is finished (`won`) */
};

/* a question answered, as it was left */
typedef struct { question_t q; answer_t a; uint8_t live, state, pick, chosen, missed, shown, won; } card_t;
#define HIST_N 32u
/* the end of a set: all of its places are filled */
enum { WON_NOT, WON_ALL };

typedef struct {
    question_t q;
    answer_t a;
    uint8_t live, state, pick, chosen, missed, shown;   /* missed: scored wrong already; shown: the answer given up */
    uint8_t won, pun;                               /* WON_*, instead of a question (live 0): PUNS[pun] */
    int16_t won_n;                                  /* how many questions that was */
    int8_t drill;                                   /* -1 every topic of `topics`, else one */
    uint16_t done, right;
    int16_t bad_key;                                /* the last wrong note, shown a moment; -1 none */
    uint32_t bad_until, hear_at;
    uint8_t ear, level, topics;                     /* the caller sets level and topics, */
    uint8_t in_key; mkey_t key;                     /* whether to stay in a key and which, */
    int8_t lesson; uint8_t goal;                    /* and for a lesson its scale and how many to get right (by ear it is PLACES); -1 none */
    asked_t asked;                                  /* what isn't asked again, and what is */
    places_t set;                                   /* the set being asked: its places, which are filled, its level and key. None */
    uint32_t filled;                                /* (n 0) by ear and in a lesson, which count `goal` right answers */
    uint8_t set_level; mkey_t set_key;
    int8_t last;                                    /* the key of the last place filled, as in the progress; -1 none yet */
    uint8_t out;                                    /* FLOW_* */
    uint32_t rng;                                   /* the caller may stir it */
    progress_t *prog;
    card_t hist[HIST_N];                            /* since the quiz was entered, and after them the one being asked */
    uint32_t hist_n, hist_at;                       /* how many; the one on the screen (hist_n > 0) */
} flow_t;

void flow_init(flow_t *f, progress_t *prog);
void flow_start(flow_t *f, int ear, uint32_t now);  /* enter the quiz, or the ear quiz: the count and history begin again */
void flow_tick(flow_t *f, uint32_t now);            /* often, while in it */
void flow_new(flow_t *f, uint32_t now);             /* another question */
/* after a change of the settings: another question at once (ASKS_NEW), or only when nothing is answered yet (ASKS_NEXT), else
 * the question stays and the change is for the next one. 1: there is another question */
enum { ASKS_NOT, ASKS_NEW, ASKS_NEXT };
int flow_changed(flow_t *f, int asks, uint32_t now);
void flow_restart(flow_t *f, uint32_t now);         /* a new count, and a set: the one in `key`, or else of a key not finished yet */
void flow_drill(flow_t *f, int e, uint32_t now);    /* turn to another topic the level has questions about */
void flow_topic(flow_t *f, int topic, uint32_t now); /* to this one; -1 all, and when the level has none about it */
void flow_history(flow_t *f, int e, uint32_t now);  /* back (e < 0) or forward */
void flow_enter(flow_t *f, uint32_t now);           /* send the choice; once answered, go on; at the end, start over */
int flow_turn(flow_t *f, int e);                    /* move the choice; 0 when there is none to make */
void flow_pick(flow_t *f, int i);     /* answer with choice i */
void flow_note(flow_t *f, int midi, uint32_t now);  /* a note played */
void flow_reveal(flow_t *f);          /* give up, where flow_can_reveal */
int flow_can_back(const flow_t *f);                 /* there is an earlier question to show */
int flow_can_enter(const flow_t *f);                /* flow_enter() does something: a choice to send, or on to the next */

int flow_choosing(const flow_t *f);                 /* a question with choices, not answered yet */
int flow_can_reveal(const flow_t *f);               /* only where it is played on the keys, and only after a miss */
int flow_in_history(const flow_t *f);
uint32_t flow_answered(const flow_t *f);            /* how many questions the history has */

/* what to show */
const char *flow_prompt(const flow_t *f);
const char *flow_won_aside(const flow_t *f, int right);    /* a celebration's small words, left and right of the logo, or "" */
const char *flow_won_note(const flow_t *f);         /* under the score: that it was practice only, or "" */
int flow_last_key(const flow_t *f);                 /* where the progress begins: the key last answered in, else the player's */
void flow_detail(const flow_t *f, char out[40]);    /* the line under it; by ear, once it is answered, what it was */
const char *flow_said(const flow_t *f);             /* under a question played on the keys: how it goes */
int flow_places(const flow_t *f, int *all);         /* how far the set is: places filled, of how many */
int flow_in_a_key(const flow_t *f);                 /* whether to show the key: set_key */
const char *flow_go_on(const flow_t *f);            /* after a celebration, what ENTER does: "NEXT KEY" */
void flow_won_what(const flow_t *f, char out[48]);  /* a celebration: "SCALES, LEVEL 2" */
void flow_won_score(const flow_t *f, char out[48]); /* "ALL 13 DONE.  SCORE 12/13" */
/* the keys to have in reach, as MIDI notes: from the lowest note on, so that it can be played upwards. Where that would give
 * the answer away, C and up */
void flow_range(const flow_t *f, uint8_t from_to[2]);
int flow_start_key(const flow_t *f);                /* the key a scale is played from, lit while it is asked; -1 none */
int flow_hear(const flow_t *f, sound_t out[PLAY_MAX]);  /* the question's notes, with their times; returns how many */
