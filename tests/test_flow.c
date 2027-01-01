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

static void answer(int ok)
{
    if (f.q.answer == A_CHOICE) flow_pick(&f, (f.q.right + !ok) % 4, now);
    else if (ok) play_right();
    else { flow_note(&f, wrong_note(), now); flow_reveal(&f, now); }
    flow_enter(&f, now += 7);
}
/* a whole set: nothing answered right comes back, everything missed does, and the end is the end */
static void whole_set(int ear, int level, int drill, int in_key, int lesson)
{
    static uint8_t right[T_N][ITEMS_MAX][64];
    static struct { int t, i, v; unsigned at; } miss[4000];
    unsigned asked = 0, missed = 0, j, all = 0;
    char what[80];
    snprintf(what, sizeof what, "ear %d level %d topic %d key %d lesson %d", ear, level, drill, in_key, lesson);
    progress_reset(&prog); flow_init(&f, &prog);
    memset(right, 0, sizeof right);
    f.level = (uint8_t)level; f.topics = 63; f.rng = (uint32_t)(level * 77 + drill + 5); f.drill = (int8_t)drill;
    f.in_key = (uint8_t)in_key; f.key = key_make(-3, 1); f.lesson = (int8_t)lesson; f.goal = lesson >= 0 ? 4 : 0;
    now = 1000;
    flow_start(&f, ear, now);
    while (asked < 9000) {
        uint8_t *r = &right[f.q.topic][f.q.item][f.q.variant];
        int ok = asked % 5 != 2;
        if (f.won == WON_TOPIC) { CHECK(drill < 0 && lesson < 0 && f.won_topic >= 0, "%s: a topic", what); flow_enter(&f, now += 7); continue; }
        if (f.won) break;
        CHECK(f.live && !*r, "%s: asked again after a right answer: %s", what, f.q.prompt[0]);
        for (j = 0; j < missed; j++) if (miss[j].t == f.q.topic && miss[j].i == f.q.item && miss[j].v == f.q.variant && miss[j].at) {
            CHECK(asked - miss[j].at >= AGAIN_AFTER || quiz_left(&(ask_t){(uint8_t)(drill < 0 ? 63 : 1 << drill), f.level, f.ear, f.in_key, f.key, f.lesson}, &f.asked, drill < 0 ? 63u : 1u << drill, 0) <= (int)AGAIN_AFTER,
                  "%s: a miss came back at once", what);
            miss[j].at = 0; }
        if (ok) *r = 1, all++;
        else { miss[missed].t = f.q.topic; miss[missed].i = f.q.item; miss[missed].v = f.q.variant; miss[missed++].at = asked + (asked == 0); }
        answer(ok);
        asked++;
    }
    CHECK(f.won == WON_ALL && !f.live && f.pun < 8, "%s: finished after %u", what, asked);
    CHECK(all == (unsigned)f.won_n && f.done == asked && f.right == all, "%s: %u right of %d", what, all, f.won_n);
    if (lesson < 0) for (j = 0; j < missed; j++) CHECK(!miss[j].at, "%s: a miss never came back", what);
    took();
    flow_tick(&f, now += 600000, 0);
    CHECK(f.won == WON_ALL && !took(), "%s: it doesn't start over by itself", what);
    flow_history(&f, -1, now); CHECK(!f.won && f.state != QS_ASK, "%s: the history is still there", what);
    flow_history(&f, 1, now); CHECK(f.won == WON_ALL, "%s: and back", what);
    flow_enter(&f, now += 7);
    CHECK(f.live && !f.won && !f.done && f.hist_n == 1 && took() & FLOW_ASK, "%s: over again", what);
}

int main(void)
{
    for (int lv = 1; lv <= 3; lv++) for (int d = -1; d < T_N; d++) for (int k = 0; k < 2; k++) {
        whole_set(0, lv, d, k, -1);
        if (d <= T_SCALE) whole_set(1, lv, d, k, -1);
    }
    whole_set(0, 1, -1, 0, 4);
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

    /* QUIZ KEYS: the question stays once anything is answered; before that there is another. Another level: always */
    flow_new(&f, now += 7);
    i = f.hist_n;
    took();
    { question_t q = f.q;
      CHECK(!flow_changed(&f, ASKS_NEXT, now += 7) && !memcmp(&q, &f.q, sizeof q) && f.hist_n == i && !took(), "under way: it stays"); }
    CHECK(!flow_changed(&f, ASKS_NOT, now += 7) && flow_changed(&f, ASKS_NEW, now += 7) && f.hist_n == i && took() & FLOW_ASK, "a level");
    { flow_t g = f;
      flow_start(&f, 0, now += 7);
      CHECK(flow_changed(&f, ASKS_NEXT, now += 7) && f.hist_n == 1, "nothing answered: at once");
      to(A_PLAY);
      flow_note(&f, wrong_note(), now);
      CHECK(!flow_changed(&f, ASKS_NEXT, now += 7) && f.missed, "after a slip it stays");
      f = g; }

    /* an unanswered question is replaced; one left after a slip is history */
    flow_new(&f, now += 7);
    i = f.hist_n;
    flow_new(&f, now += 7);
    CHECK(f.hist_n == i, "unanswered: replaced");
    to(A_PLAY);
    flow_note(&f, wrong_note(), now);
    flow_new(&f, now += 7);
    CHECK(f.hist_n == i + 1 && flow_answered(&f) == i, "left after a slip: kept");
    f.level = 3;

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
