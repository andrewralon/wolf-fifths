/* SPDX-License-Identifier: MPL-2.0 */
/* The web app's half in C: the music, the quiz and the settings for the page, and the synth for the audio worklet. The page and the worklet each
 * load a copy of this module and use their part of it. src/core.ts and src/worklet.ts are the callers. */
#include <stdint.h>
#include "fastmath.h"
#define PLAT_POOL
#define APP_BLOCK 256u
#include "theory.c"
#include "study.c"
#include "quiz.c"
#include "common.c"
#include "flow.c"
#include "learn.c"
#include "synth.c"
#include "settings.c"

#define EXPORT(name) __attribute__((export_name(#name))) name

static flow_t quiz;
static progress_t prog;
static settings_t set;
static char json[8192];

/* ---- what is saved ---- */
void EXPORT(app_init)(uint32_t seed)
{
    progress_reset(&prog);
    settings_defaults(&set);
    flow_init(&quiz, &prog);
    settings_quiz(&set, &quiz);
    quiz.rng = seed;
}
/* bytes to put back go into saved_in(); 0 when they were no good, and it starts fresh */
static uint8_t saved[1024];
uint8_t *EXPORT(saved_in)(void) { return saved; }
uint32_t EXPORT(saved_max)(void) { return sizeof saved; }
int EXPORT(progress_restore)(int bytes) { return progress_load(&prog, saved, bytes); }
progress_t *EXPORT(progress_at)(void) { return &prog; }
uint32_t EXPORT(progress_size)(void) { return sizeof prog; }
int EXPORT(settings_restore)(int bytes)
{
    int ok = settings_load(&set, saved, bytes);
    settings_quiz(&set, &quiz);
    return ok;
}
settings_t *EXPORT(settings_at)(void) { return &set; }
uint32_t EXPORT(settings_size)(void) { return sizeof set; }

/* ---- the settings ---- */
/* after a change: another question, if the quiz it changes is on */
static void changed(int asks, uint32_t now)
{
    settings_quiz(&set, &quiz);
    flow_changed(&quiz, asks, now);
}
int EXPORT(set_turn)(int row, int e, uint32_t now)  /* e: 0 the next, and round */
{
    int ok = row >= 0 && row < SETTING_N && (e ? setting_turn(&set, row, e) : setting_next(&set, row));
    changed(ok ? setting_asks(row) : ASKS_NOT, now);
    return ok;
}
void EXPORT(set_level)(int level, uint32_t now)
{
    set.level = (uint8_t)(level < 1 ? 1 : level > LEVEL_N ? LEVEL_N : level);
    changed(ASKS_NEW, now);
}
void EXPORT(set_sound)(uint32_t sound) { set.sound = (uint8_t)(sound < NSOUND ? sound : SOUND_ORDER[0]); }
uint32_t EXPORT(get_sound)(void) { return set.sound; }
int EXPORT(key_velocity)(int vel) { return settings_vel(&set, vel); }
static void set_key(mkey_t k, uint32_t now) { settings_set_key(&set, k); changed(setting_asks(SR_KEY), now); }
void EXPORT(key_choose)(int sig, int minor, uint32_t now) { set_key(key_make(sig < -7 || sig > 7 ? 0 : sig, minor != 0), now); }
void EXPORT(key_other)(int parallel, uint32_t now)
{
    set_key(parallel ? key_parallel(settings_key(&set)) : key_relative(settings_key(&set)), now);
}
void EXPORT(key_go)(int e, uint32_t now) { set_key(key_fifth(settings_key(&set), e < 0 ? -1 : 1), now); }

