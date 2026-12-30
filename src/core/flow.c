/* SPDX-License-Identifier: MPL-2.0 */
#include "flow.h"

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
    f->bad_key = -1;
    f->next_at = 0;                                 /* one answered before stays until the player goes on */
    f->hear_at = f->live && f->ear ? now + REST_MS : 0;
    f->out |= FLOW_DRAW | FLOW_STOP | FLOW_BACK | (f->live ? FLOW_ASK : 0);
}

void flow_new(flow_t *f, uint32_t now)
{
    uint32_t topics = f->drill >= 0 ? 1u << f->drill : f->topics;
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
    f->live = (uint8_t)quiz_next(&f->q, f->prog, topics, f->level, f->ear, &f->rng);
    f->a.got = 0;
    f->a.at = f->a.wrong = 0;
    f->state = QS_ASK;
    f->pick = f->missed = f->shown = 0;
    f->bad_key = -1;
    f->next_at = 0;
    f->out |= FLOW_DRAW | FLOW_STOP | (f->live ? FLOW_ASK : 0) | (f->live && f->ear ? FLOW_HEAR : 0);
}
void flow_start(flow_t *f, int ear, uint32_t now)
{
    f->ear = (uint8_t)(ear != 0);
    f->done = f->right = 0;
    f->hist_n = f->hist_at = 0;
    if (ear && f->drill > T_SCALE)                  /* the later topics can't be asked by ear */
        f->drill = -1;
    flow_new(f, now);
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
    if (f->state != QS_ASK || !f->live)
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
