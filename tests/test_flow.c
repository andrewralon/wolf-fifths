/* SPDX-License-Identifier: MPL-2.0 */
/* The course of a quiz, without a screen or a synth: what a web page or a phone would call. */
#include <stdio.h>
#include <string.h>
#include "../src/core/flow.h"
#include "../src/core/common.h"
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

#define ALL ((1u << T_N) - 1u)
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
    if (f.q.answer == A_CHOICE) flow_pick(&f, (f.q.right + !ok) % f.q.choice_n);
    else if (ok) play_right();
    else { flow_note(&f, wrong_note(), now); flow_reveal(&f); }
    flow_enter(&f, now += 7);
}
static int few_left(int drill)
{
    ask_t a = {(uint8_t)(f.lesson >= 0 ? 1u << T_SCALE | 1u << T_STEPS : drill < 0 ? ALL : 1u << drill), f.level, f.ear, (uint8_t)(f.in_key && f.lesson < 0), f.key, f.lesson};
    return quiz_left(&a, &f.asked, a.topics, 0);
}
/* a whole set: nothing answered right comes back, everything missed does, and the end is the end */
static void whole_set(int ear, int level, int drill, int in_key, int lesson)
{
    static uint8_t right[T_N][ITEMS_MAX][64];
    static struct { int t, i, v; unsigned at; } miss[4000];
    unsigned asked = 0, missed = 0, j, all = 0; int places;
    char what[80];
    snprintf(what, sizeof what, "ear %d level %d topic %d key %d lesson %d", ear, level, drill, in_key, lesson);
    progress_reset(&prog); flow_init(&f, &prog);
    memset(right, 0, sizeof right);
    f.level = (uint8_t)level; f.topics = ALL; f.rng = (uint32_t)(level * 77 + drill + 5); f.drill = (int8_t)drill;
    f.in_key = (uint8_t)in_key; f.key = key_make(-3, 1); f.lesson = (int8_t)lesson; f.goal = lesson >= 0 ? 4 : 0;
    now = 1000;
    flow_start(&f, ear, now);
    flow_places(&f, &places);
    CHECK(f.drill == drill && places > 0 && places <= (lesson >= 0 ? 4 : PLACES) && (drill >= 0 || ear || lesson >= 0 || places == PLACES), "%s: %d places", what, places);
    while (asked < 9000) {
        uint8_t *r = &right[f.q.topic][f.q.item][f.q.variant];
        int ok = asked % 5 != 2;
        if (f.won) break;
        CHECK(f.live && !*r, "%s: asked again after a right answer: %s", what, f.q.prompt[0]);
        for (j = 0; j < missed; j++) if (miss[j].t == f.q.topic && miss[j].i == f.q.item && miss[j].v == f.q.variant && miss[j].at) {
            CHECK(asked - miss[j].at >= AGAIN_AFTER || (f.set.n ? places - flow_places(&f, &places) : few_left(drill)) <= (int)AGAIN_AFTER,
                  "%s: a miss came back at once", what);
            miss[j].at = 0; }
        if (ok) *r = 1, all++;
        else { miss[missed].t = f.q.topic; miss[missed].i = f.q.item; miss[missed].v = f.q.variant; miss[missed++].at = asked + (asked == 0); }
        answer(ok);
        asked++;
    }
    CHECK(f.won == WON_ALL && !f.live && f.pun < PUN_N, "%s: finished after %u", what, asked);
    CHECK(all == (unsigned)f.won_n && f.done == asked && f.right == all, "%s: %u right of %d", what, all, f.won_n);
    CHECK(ear || lesson >= 0 || drill >= 0 || progress_set(&prog, level, progress_key_at(f.set_key)) == PLACES, "%s: kept", what);
    if (!ear && lesson < 0) for (j = 0; j < missed; j++) CHECK(!miss[j].at, "%s: a miss never came back", what);
    took();
    flow_tick(&f, now += 600000);
    CHECK(f.won == WON_ALL && !took(), "%s: it doesn't start over by itself", what);
    flow_history(&f, -1, now); CHECK(!f.won && f.state != QS_ASK, "%s: the history is still there", what);
    flow_history(&f, 1, now); CHECK(f.won == WON_ALL, "%s: and back", what);
    flow_enter(&f, now += 7);
    CHECK(f.live && !f.won && !f.done && f.hist_n == 1 && took() & FLOW_ASK, "%s: over again", what);
}

