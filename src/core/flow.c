/* SPDX-License-Identifier: MPL-2.0 */
#include "flow.h"
#include "common.h"

#define BAD_MS 900u                                 /* a wrong note is shown this long */
#define REST_MS 350u                                /* the history's questions sound once the knob rests */

static int around(int v, int n) { v %= n; return v < 0 ? v + n : v; }

int flow_choosing(const flow_t *f) { return f->live && f->q.answer == A_CHOICE && f->state == QS_ASK; }
int flow_can_reveal(const flow_t *f) { return f->live && f->q.answer == A_PLAY && f->state == QS_ASK && f->missed; }
int flow_in_history(const flow_t *f) { return f->hist_at + 1u < f->hist_n; }
uint32_t flow_answered(const flow_t *f)
{
    return f->hist_n ? f->hist_n - (f->hist[(f->hist_n - 1u) % HIST_N].state == QS_ASK) : 0;
}

void flow_init(flow_t *f, progress_t *prog)
{
    uint32_t i;
    for (i = 0; i < sizeof *f; i++)
        ((uint8_t *)f)[i] = 0;
    f->prog = prog;
    f->drill = -1;
    f->lesson = -1;
    f->bad_key = -1;
    f->last = -1;
}

/* it plays as it is shown: by ear, and what is to be named from its notes or its steps. Not a key's name or signature, whose chord
 * would be the answer, nor what is to be played */
static int heard(const question_t *q)
{
    return q->form == Q_EAR || (q->answer == A_CHOICE && (q->topic <= T_SCALE || q->topic == T_STEPS));
}
int flow_can_back(const flow_t *f) { return f->hist_at && f->hist_n - f->hist_at < HIST_N; }
int flow_can_enter(const flow_t *f) { return flow_choosing(f) || f->won || flow_in_history(f) || (f->live && f->state != QS_ASK); }

static void card_keep(flow_t *f)
{
    card_t *c = &f->hist[f->hist_at % HIST_N];
    c->q = f->q;
    c->a = f->a;
    c->live = f->live;
    c->state = f->state;
    c->pick = f->pick;
    c->chosen = f->chosen;
    c->missed = f->missed;
    c->shown = f->shown;
    c->won = f->won;
}
static void card_show(flow_t *f, uint32_t at, uint32_t now)
{
    const card_t *c = &f->hist[at % HIST_N];
    card_keep(f);
    f->hist_at = at;
    f->q = c->q;
    f->a = c->a;
    f->live = c->live;
    f->state = c->state;
    f->pick = c->pick;
    f->chosen = c->chosen;
    f->missed = c->missed;
    f->shown = c->shown;
    f->won = c->won;
    f->bad_key = -1;
    f->hear_at = f->live && heard(&f->q) ? now + REST_MS : 0;
    f->out |= FLOW_DRAW | FLOW_STOP | FLOW_BACK | (f->live ? FLOW_ASK : 0);
}

static ask_t what(const flow_t *f)
{
    ask_t a;
    a.topics = (uint8_t)(f->lesson >= 0 ? 1u << T_SCALE | 1u << T_STEPS : f->drill >= 0 ? 1u << f->drill : f->topics);
    a.level = f->level;
    a.ear = f->ear;
    a.in_key = (uint8_t)(f->set.n || (f->lesson < 0 && f->in_key));
    a.key = f->set.n ? f->set_key : f->key;
    a.item = f->lesson;
    return a;
}
/* a key for the next set: one that is begun, the furthest first; else of those that aren't one with the fewest sharps and flats, so
 * that it begins easily; all finished: any other */
