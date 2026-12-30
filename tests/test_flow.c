/* SPDX-License-Identifier: MPL-2.0 */
/* The course of a quiz, without a screen or a synth: what a web page or a phone would call. */
#include <stdio.h>
#include <string.h>
#include "../src/core/flow.h"
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static flow_t f;
static progress_t prog;
static uint32_t now;
static unsigned took(void) { unsigned o = f.out; f.out = 0; return o; }
static void begin(int ear, int level, unsigned topics)
{
    progress_reset(&prog);
    flow_init(&f, &prog);
    f.level = (uint8_t)level;
    f.topics = (uint8_t)topics;
    f.rng = 7;
    now = 1000;
    flow_start(&f, ear, now);
}
static void to(int answer) { int i; for (i = 0; i < 500 && f.q.answer != answer; i++) flow_new(&f, now += 7); took(); }
static int wrong_note(void)
{
    int i;
    for (i = 0; i < 12; i++) if (f.q.ordered ? f.q.seq[f.a.at] != i : !(f.q.mask >> i & 1u)) return 60 + i;
    return -1;
}
static void play_right(void)
{
    int i;
    if (f.q.ordered) while (f.state == QS_ASK) flow_note(&f, 60 + f.q.seq[f.a.at], now);
    else for (i = 0; i < 12; i++) if (f.q.mask >> i & 1u) flow_note(&f, 60 + i, now);
}