/* the sets: what is right is kept, for the next visit too; on to another key; over again in one's own; a topic counts toward its set */
static void sets(void)
{
    int all, i, n;
    mkey_t k;
    char t[48];
    begin(0, 1, ALL);
    for (i = 0; i < 12; i++) answer(1);
    k = f.set_key;
    CHECK(!key_sig(k), "the first key is an easy one: %d", key_sig(k));
    CHECK(flow_places(&f, &all) == 12 && all == PLACES && progress_set(&prog, 1, progress_key_at(k)) == 12, "12 of 20");
    CHECK(!flow_changed(&f, ASKS_NEXT, now += 7), "another key setting waits");
    flow_start(&f, 1, now += 7);
    CHECK(!flow_places(&f, &all) && all == PLACES && !flow_in_a_key(&f), "by ear it counts from nothing");
    answer(1);
    CHECK(progress_percent(&prog, 0) == 1 && progress_set(&prog, 1, progress_key_at(k)) == 12, "and not toward the sets");
    flow_start(&f, 0, now += 7);
    CHECK(flow_places(&f, &all) == 12 && f.set_key.tonic == k.tonic && f.set_key.minor == k.minor && !f.done, "back to the set begun");
    answer(0);
    CHECK(flow_places(&f, &all) == 12, "a miss fills nothing");
    while (!f.won) answer(1);
    flow_won_what(&f, t);
    CHECK(strstr(t, ", LEVEL 1") && !strcmp(flow_go_on(&f), SAID_NEXT_KEY) && f.done == 9 && f.right == 8, "%s", t);
    flow_enter(&f, now += 7);
    CHECK(!flow_places(&f, &all) && progress_key_at(f.set_key) != progress_key_at(k), "on to another key");
    f.level = 2;
    CHECK(flow_changed(&f, ASKS_NEW, now += 7) && f.set_level == 2 && !flow_places(&f, &all), "another level, another set");
    /* every key in turn, each once */
    begin(0, 4, ALL);
    for (n = 0; n < KEY_N; n++) { while (!f.won) answer(1); CHECK(progress_percent(&prog, 4) == ((n + 1) * 100 + KEY_N - 1) / KEY_N, "%d keys: %d", n + 1, progress_percent(&prog, 4)); flow_enter(&f, now += 7); }
    CHECK(f.live && !flow_places(&f, &all), "all done: practice");
    answer(0); answer(0);
    CHECK(progress_percent(&prog, 4) == 100, "takes nothing away");
    /* a topic that finishes its set: then it is another key's turn */
    begin(0, 3, ALL);
    k = f.set_key;
    for (i = 0; i < T_N; i++) if (topic_asked(i, 3, 0)) { CHECK(progress_key_at(f.set_key) == progress_key_at(k), "the same set"); flow_topic(&f, i, now += 7); while (!f.won) answer(1); }
    CHECK(progress_set(&prog, 3, progress_key_at(k)) == PLACES, "by its topics");
    flow_topic(&f, -1, now += 7);
    CHECK(progress_key_at(f.set_key) != progress_key_at(k) && !flow_places(&f, &all) && f.live, "on to another");
    /* one's own key: over again. The key of a set stays though the setting changes */
    progress_reset(&prog); flow_init(&f, &prog);
    f.level = 3; f.topics = ALL; f.in_key = 1; f.key = key_make(-1, 1); flow_start(&f, 0, now += 7);
    CHECK(f.set_key.tonic == f.key.tonic && f.set_key.minor, "one's own key");
    flow_drill(&f, 1, now += 7);
    CHECK(f.drill == T_CHORD && f.q.topic == T_CHORD, "only topics the level has: %d", f.drill);
    flow_places(&f, &n);
    answer(1); answer(1);
    flow_topic(&f, T_KEYSIG, now += 7);
    CHECK(f.drill == -1 && flow_places(&f, &all) == 2 && all == PLACES && n < PLACES, "a topic counts toward its set");
    while (!f.won) answer(1);
    CHECK(!strcmp(flow_go_on(&f), SAID_OVER), "start over");
    flow_enter(&f, now += 7);
    CHECK(f.live && !flow_places(&f, &all) && f.set_key.tonic == f.key.tonic, "in the same key");
}