static mkey_t another_key(flow_t *f, uint32_t topics)
{
    int i, n, most = -99, count = 0, best = -1;
    places_t s;
    for (i = 0; i < KEY_N; i++) {
        mkey_t k = progress_key(i);
        uint32_t of, done;
        quiz_places(&s, f->level, k);
        of = quiz_places_of(&s, topics);
        done = of & progress_places(f->prog, f->level, k);
        if (done == of)
            continue;
        for (n = 0; done; done &= done - 1)
            n++;
        if (!n)
            n = key_sig(k) < 0 ? key_sig(k) : -key_sig(k);
        if (n > most)
            most = n, count = 0;
        if (n == most && quiz_rnd(&f->rng, (uint32_t)++count) == 0)
            best = i;
    }
    while (best < 0) {
        best = (int)quiz_rnd(&f->rng, KEY_N);
        if (progress_key(best).tonic == f->set_key.tonic && progress_key(best).minor == f->set_key.minor)
            best = -1;
    }
    return progress_key(best);
}
/* nothing left to ask of these topics: for practice they begin again, and the progress keeps what it has */
static void set_again(flow_t *f)
{
    uint32_t of = quiz_places_of(&f->set, what(f).topics), i, t;
    if (!of || (f->filled & of) != of)
        return;
    f->filled &= ~of;
    for (t = 0; t < T_N; t++)
        for (i = 0; i < ITEMS_MAX && (what(f).topics >> t & 1u); i++)
            f->asked.done[t][i] = 0;
}
static void set_begin(flow_t *f)
{
    uint32_t i;
    for (i = 0; i < sizeof f->asked; i++)
        ((uint8_t *)&f->asked)[i] = 0;
    f->set_level = f->level;
    f->set.n = 0;
    f->filled = 0;
    if (f->drill >= 0 && !topic_asked(f->drill, f->level, f->ear))
        f->drill = -1;
    if (f->ear || f->lesson >= 0)
        return;
    f->set_key = f->in_key ? f->key : another_key(f, what(f).topics);
    quiz_places(&f->set, f->level, f->set_key);
    f->filled = progress_places(f->prog, f->level, f->set_key);
    set_again(f);
}
int flow_places(const flow_t *f, int *all)
{
    ask_t a = what(f);
    uint32_t of, v;
    int n = 0, goal = f->lesson >= 0 ? f->goal : PLACES;
    *all = 0;
    if (f->set.n) {
        of = quiz_places_of(&f->set, a.topics);
        for (v = of; v; v &= v - 1)
            ++*all;
        for (v = of & f->filled; v; v &= v - 1)
            n++;
        return n;
    }
    n = quiz_left(&a, &f->asked, a.topics, all);
    n = *all - n;
    *all = goal && *all > goal ? goal : *all;
    return n < *all ? n : *all;
}
/* what to ask now, or that the set is finished */
static void ask(flow_t *f)
{
    ask_t a = what(f);
    int all, n = flow_places(f, &all);
    f->won = WON_NOT;
    if (all && n == all) {
        f->won = WON_ALL;
        f->won_n = (int16_t)all;
        f->pun = (uint8_t)((f->pun + 1u + quiz_rnd(&f->rng, PUN_N - 1u)) % PUN_N);   /* never the same one twice in a row */
        f->live = 0;
    } else {
        f->live = (uint8_t)quiz_next(&f->q, f->prog, &a, &f->asked, f->set.n ? &f->set : 0, f->filled, &f->rng);
    }
}
void flow_new(flow_t *f, uint32_t now)
{
    f->rng ^= now * 2654435761u;
    f->hear_at = 0;
    if (f->hist_n) {
        card_t *c = &f->hist[(f->hist_n - 1u) % HIST_N];
        card_keep(f);
        if (c->state == QS_ASK && !c->missed) {     /* never answered: the new one takes its place */
            f->hist_n--;
        } else if (c->state == QS_ASK) {            /* left after a slip: counted, so it is history */
            c->state = QS_WRONG;
            c->shown = 1;
        }
    }
    f->hist_at = f->hist_n++;
    if (f->set_level != f->level)
        set_begin(f);
    ask(f);
    f->a.got = 0;
    f->a.at = f->a.wrong = 0;
    f->state = QS_ASK;
    f->pick = f->missed = f->shown = 0;
    f->bad_key = -1;
    f->out |= FLOW_DRAW | FLOW_STOP | (f->live ? FLOW_ASK : 0) | (f->live && heard(&f->q) ? FLOW_HEAR : 0) | (f->won ? FLOW_WON : 0);
}
int flow_changed(flow_t *f, int asks, uint32_t now)
{
    int begun = f->hist_n > 1 || f->state != QS_ASK || f->missed || f->a.got || f->a.at || f->won;
    if (!f->hist_n || f->lesson >= 0 || !(asks & ASKS_NEW || (asks & ASKS_NEXT && !begun)))
        return 0;
    if (begun)
        set_again(f);                               /* (the topics) */
    else
        set_begin(f);                               /* (random keys, or the player's) */
    flow_new(f, now);
    return 1;
}
void flow_restart(flow_t *f, uint32_t now)
{
    set_begin(f);
    f->done = f->right = 0;
    f->hist_n = f->hist_at = 0;
    flow_new(f, now);
}
void flow_start(flow_t *f, int ear, uint32_t now)
{
    f->ear = (uint8_t)(ear != 0);
    if (ear && f->drill > T_SCALE)                  /* the later topics can't be asked by ear */
        f->drill = -1;
    flow_restart(f, now);
}
void flow_drill(flow_t *f, int e, uint32_t now)
{
    int t = f->drill;
    do
        t = around(t + 1 + e, (f->ear ? T_SCALE + 1 : T_N) + 1) - 1;
    while (t >= 0 && !topic_asked(t, f->level, f->ear) && (e = e < 0 ? -1 : 1));
    flow_topic(f, t, now);
}
void flow_topic(flow_t *f, int topic, uint32_t now)
{
    f->drill = (int8_t)(topic >= 0 && topic < (f->ear ? T_SCALE + 1 : T_N) && topic_asked(topic, f->level, f->ear) ? topic : -1);
    if (!f->hist_n)
        return;
    f->filled |= f->set.n ? progress_places(f->prog, f->set_level, f->set_key) : 0;
    if (f->set.n && !f->in_key && f->filled == quiz_places_of(&f->set, ~0u))
        set_begin(f);                               /* (the topic before was the last of its set) */
    else
        set_again(f);
    flow_new(f, now);
}