int main(void)
{
    question_t was;
    unsigned o, i;

    /* a right choice: counted, and the next question comes by itself 1.5 s later, unless held */
    begin(0, 1, 63);
    o = took();
    CHECK(f.live && f.state == QS_ASK && f.hist_n == 1 && !flow_answered(&f), "a question is asked");
    CHECK(o & FLOW_ASK && o & FLOW_DRAW && !(o & FLOW_HEAR), "read out, not played: %u", o);
    to(A_CHOICE);
    was = f.q;
    flow_pick(&f, f.q.right, now);
    o = took();
    CHECK(f.state == QS_RIGHT && f.done == 1 && f.right == 1 && prog.streak == 1, "right");
    CHECK(o & FLOW_SCORED && o & FLOW_VERDICT && o & FLOW_STOP && !(o & FLOW_HEAR), "right: %u", o);
    flow_pick(&f, f.q.right, now);
    CHECK(f.done == 1 && !took(), "answered once only");
    flow_tick(&f, now + 1499, 0);
    CHECK(!took() && f.state == QS_RIGHT, "it stays a moment");
    flow_tick(&f, now + 1500, 1);
    CHECK(!took() && f.state == QS_RIGHT, "held");
    flow_resume(&f, now += 5000);
    flow_tick(&f, now + 1499, 0);
    CHECK(f.state == QS_RIGHT, "after a hold the moment starts over");
    flow_tick(&f, now += 1500, 0);
    CHECK(f.state == QS_ASK && took() & FLOW_ASK && f.hist_n == 2 && flow_answered(&f) == 1, "on to the next");

    /* the history: back to it as it was left, and forward to the question being asked */
    {
        question_t asked = f.q;
        flow_history(&f, -1, now);
        CHECK(!memcmp(&was, &f.q, sizeof was) && f.state == QS_RIGHT && flow_in_history(&f), "back");
        CHECK(took() & FLOW_BACK, "back is said");
        flow_history(&f, -1, now);
        CHECK(!took(), "nothing before the first");
        flow_tick(&f, now += 60000, 0);
        CHECK(flow_in_history(&f), "the history waits");
        flow_enter(&f, now);
        CHECK(!memcmp(&asked, &f.q, sizeof was) && f.state == QS_ASK && !flow_in_history(&f), "enter: to the question");
        CHECK(f.done == 1, "looking back counts nothing");
    }

    /* a wrong choice: the answer is played, and it waits for the player */
    to(A_CHOICE);
    CHECK(flow_turn(&f, f.q.right + 1 - f.pick), "the choice moves");
    flow_enter(&f, now);
    o = took();
    CHECK(f.state == QS_WRONG && f.chosen == (f.q.right + 1) % 4 && f.done == 2 && f.right == 1, "wrong");
    CHECK(o & FLOW_HEAR && o & FLOW_VERDICT, "wrong: %u", o);
    CHECK(!prog.streak && !flow_turn(&f, 1), "no streak, no second choice");
    flow_tick(&f, now += 60000, 0);
    CHECK(f.state == QS_WRONG, "a miss waits");
    flow_enter(&f, now);
    CHECK(f.state == QS_ASK, "enter goes on");

    /* played on the keys: a slip counts once, then the answer may be shown; or found after all */
    to(A_PLAY);
    flow_reveal(&f, now);
    CHECK(f.state == QS_ASK && !flow_can_reveal(&f) && !took(), "nothing shown before a try");
    flow_note(&f, wrong_note(), now);
    CHECK(f.missed && f.done == 3 && f.bad_key >= 60 && took() & FLOW_SCORED, "a slip");
    flow_note(&f, wrong_note(), now);
    CHECK(f.done == 3 && !(took() & FLOW_SCORED), "counted once");
    flow_tick(&f, now + 899, 0);
    CHECK(f.bad_key >= 0, "the wrong note shows a moment");
    flow_tick(&f, now + 900, 0);
    CHECK(f.bad_key < 0 && took() == FLOW_DRAW, "and goes");
    CHECK(flow_can_reveal(&f), "now it can be shown");
    flow_reveal(&f, now);
    CHECK(f.shown && f.state == QS_WRONG && took() & FLOW_HEAR && f.done == 3, "shown");
    flow_new(&f, now += 7);
    to(A_PLAY);
    flow_note(&f, wrong_note(), now);
    play_right();
    CHECK(f.state == QS_WRONG && !f.shown && f.done == 4 && f.right == 1, "found it, with a slip");
    flow_new(&f, now += 7);
    to(A_PLAY);
    play_right();
    CHECK(f.state == QS_RIGHT && f.right == 2, "played right");

    /* an unanswered question is replaced; one left after a slip is history */
    flow_new(&f, now += 7);
    i = f.hist_n;
    flow_new(&f, now += 7);
    CHECK(f.hist_n == i, "unanswered: replaced");
    to(A_PLAY);
    flow_note(&f, wrong_note(), now);
    flow_new(&f, now += 7);
    CHECK(f.hist_n == i + 1 && flow_answered(&f) == i, "left after a slip: kept");

    /* the history holds 31 answered ones and the one being asked */
    for (i = 0; i < 100; i++) {
        if (f.q.answer == A_CHOICE) flow_pick(&f, f.q.right, now); else play_right();
        CHECK(f.state == QS_RIGHT, "question %u", i);
        flow_enter(&f, now += 7);
    }
    for (i = 0; i < 100; i++) { uint32_t at = f.hist_at; flow_history(&f, -1, now); if (at == f.hist_at) break; CHECK(f.state != QS_ASK, "answered"); }
    CHECK(i == HIST_N - 1u, "history of %u", i);

    /* by ear: it plays at once; in the history once the knob rests; only its own topics */
    begin(0, 3, 63);
    for (i = 0; i < T_N; i++) { flow_drill(&f, 1, now += 7); CHECK(f.drill == (int)i && f.q.topic == i, "topic %u", i); }
    flow_start(&f, 1, now);
    CHECK(f.drill == -1 && f.q.form == Q_EAR && took() & FLOW_HEAR, "the ear quiz");
    flow_pick(&f, f.q.right, now);
    flow_enter(&f, now);
    took();
    flow_history(&f, -1, now);
    CHECK(!(took() & FLOW_HEAR), "not while the knob turns");
    flow_tick(&f, now + 349, 0);
    CHECK(!took(), "not yet");
    flow_tick(&f, now + 350, 0);
    CHECK(took() & FLOW_HEAR, "at rest it plays");
    for (i = 0; i <= T_SCALE; i++) flow_drill(&f, 1, now += 7);
    CHECK(f.drill == T_SCALE, "the last ear topic");
    flow_drill(&f, 1, now += 7);
    CHECK(f.drill == -1, "then all");

    /* nothing to ask: no question, and nothing answers it */
    begin(1, 1, 1u << T_DIATONIC);
    o = took();
    CHECK(!f.live && !(o & (FLOW_ASK | FLOW_HEAR)) && o & FLOW_DRAW, "no ear topics");
    flow_pick(&f, 0, now);
    flow_note(&f, 60, now);
    flow_reveal(&f, now);
    CHECK(!f.done && f.state == QS_ASK, "nothing counted");

    printf("flow: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