int main(void)
{
    for (int lv = 1; lv <= LEVEL_N; lv++) for (int d = -1; d < T_N; d++) for (int k = 0; k < 2; k++) {
        if (d < 0 || topic_asked(d, lv, 0)) whole_set(0, lv, d, k, -1);
        if (d < 0 || topic_asked(d, lv, 1)) whole_set(1, lv, d, k, -1);
    }
    sets();
    whole_set(0, 1, -1, 0, 4);
    question_t was;
    unsigned o, i;

    /* a right choice: counted, and it stays until the player goes on */
    begin(0, 1, 63);
    o = took();
    CHECK(f.live && f.state == QS_ASK && f.hist_n == 1 && !flow_answered(&f), "a question is asked");
    CHECK(o & FLOW_ASK && o & FLOW_DRAW, "read out: %u", o);
    for (i = 0; i < 300; i++) {                 /* what is to be named from its notes plays as it is asked; nothing that would tell */
        flow_new(&f, now += 7);
        o = took();
        if (f.live) CHECK(!!(o & FLOW_HEAR) == (f.q.answer == A_CHOICE && f.q.topic != T_KEYSIG && f.q.topic != T_CIRCLE), "topic %d", f.q.topic);
    }
    begin(0, 1, 63);
    took();
    to(A_CHOICE);
    was = f.q;
    flow_pick(&f, f.q.right);
    o = took();
    CHECK(f.state == QS_RIGHT && f.done == 1 && f.right == 1 && prog.streak == 1, "right");
    CHECK(o & FLOW_SCORED && o & FLOW_VERDICT && o & FLOW_STOP && !(o & FLOW_HEAR), "right: %u", o);
    flow_pick(&f, f.q.right);
    CHECK(f.done == 1 && !took(), "answered once only");
    flow_tick(&f, now += 600000);
    CHECK(!took() && f.state == QS_RIGHT && flow_can_enter(&f), "it waits for the player");
    flow_enter(&f, now);
    CHECK(f.state == QS_ASK && took() & FLOW_ASK && f.hist_n == 2 && flow_answered(&f) == 1, "on to the next");

    /* the history: back to it as it was left, and forward to the question being asked */
    {
        question_t asked = f.q;
        flow_history(&f, -1, now);
        CHECK(!memcmp(&was, &f.q, sizeof was) && f.state == QS_RIGHT && flow_in_history(&f), "back");
        CHECK(took() & FLOW_BACK, "back is said");
        flow_history(&f, -1, now);
        CHECK(!took(), "nothing before the first");
        flow_tick(&f, now += 60000);
        CHECK(flow_in_history(&f), "the history waits");
        flow_enter(&f, now);
        CHECK(!memcmp(&asked, &f.q, sizeof was) && f.state == QS_ASK && !flow_in_history(&f), "enter: to the question");
        CHECK(f.done == 1, "looking back counts nothing");
    }

    /* a wrong choice: the answer is played, and it waits for the player */
    to(A_CHOICE);
    flow_pick(&f, f.q.choice_n);
    CHECK(f.state == QS_ASK, "a button without a choice does nothing");
    CHECK(flow_turn(&f, f.q.right + 1 - f.pick), "the choice moves");
    flow_enter(&f, now);
    o = took();
    CHECK(f.state == QS_WRONG && f.chosen == (f.q.right + 1) % f.q.choice_n && f.done == 2 && f.right == 1, "wrong");
    CHECK(o & FLOW_HEAR && o & FLOW_VERDICT, "wrong: %u", o);
    CHECK(!prog.streak && !flow_turn(&f, 1), "no streak, no second choice");
    flow_tick(&f, now += 60000);
    CHECK(f.state == QS_WRONG, "a miss waits");
    flow_enter(&f, now);
    CHECK(f.state == QS_ASK, "enter goes on");

    /* played on the keys: a slip counts once, then the answer may be shown; or found after all */
    to(A_PLAY);
    flow_reveal(&f);
    CHECK(f.state == QS_ASK && !flow_can_reveal(&f) && !took(), "nothing shown before a try");
    flow_note(&f, wrong_note(), now);
    CHECK(f.missed && f.done == 3 && f.bad_key >= 60 && took() & FLOW_SCORED, "a slip");
    flow_note(&f, wrong_note(), now);
    CHECK(f.done == 3 && !(took() & FLOW_SCORED), "counted once");
    flow_tick(&f, now + 899);
    CHECK(f.bad_key >= 0, "the wrong note shows a moment");
    flow_tick(&f, now + 900);
    CHECK(f.bad_key < 0 && took() == FLOW_DRAW, "and goes");
    CHECK(flow_can_reveal(&f), "now it can be shown");
    flow_reveal(&f);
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
        answer(0);                                  /* (so that the set doesn't end) */
        CHECK(f.live && f.state == QS_ASK, "question %u", i);
    }
    for (i = 0; i < 100; i++) { uint32_t at = f.hist_at; flow_history(&f, -1, now); if (at == f.hist_at) break; CHECK(f.state != QS_ASK, "answered"); }
    CHECK(i == HIST_N - 1u, "history of %u", i);

    /* by ear: it plays at once; in the history once the knob rests; only its own topics */
    begin(0, 3, 63);
    for (int lv = 1; lv <= LEVEL_N; lv++) {          /* (only the topics a level has) */
        f.level = (uint8_t)lv; flow_start(&f, 0, now);
        for (i = 0; i < T_N; i++) if (topic_asked((int)i, lv, 0)) { flow_drill(&f, 1, now += 7); CHECK(f.drill == (int)i && f.q.topic == i, "level %d topic %u", lv, i); }
        flow_drill(&f, 1, now += 7); CHECK(f.drill == -1, "then all");
        flow_drill(&f, -1, now += 7); flow_drill(&f, 1, now += 7); CHECK(f.drill == -1, "and back");
    }
    f.level = 2;
    flow_start(&f, 0, now += 7); flow_topic(&f, T_KEYSIG, now += 7); CHECK(f.drill == T_KEYSIG, "a topic that ear has not");
    flow_start(&f, 1, now);
    CHECK(f.drill == -1 && f.q.form == Q_EAR && took() & FLOW_HEAR, "the ear quiz");
    flow_pick(&f, f.q.right);
    flow_enter(&f, now);
    took();
    flow_history(&f, -1, now);
    CHECK(!(took() & FLOW_HEAR), "not while the knob turns");
    flow_tick(&f, now + 349);
    CHECK(!took(), "not yet");
    flow_tick(&f, now + 350);
    CHECK(took() & FLOW_HEAR, "at rest it plays");
    flow_drill(&f, -1, now += 7);
    CHECK(f.drill == T_SCALE, "the last ear topic");
    flow_drill(&f, 1, now += 7);
    CHECK(f.drill == -1, "then all");

    /* by ear a set is practice and says so; the progress begins on the key last answered in, in the quiz */
    { int last = flow_last_key(&f);
      for (i = 0; i < 99 && !f.won; i++) { flow_pick(&f, f.q.right); flow_enter(&f, now += 7); }
      CHECK(f.won && *flow_won_note(&f) && flow_last_key(&f) == last, "ear: a note, and no key");
      f.level = 4; flow_start(&f, 0, now += 7); CHECK(!*flow_won_note(&f) && flow_last_key(&f) == last, "nothing answered yet");
      to(A_CHOICE); flow_pick(&f, f.q.right); CHECK(flow_last_key(&f) == progress_key_at(f.set_key), "the set's key");
      f.level = 2; }
    /* nothing to ask: no question, and nothing answers it */
    begin(1, 1, 1u << T_DIATONIC);
    o = took();
    CHECK(!f.live && !(o & (FLOW_ASK | FLOW_HEAR)) && o & FLOW_DRAW, "no ear topics");
    flow_pick(&f, 0);
    flow_note(&f, 60, now);
    flow_reveal(&f);
    CHECK(!f.done && f.state == QS_ASK, "nothing counted");

    printf("flow: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