static void next(flow_t *f, uint32_t now)           /* from the history to the question being asked, else a new one */
{
    if (flow_in_history(f) && f->hist[(f->hist_n - 1u) % HIST_N].state == QS_ASK)
        card_show(f, f->hist_n - 1u, now);
    else
        flow_new(f, now);
}
void flow_history(flow_t *f, int e, uint32_t now)
{
    if (e < 0 && flow_can_back(f))
        card_show(f, f->hist_at - 1u, now);
    else if (e > 0 && flow_in_history(f))
        card_show(f, f->hist_at + 1u, now);
    else if (e > 0 && f->state != QS_ASK)           /* past the newest answered one: back to the quiz */
        next(f, now);
}

static void score(flow_t *f, int ok)
{
    if (f->missed)
        return;                                     /* counted already */
    quiz_score(&f->q, f->prog, ok);
    quiz_done(&f->asked, &f->q, ok);
    if (ok && f->set.n) {
        f->filled |= quiz_place(&f->set, f->filled, &f->q);
        quiz_keep(f->prog, f->set_level, f->set_key, &f->set, f->filled);
        f->last = (int8_t)progress_key_at(f->set_key);
    }
    f->done++;
    f->right = (uint16_t)(f->right + (ok != 0));
    f->missed = (uint8_t)!ok;
    f->out |= FLOW_SCORED;
}
static void finish(flow_t *f, int ok)
{
    score(f, ok);
    f->state = f->missed ? QS_WRONG : QS_RIGHT;
    f->out |= FLOW_DRAW | FLOW_VERDICT;
}
void flow_reveal(flow_t *f)
{
    if (!flow_can_reveal(f))
        return;
    f->shown = 1;
    finish(f, 0);
    f->out |= FLOW_HEAR;
}
void flow_pick(flow_t *f, int i)
{
    if (!flow_choosing(f) || i < 0 || i >= f->q.choice_n)
        return;
    f->pick = f->chosen = (uint8_t)i;
    finish(f, i == f->q.right);
    f->out |= FLOW_STOP | (f->missed ? FLOW_HEAR : 0);
}
int flow_turn(flow_t *f, int e)
{
    if (!flow_choosing(f))
        return 0;
    f->pick = (uint8_t)around(f->pick + e, f->q.choice_n);
    f->out |= FLOW_DRAW;
    return 1;
}
void flow_enter(flow_t *f, uint32_t now)
{
    if (f->won == WON_ALL && !flow_in_history(f))
        flow_restart(f, now);
    else if (f->state != QS_ASK || !f->live)
        next(f, now);
    else
        flow_pick(f, f->pick);
}
void flow_note(flow_t *f, int midi, uint32_t now)
{
    int r;
    if (!f->live || f->q.answer != A_PLAY || f->state != QS_ASK)
        return;
    r = answer_note(&f->a, &f->q, midi);
    f->out |= FLOW_DRAW;
    if (r == ANS_WRONG) {
        f->bad_key = (int16_t)midi;
        f->bad_until = now + BAD_MS;
        score(f, 0);
    } else if (r == ANS_DONE) {
        finish(f, 1);
    }
}
void flow_tick(flow_t *f, uint32_t now)
{
    if (f->hear_at && now >= f->hear_at) {
        f->hear_at = 0;
        f->out |= f->live ? FLOW_HEAR : 0;
    }
    if (f->bad_key >= 0 && now >= f->bad_until) {
        f->bad_key = -1;
        f->out |= FLOW_DRAW;
    }
}