/* ---- the quiz ---- */
static uint8_t trying;                              /* the lesson whose questions are asked */
void EXPORT(quiz_start)(int ear, int lesson, uint32_t now)      /* lesson: -1 none */
{
    quiz.lesson = (int8_t)(lesson < 0 || lesson >= LESSON_N ? -1 : scale_find(LESSONS[lesson].scale));
    quiz.goal = quiz.lesson < 0 ? 0 : LESSON_GOAL;
    trying = (uint8_t)(quiz.lesson < 0 ? 0 : lesson);
    flow_start(&quiz, ear, now);
}
void EXPORT(quiz_tick)(uint32_t now, int hold) { flow_tick(&quiz, now, hold); }
void EXPORT(quiz_pick)(int i, uint32_t now) { if (i >= 0 && i < 4) flow_pick(&quiz, i, now); }
void EXPORT(quiz_note)(int midi, uint32_t now) { if (midi >= 0 && midi < 128) flow_note(&quiz, midi, now); }
void EXPORT(quiz_reveal)(uint32_t now) { flow_reveal(&quiz, now); }
void EXPORT(quiz_history)(int e, uint32_t now) { flow_history(&quiz, e, now); }
void EXPORT(quiz_go_on)(uint32_t now) { if (quiz.state != QS_ASK || !quiz.live) flow_enter(&quiz, now); }
void EXPORT(quiz_drill)(int drill, uint32_t now)    /* a topic, -1 all that are on */
{
    flow_topic(&quiz, drill, now);
}
uint32_t EXPORT(quiz_out)(void)                     /* FLOW_*, once */
{
    uint32_t o = quiz.out;
    quiz.out = 0;
    if ((o & FLOW_WON) && quiz.lesson >= 0)
        set.learned |= 1u << trying;
    return o;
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

static void key_(const char *name) { put(",\""); put(name); put("\":"); }
static void words(const char *name, const char *s) { key_(name); str(s); }
static void color(const char *name, uint32_t rgb)
{
    char t[8] = "#000000";
    int i;
    for (i = 0; i < 6; i++)
        t[6 - i] = "0123456789abcdef"[rgb >> 4 * i & 15u];
    words(name, t);
}
static void range(const uint8_t r[2])               /* the keys to have on the screen */
{
    field("low", r[0]);
    field("high", r[1]);
}
static void sounds_(const char *name, const sound_t *m, int n)         /* [note, when, how long], in milliseconds */
{
    int i;
    key_(name);
    for (i = 0; i < n; i++) {
        put(i ? ",[" : "[[");
        num(m[i].note);
        put(",");
        num(m[i].at);
        put(",");
        num(m[i].len);
        put("]");
    }
    put(n ? "]" : "[]");
}

static void sounds(const sound_t *m, int n) { sounds_("play", m, n); }

/* what never changes: the type Info */
const char *EXPORT(app_info)(void)
{
    char t[16];
    int i;
    json[0] = 0;
    put("{\"modes\":[");
    for (i = 0; i < M_N; i++) {
        put(i ? ",{\"name\":" : "{\"name\":");
        str(MODES[i].name);
        words("about", MODES[i].about);
        color("color", MODES[i].rgb);
        put("}");
    }
    put("],\"colors\":{\"scheme\":\"dark\"");
    color("root", C_ROOT);
    color("tone", C_TONE);
    color("good", C_GOOD);
    color("bad", C_BAD);
    color("panel", C_PANEL);
    color("paper", C_PAPER);
    color("held", C_HELD);
    put("},\"topics\":[");
    for (i = 0; i < T_N; i++)
        put(i ? "," : ""), str(TOPIC_NAME[i]);
    put("]");
    words("allTopics", SAID_ALL);
    words("hold", SAID_HOLD);
    words("review", SAID_REVIEW);
    words("noReview", SAID_NO_REVIEW);
    words("streak", SAID_STREAK);
    words("best", SAID_BEST);
    words("complete", SAID_COMPLETE);
    put(",\"levels\":[");
    for (i = 0; i < LEVEL_N; i++)
        put(i ? "," : ""), str(LEVEL_NAME[i]);
    put("]");
    put(",\"keys\":[");
    for (i = 0; i < 30; i++) {                       /* major, from C up by pitch, then minor */
        mkey_t k = {0, 0};
        k.minor = (uint8_t)(i >= 15);
        k = key_up(k, i % 15);
        key_name(k, t);
        put(i ? ",{\"name\":" : "{\"name\":");
        str(t);
        field("signature", key_sig(k));
        field("minor", k.minor);
        put("}");
    }
    put("],\"chords\":[");
    for (i = 0; i < CHORD_N; i++)
        put(i ? "," : ""), str(CHORDS[i].name);
    put("],\"scales\":[");
    for (i = 0; i < SCALE_N; i++)
        put(i ? "," : ""), str(SCALES[i].name);
    put("],\"lessons\":[");
    for (i = 0; i < LESSON_N; i++)
        put(i ? "," : ""), str(LESSONS[i].scale);
    put("],\"sounds\":[");                           /* in the order to show them; id: the number saved */
    for (i = 0; i < NSOUND; i++) {
        put(i ? ",{\"name\":" : "{\"name\":");
        str(SOUND_NAME[SOUND_ORDER[i]]);
        field("id", SOUND_ORDER[i]);
        put("}");
    }
    put("],\"fanfare\":{\"a\":0");
    {
        sound_t m[PLAY_MAX];
        sounds(m, play_line(FANFARE, FANFARE_N, FANFARE_MS, 1, m));
    }
    put("}}");
    return json;
}

/* the settings as rows, and the key: the type Settings */
const char *EXPORT(settings_view)(void)
{
    mkey_t k = settings_key(&set);
    char t[24];
    int i;
    json[0] = 0;
    put("{\"rows\":[");
    for (i = 0; i < SETTING_N; i++) {
        put(i ? ",{\"name\":" : "{\"name\":");
        str(setting_name(i));
        words("value", setting_value(&set, i));
        field("isSwitch", setting_switch(i));
        field("onPage", i == SR_KEY);               /* the page always shows it, above */
        field("forMidi", i == SR_TOUCH);            /* only a MIDI keyboard says how hard a key is hit */
        field("fm1Only", i == SR_LIGHTS);           /* a screen has no lights */
        put("}");
    }
    put("]");
    field("level", set.level);
    field("sound", set.sound);
    field("inKey", set.in_key);
    field("learned", (int32_t)set.learned);
    key_name(k, t);
    words("key", t);
    field("signature", key_sig(k));
    field("minor", k.minor);
    key_about(k, t);
    words("about", t);
    key_name(key_relative(k), t);
    words("relative", t);
    key_name(key_parallel(k), t);
    words("parallel", t);
    put("}");
    return json;
}

/* everything the page shows, as JSON: the type View in src/core.ts */
const char *EXPORT(quiz_view)(void)
{
    const question_t *q = &quiz.q;
    char t[48];
    sound_t m[PLAY_MAX];
    uint8_t r[2];
    int i, all, topics = 0;
    json[0] = 0;
    put("{\"prompt\":");
    str(flow_prompt(&quiz));
    flow_detail(&quiz, t);
    words("detail", t);
    words("said", flow_said(&quiz));
    words("again", quiz.live && q->answer == A_PLAY && quiz.state == QS_WRONG ? SAID_AGAIN : "");
    field("won", quiz.won);
    if (quiz.won) {
        flow_won_what(&quiz, t);
        words("wonWhat", t);
        flow_won_score(&quiz, t);
        words("wonScore", t);
        words("wonLeft", flow_won_aside(&quiz, 0));
        words("wonRight", flow_won_aside(&quiz, 1));
        words("goOn", flow_go_on(&quiz));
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
    field("startKey", flow_start_key(&quiz));
    flow_range(&quiz, r);
    range(r);
    field("wanted", q->answer != A_PLAY ? 0 : q->ordered ? (quiz.a.at < q->seq_n ? 1 << q->seq[quiz.a.at] : 0) : q->mask);
    field("got", q->ordered ? 0 : quiz.a.got);
    field("badKey", quiz.bad_key);
    field("places", flow_places(&quiz, &all));
    field("allPlaces", all);
    field("inKey", flow_in_a_key(&quiz));
    field("signature", key_sig(quiz.set.n ? quiz.set_key : settings_key(&set)));
    field("minor", quiz.set.n ? quiz.set_key.minor : set.minor);
    for (i = 0; i < T_N; i++)
        topics |= topic_asked(i, quiz.level, quiz.ear) << i;
    field("topics", topics);
    field("done", quiz.done);
    field("score", quiz.right);
    field("streak", prog.streak);
    field("best", prog.best);
    field("level", quiz.level);
    field("drill", quiz.drill);
    field("lesson", quiz.lesson);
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
    put("]");
    sounds(m, flow_hear(&quiz, m));
    put("}");
    return json;
}

/* ---- the study modes: what each shows, as JSON (the types Shape, Circle and Lesson in src/core.ts) ---- */
static void midi_list(const uint8_t *m, int n)
{
    uint8_t r[2];
    int i;
    keys_range(m, n, r);
    range(r);
    put(",\"midi\":[");
    for (i = 0; i < n; i++) {
        put(i ? "," : "");
        num(m[i]);
    }
    put("]");
}
static void head(const char *title, const char *name, const char *line)
{
    json[0] = 0;
    put("{\"title\":");
    str(title);
    put(",\"name\":");
    str(name);
    put(",\"line\":");
    str(line);
}
static void shape(const shape_t *s, note_t root)    /* its notes, each with its degree, and the keys to light */
{
    char t[8];
    int i;
    field("root", note_pc(root));
    field("lit", shape_mask(s, root));
    put(",\"notes\":[");
    for (i = 0; i < s->n; i++) {
        note_name(shape_note(s, root, i), t);
        put(i ? ",{\"name\":" : "{\"name\":");
        str(t);
        put(",\"degree\":");
        str(DEGREE[s->iv[i]]);
        put("}");
    }
    put("]");
}
const char *EXPORT(study_shape)(int scale, int i, int inv)      /* on the key's tonic */
{
    const shape_t *s = scale ? &SCALES[i >= 0 && i < SCALE_N ? i : 0] : &CHORDS[i >= 0 && i < CHORD_N ? i : 0];
    note_t r = set.tonic;
    uint8_t m[TH_MAX + 1];
    sound_t p[PLAY_MAX];
    char title[24], steps[40];
    inv = scale || inv < 0 || inv >= s->n ? 0 : inv;
    if (scale) {
        note_name(r, title);
        scale_steps(s, steps);
    } else {
        chord_label(s, r, inv, title);
    }
    head(title, s->name, scale ? steps : INVERSION[inv]);
    shape(s, r);
    midi_list(m, example(s, r, inv, scale, m));
    sounds(p, play_shape(s, r, inv, scale, p));
    put("}");
    return json;
}

void EXPORT(circle_choose)(int place, int minor, uint32_t now)      /* a tap on the circle */
{
    int sig = key_sig(settings_key(&set));
    set_key(key_make(circle_wrap(circle_key(sig, place)), minor), now);
}
const char *EXPORT(study_circle)(int degree)
{
    mkey_t key = settings_key(&set);
    int sig = key_sig(key), n = key_chords(key), i;
    char t[24];
    uint8_t m[TH_MAX + 1];
    sound_t p[PLAY_MAX];
    note_t r;
    const shape_t *c;
    degree = degree < 0 || degree >= n ? 0 : degree;
    key_name(key, t);
    head(t, "", "");
    field("signature", sig);
    field("minor", key.minor);
    field("degree", degree);
    put(",\"keys\":[");
    for (i = 0; i < 12; i++) {
        note_t k = circle_key(sig, i);
        note_name(k, t);
        put(i ? ",{\"major\":" : "{\"major\":");
        str(t);
        note_name(key_relative_minor(k), t);
        PUT(t, "m");
        words("minor", t);
        put("}");
    }
    put("],\"chords\":[");
    for (i = 0; i < n; i++) {
        c = &CHORDS[key_chord(key, i, 0, &r)];
        key_roman(key, i, 0, t);
        put(i ? ",{\"degree\":" : "{\"degree\":");
        str(t);
        chord_label(c, r, 0, t);
        words("name", t);
        put("}");
    }
    put("]");
    c = &CHORDS[key_chord(key, degree, 0, &r)];
    shape(c, r);
    midi_list(m, example(c, r, 0, 0, m));
    sounds(p, play_shape(c, r, 0, 0, p));
    put("}");
    return json;
}

/* the circle's second page: a progression, and the chord at a step of it (the type Progression) */
const char *EXPORT(study_progression)(int i, int step)
{
    mkey_t key = settings_key(&set);
    const progression_t *pg;
    sound_t p[PLAY_MAX];
    uint8_t m[TH_MAX], all[PLAY_MAX], rg[2];
    int k, n, c, inner, steps;
    char t[24];
    note_t r;
    i = i < 0 || i >= progressions(key) ? 0 : i;
    pg = progression(key, i);
    steps = pg->n;
    step = step < 0 || step >= steps ? 0 : step;
    key_name(key, t);
    head(t, pg->name, pg->heard[0]);
    words("line2", pg->heard[1]);
    field("at", i);
    field("step", step);
    put(",\"names\":[");
    for (k = 0; k < progressions(key); k++)
        put(k ? "," : ""), str(progression(key, k)->name);
    put("],\"chords\":[");
    for (k = 0; k < steps; k++) {
        c = key_chord(key, pg->chord[k], 0, &r);
        key_roman(key, pg->chord[k], 0, t);
        put(k ? ",{\"degree\":" : "{\"degree\":");
        str(t);
        chord_label(&CHORDS[c], r, 0, t);
        words("name", t);
        put("}");
    }
    put("]");
    c = progression_chord(key, i, step, &r, m);
    shape(&CHORDS[c], r);
    field("place", circle_place(c, r, &inner));
    field("inner", inner);
    sounds_("one", p, play_line(m, 3, 0, 1, p));
    n = progression_play(key, i, p);
    for (k = 0; k < n; k++)
        all[k] = p[k].note;
    keys_range(all, n, rg);                         /* of all its chords, so that the keys stay where they are */
    range(rg);
    sounds(p, n);
    put("}");
    return json;
}

const char *EXPORT(study_lesson)(int i, int page)
{
    const lesson_t *l = &LESSONS[i < 0 || i >= LESSON_N ? 0 : i];
    const shape_t *s = &SCALES[scale_find(l->scale)];
    const tune_t *tune = 0;
    int kind = lesson_page(l, page, &tune), k, n;
    const char *const *lines = lesson_lines(l, kind);
    char title[40], steps[40];
    sound_t p[PLAY_MAX];
    uint8_t m[PLAY_MAX];
    note_name(set.tonic, title);
    PUT(title, " ");
    PUT(title, s->name);
    scale_steps(s, steps);
    head(title, lesson_title(l, page), kind == LP_SCALE || kind == LP_STEPS ? steps : "");
    field("pages", lesson_pages(l));
    field("showNotes", kind == LP_SCALE);
    field("showSteps", kind == LP_STEPS);
    field("isTune", kind == LP_TUNE);
    shape(s, set.tonic);
    n = kind == LP_TUNE ? tune_notes(tune, set.tonic, p) : play_shape(s, set.tonic, 0, 1, p);
    for (k = 0; k < n; k++)
        m[k] = p[k].note;
    midi_list(m, n);
    sounds(p, n);
    put(",\"lines\":[");
    for (k = 0; k < LESSON_LINES && lines[k]; k++)
        put(k ? "," : ""), str(lines[k]);
    put("]");
    field("learned", (int32_t)(set.learned >> i & 1u));
    put("}");
    return json;
}

static uint8_t held[8];
uint8_t *EXPORT(study_held)(void) { return held; }  /* up to 8 MIDI notes, from the lowest */
const char *EXPORT(study_identify)(int n)
{
    heard_t h;
    sound_t p[PLAY_MAX];
    n = n < 0 ? 0 : n > 8 ? 8 : n;
    notes_name(held, n, &h);
    head(h.title, h.name, h.line);
    if (h.chord >= 0) {
        shape(&CHORDS[h.chord], h.root);
    } else {
        field("root", -1);
        field("lit", 0);
        put(",\"notes\":[]");
    }
    midi_list(held, n);
    sounds(p, play_line(held, n, PLAY_HELD, 1, p));
    put("}");
    return json;
}

/* the progress: each level in each key, then by topic, and what to review (the type Totals) */
const char *EXPORT(quiz_totals)(void)
{
    char t[ITEM_NAME];
    int i, k, topic, item;
    json[0] = 0;
    put("{\"percent\":");
    num(progress_percent(&prog, 0));
    put(",\"keys\":[");
    for (k = 0; k < KEY_N; k++) {
        put(k ? ",{\"name\":" : "{\"name\":");
        note_name(progress_key(k).tonic, t);
        str(t);
        field("minor", progress_key(k).minor);
        field("percent", progress_key_percent(&prog, k));
        put("}");
    }
    put("],\"levels\":[");
    for (i = 1; i <= LEVEL_N; i++) {
        put(i > 1 ? ",{\"percent\":" : "{\"percent\":");
        num(progress_percent(&prog, i));
        put(",\"sets\":[");
        for (k = 0; k < KEY_N; k++) {
            int n = progress_set(&prog, i, k);
            put(k ? ",{\"done\":" : "{\"done\":");
            num(n);
            color("color", fill_rgb((uint32_t)n, PLACES));
            put("}");
        }
        put("]}");
    }
    put("],\"topics\":[");
    for (i = 0; i < T_N; i++) {
        put(i ? ",{\"seen\":" : "{\"seen\":");
        num(prog.seen[i]);
        uint32_t percent = prog.seen[i] ? prog.hit[i] * 100u / prog.seen[i] : 0;
        field("percent", (int32_t)percent);
        color("color", score_rgb(percent));
        put("}");
    }
    put("]");
    field("streak", prog.streak);
    field("best", prog.best);
    put(",\"review\":[");
    for (i = 0; i < 4 && weakest(&prog, i, &topic, &item); i++) {
        item_name(topic, item, t);
        put(i ? "," : "");
        str(t);
    }
    put("]}");
    return json;
}
void EXPORT(quiz_forget)(void) { progress_reset(&prog); }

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
