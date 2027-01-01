/* SPDX-License-Identifier: MPL-2.0 */
#include "flow.h"
#include "common.h"

#define NEXT_MS 1500u                               /* a right answer stays this long */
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
}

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
    f->next_at = 0;                                 /* one answered before stays until the player goes on */
    f->hear_at = f->live && f->ear ? now + REST_MS : 0;
    f->out |= FLOW_DRAW | FLOW_STOP | FLOW_BACK | (f->live ? FLOW_ASK : 0);
}

/* what to ask now, or that a set is finished */
static void ask(flow_t *f)
{
    ask_t a;
    int last = f->q.topic, all, n, t, topics_n = 0;
    a.topics = (uint8_t)(f->lesson >= 0 ? 1u << T_SCALE | 1u << T_STEPS : f->drill >= 0 ? 1u << f->drill : f->topics);
    a.level = f->level;
    a.ear = f->ear;
    a.in_key = (uint8_t)(f->lesson < 0 && f->in_key);
    a.key = f->key;
    a.item = f->lesson;
    f->won = WON_NOT;
    n = quiz_left(&a, &f->asked, a.topics, &all);
    if (f->goal && f->lesson >= 0 && all - n >= f->goal)
        n = 0, all = f->goal;
    for (t = 0; t < T_N; t++)
        topics_n += a.topics >> t & 1u;
    if (all && !n) {
        f->won = WON_ALL;
        f->won_n = (int16_t)all;
        f->won_topic = (int8_t)(f->drill >= 0 ? f->drill : -1);
    } else if (f->lesson < 0 && topics_n > 1 && (a.topics >> last & 1u) && !(f->told >> last & 1u)
               && !quiz_left(&a, &f->asked, 1u << last, &all) && all) {
        f->told |= (uint8_t)(1u << last);
        f->won = WON_TOPIC;
        f->won_n = (int16_t)all;
        f->won_topic = (int8_t)last;
    }
    if (f->won) {
        f->pun = (uint8_t)((f->pun + 1u + quiz_rnd(&f->rng, PUN_N - 1u)) % PUN_N);   /* never the same one twice in a row */
        f->live = 0;
    } else {
        f->live = (uint8_t)quiz_next(&f->q, f->prog, &a, &f->asked, &f->rng);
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
    ask(f);
    f->a.got = 0;
    f->a.at = f->a.wrong = 0;
    f->state = QS_ASK;
    f->pick = f->missed = f->shown = 0;
    f->bad_key = -1;
    f->next_at = 0;
    f->out |= FLOW_DRAW | FLOW_STOP | (f->live ? FLOW_ASK : 0) | (f->live && f->ear ? FLOW_HEAR : 0) | (f->won ? FLOW_WON : 0);
}
int flow_changed(flow_t *f, int asks, uint32_t now)
{
    int begun = f->hist_n > 1 || f->state != QS_ASK || f->missed || f->a.got || f->a.at || f->won;
    if (!f->hist_n || f->lesson >= 0 || !(asks & ASKS_NEW || (asks & ASKS_NEXT && !begun)))
        return 0;
    flow_new(f, now);
    return 1;
}
void flow_restart(flow_t *f, uint32_t now)
{
    uint32_t i;
    for (i = 0; i < sizeof f->asked; i++)
        ((uint8_t *)&f->asked)[i] = 0;
    f->told = 0;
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
    f->drill = (int8_t)(around(f->drill + 1 + e, (f->ear ? T_SCALE + 1 : T_N) + 1) - 1);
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
    if (e < 0 && f->hist_at && f->hist_n - f->hist_at < HIST_N)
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
    f->done++;
    f->right = (uint16_t)(f->right + (ok != 0));
    f->missed = (uint8_t)!ok;
    f->out |= FLOW_SCORED;
}
static void finish(flow_t *f, int ok, uint32_t now)
{
    score(f, ok);
    f->state = f->missed ? QS_WRONG : QS_RIGHT;
    f->next_at = f->missed ? 0 : now + NEXT_MS;
    f->out |= FLOW_DRAW | FLOW_VERDICT;
}
void flow_reveal(flow_t *f, uint32_t now)
{
    if (!flow_can_reveal(f))
        return;
    f->shown = 1;
    finish(f, 0, now);
    f->out |= FLOW_HEAR;
}
void flow_pick(flow_t *f, int i, uint32_t now)
{
    if (!flow_choosing(f))
        return;
    f->pick = f->chosen = (uint8_t)i;
    finish(f, i == f->q.right, now);
    f->out |= FLOW_STOP | (f->missed ? FLOW_HEAR : 0);
}
int flow_turn(flow_t *f, int e)
{
    if (!flow_choosing(f))
        return 0;
    f->pick = (uint8_t)around(f->pick + e, 4);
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
        flow_pick(f, f->pick, now);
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
        finish(f, 1, now);
    }
}
void flow_resume(flow_t *f, uint32_t now)
{
    if (f->state == QS_RIGHT && !flow_in_history(f))
        f->next_at = now + NEXT_MS;
}
void flow_tick(flow_t *f, uint32_t now, int hold)
{
    if (f->hear_at && now >= f->hear_at) {
        f->hear_at = 0;
        f->out |= f->live ? FLOW_HEAR : 0;
    }
    if (f->next_at && now >= f->next_at && !hold)
        next(f, now);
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
const char *flow_prompt(const flow_t *f) { return f->won ? PUNS[f->pun] : f->live ? f->q.prompt[0] : SAID_NONE; }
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
    text_add(out, f->won_topic < 0 ? SAID_ALL : TOPIC_NAME[f->won_topic]);
    text_add(out, ", LEVEL ");
    num_add(out, f->level);
}
void flow_won_score(const flow_t *f, char out[48])
{
    out[0] = 0;
    if (f->lesson >= 0) {
        text_add(out, SAID_LEARNED);
        return;
    }
    text_add(out, "ALL ");
    num_add(out, (uint32_t)f->won_n);
    text_add(out, " DONE.  SCORE ");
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