/* ---- what to show ---- */
static void text_add(char *d, const char *s)
{
    while (*d)
        d++;
    while ((*d++ = *s++))
        ;
}
static void num_add(char *d, uint32_t v)
{
    char t[12];
    int n = 11;
    t[n] = 0;
    do
        t[--n] = (char)('0' + v % 10u);
    while (v /= 10u);
    text_add(d, t + n);
}
const char *flow_prompt(const flow_t *f) { return f->won ? PUNS[f->pun].say : f->live ? f->q.prompt[0] : SAID_NONE; }
const char *flow_won_aside(const flow_t *f, int right)
{
    const char *s = f->won ? PUNS[f->pun].aside[right] : 0;
    return s ? s : "";
}
const char *flow_won_note(const flow_t *f) { return f->won && f->ear ? "EAR DOESN'T COUNT TOWARD COMPLETE" : ""; }
int flow_last_key(const flow_t *f) { return f->last >= 0 ? f->last : progress_key_at(f->key); }
void flow_detail(const flow_t *f, char out[40])
{
    out[0] = 0;
    if (!f->live)
        return;
    if ((f->q.form == Q_EAR || (f->q.topic == T_STEPS && f->q.form == Q_BUILD)) && f->state != QS_ASK)
        quiz_heard(&f->q, out);
    if (!out[0])
        text_add(out, f->q.prompt[1][0] ? f->q.prompt[1] : SAID_LISTEN);
}
const char *flow_said(const flow_t *f)
{
    return f->state == QS_RIGHT ? SAID_RIGHT : f->state == QS_WRONG ? f->shown ? SAID_SHOWN : SAID_SLIP : f->missed ? SAID_MISS : f->q.ordered ? SAID_UP : SAID_PLAY;
}
void flow_won_what(const flow_t *f, char out[48])
{
    out[0] = 0;
    if (f->lesson >= 0) {
        text_add(out, SCALES[f->lesson].name);
        return;
    }
    if (f->drill < 0 && f->set.n)
        key_name(f->set_key, out);
    else
        text_add(out, f->drill < 0 ? SAID_ALL : TOPIC_NAME[f->drill]);
    text_add(out, ", LEVEL ");
    num_add(out, f->level);
}
int flow_in_a_key(const flow_t *f) { return f->lesson < 0 && (f->set.n || f->in_key); }
const char *flow_go_on(const flow_t *f) { return f->lesson >= 0 ? SAID_NEXT_LESSON : f->set.n && !f->in_key ? SAID_NEXT_KEY : SAID_OVER; }
void flow_won_score(const flow_t *f, char out[48])
{
    out[0] = 0;
    if (f->lesson >= 0) {
        text_add(out, SAID_LEARNED);
        return;
    }
    if (f->won_n > 1) {
        text_add(out, "ALL ");
        num_add(out, (uint32_t)f->won_n);
        text_add(out, " ");
    }
    text_add(out, "DONE.  SCORE ");
    num_add(out, f->right);
    text_add(out, "/");
    num_add(out, f->done);
}
int flow_hear(const flow_t *f, sound_t out[PLAY_MAX])
{
    int t = f->q.topic, scale = t == T_SCALE || t == T_STEPS;
    return !f->live ? 0 : play_line(f->q.midi, f->q.midi_n, scale ? 280 : t == T_INTERVAL ? 520 : 200, !scale, out);
}
void flow_range(const flow_t *f, uint8_t r[2])
{
    int secret = (f->state == QS_ASK || (f->state == QS_RIGHT && f->q.answer == A_PLAY))     /* (not under the player's fingers) */
                 && (f->ear || f->q.topic == T_KEYSIG || f->q.topic == T_DIATONIC);
    keys_range(f->q.midi, f->live && !secret ? f->q.midi_n : 0, r);
}
int flow_start_key(const flow_t *f) { return f->live && f->q.ordered && f->state == QS_ASK ? f->q.midi[0] : -1; }
