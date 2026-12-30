/* SPDX-License-Identifier: MPL-2.0 */
/* The web app's half in C: the quiz for the page, and the synth for the audio worklet. The page and the worklet each
 * load a copy of this module and use their part of it. src/core.ts and src/worklet.ts are the callers. */
#include <stdint.h>
#include "fastmath.h"
#define PLAT_POOL
#define APP_BLOCK 256u
#include "theory.c"
#include "study.c"
#include "quiz.c"
#include "flow.c"
#include "synth.c"

#define EXPORT(name) __attribute__((export_name(#name))) name

/* ---- the quiz ---- */
static flow_t quiz;
static progress_t prog;
static char json[2048];

void EXPORT(quiz_init)(uint32_t seed)
{
    progress_reset(&prog);
    flow_init(&quiz, &prog);
    quiz.level = 1;
    quiz.topics = (1u << T_N) - 1u;
    quiz.rng = seed;
}
void EXPORT(quiz_start)(int ear, uint32_t now) { flow_start(&quiz, ear, now); }
void EXPORT(quiz_tick)(uint32_t now, int hold) { flow_tick(&quiz, now, hold); }
void EXPORT(quiz_pick)(int i, uint32_t now) { if (i >= 0 && i < 4) flow_pick(&quiz, i, now); }
void EXPORT(quiz_note)(int midi, uint32_t now) { if (midi >= 0 && midi < 128) flow_note(&quiz, midi, now); }
void EXPORT(quiz_reveal)(uint32_t now) { flow_reveal(&quiz, now); }
void EXPORT(quiz_history)(int e, uint32_t now) { flow_history(&quiz, e, now); }
void EXPORT(quiz_go_on)(uint32_t now) { if (quiz.state != QS_ASK) flow_enter(&quiz, now); }
/* what is practised: a topic (-1 all of them) and a level; asks another question if the quiz is on */
void EXPORT(quiz_set)(int drill, int level, uint32_t now)
{
    quiz.level = (uint8_t)(level < 1 ? 1 : level > 3 ? 3 : level);
    quiz.drill = (int8_t)(drill < -1 || drill >= (quiz.ear ? T_SCALE + 1 : T_N) ? -1 : drill);
    if (quiz.hist_n)
        flow_new(&quiz, now);
}
uint32_t EXPORT(quiz_out)(void) { uint32_t o = quiz.out; quiz.out = 0; return o; }   /* FLOW_*, once */

/* the saved progress: its bytes, to read and to write; after writing, 0 when they were no good (and are reset) */
progress_t *EXPORT(quiz_progress)(void) { return &prog; }
uint32_t EXPORT(quiz_progress_size)(void) { return sizeof prog; }
int EXPORT(quiz_progress_check)(void)
{
    if (progress_valid(&prog))
        return 1;
    progress_reset(&prog);
    return 0;
}

static void put(const char *s) { cat(json, json + sizeof json - 1, s); }
static void num(int32_t v)
{
    char t[12];
    int n = 11;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    t[n] = 0;
    do
        t[--n] = (char)('0' + u % 10u);
    while (u /= 10u);
    if (v < 0)
        t[--n] = '-';
    put(t + n);
}
static void field(const char *name, int32_t v) { put(",\""); put(name); put("\":"); num(v); }
static void str(const char *s) { put("\""); put(s); put("\""); }   /* (nothing here has quotes or backslashes in it) */

/* everything the page shows, as JSON: the type View in src/core.ts */
const char *EXPORT(quiz_view)(void)
{
    const question_t *q = &quiz.q;
    char t[40];
    int i;
    json[0] = 0;
    put("{\"prompt\":");
    str(quiz.live ? q->prompt[0] : "");
    put(",\"detail\":");
    if (quiz.live && q->form == Q_EAR && quiz.state != QS_ASK) {
        quiz_heard(q, t);
        str(t);
    } else {
        str(quiz.live ? q->prompt[1] : "");
    }
    field("live", quiz.live);
    field("ear", quiz.ear);
    field("state", quiz.state);
    field("topic", q->topic);
    field("byKeys", q->answer == A_PLAY);
    field("right", q->right);
    field("chosen", quiz.chosen);
    field("missed", quiz.missed);
    field("shown", quiz.shown);
    field("canReveal", flow_can_reveal(&quiz));
    field("hideCount", q->topic == T_KEYSIG);       /* how many notes there are is part of the question */
    field("wanted", q->answer != A_PLAY ? 0 : q->ordered ? (quiz.a.at < q->seq_n ? 1 << q->seq[quiz.a.at] : 0) : q->mask);
    field("got", q->ordered ? 0 : quiz.a.got);
    field("badKey", quiz.bad_key);
    field("done", quiz.done);
    field("score", quiz.right);
    field("streak", prog.streak);
    field("best", prog.best);
    field("level", quiz.level);
    field("drill", quiz.drill);
    field("answered", (int32_t)flow_answered(&quiz));
    field("at", (int32_t)quiz.hist_at);
    field("inHistory", flow_in_history(&quiz));
    field("canGoBack", quiz.hist_at && quiz.hist_n - quiz.hist_at < HIST_N);
    put(",\"choices\":[");
    for (i = 0; i < 4 && quiz.live && q->answer == A_CHOICE; i++) {
        put(i ? "," : "");
        str(q->choice[i]);
    }
    put("],\"notes\":[");                            /* the ones to play, spelled */
    for (i = 0; i < q->want_n && quiz.live; i++) {
        note_name(q->want[i], t);
        put(i ? ",{\"name\":" : "{\"name\":");
        str(t);
        field("got", q->ordered ? i < quiz.a.at : quiz.a.got >> note_pc(q->want[i]) & 1);
        put("}");
    }
    put("],\"midi\":[");                             /* how it sounds */
    for (i = 0; i < q->midi_n && quiz.live; i++) {
        put(i ? "," : "");
        num(q->midi[i]);
    }
    put("]}");
    return json;
}

/* ---- the synth ---- */
static int32_t block[2 * APP_BLOCK];
int32_t *EXPORT(synth_block)(void) { return block; }   /* 256 frames: left, right, 24 bits */
void EXPORT(synth_setup)(void) { synth_init(); }
void EXPORT(synth_note_on)(int note, uint32_t vel) { synth_on(note, vel); }
void EXPORT(synth_note_off)(int note) { synth_off(note); }
void EXPORT(synth_choose)(uint32_t sound) { synth_sound = (uint8_t)(sound < NSOUND ? sound : 0); }
void EXPORT(synth_run)(void)
{
    synth_events();
    synth_render(block, APP_BLOCK, 4096);
}
const char *EXPORT(synth_names)(void)               /* a JSON list */
{
    uint32_t i;
    json[0] = 0;
    for (i = 0; i < NSOUND; i++) {
        put(i ? "," : "[");
        str(SOUND_NAME[i]);
    }
    put("]");
    return json;
}
