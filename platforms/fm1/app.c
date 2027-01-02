/* SPDX-License-Identifier: MPL-2.0 */
/* Wolf Fifths, the app: the modes, the screen and the controls. Part of the platform's unity build, after gfx.c and
 * announce.c. The music and the quiz are in src/core/, which knows nothing of the FM-1. */
#include "fastmath.h"
#include "theory.c"
#include "study.c"
#include "quiz.c"
#include "common.c"
#include "flow.c"
#include "learn.c"
#include "synth.c"
#include "settings.c"
#include "logo.h"

/* the four answers' buttons, side by side on the panel. Outside a question they are what the help says they are */
static const uint8_t ANS_BTN[4] = {B_FX, B_SEL, B_ENV, B_LFO};
static const char *const ANS_NAME[4] = {"FX", "SEL", "ENV", "LFO"};
/* these are the same everywhere: */
#define B_ENTER B_EDIT
#define B_MENU B_HOME
/* and a button for every mode, in the order of MODES; the answers' buttons only outside a question */
static const uint8_t MODE_BTN[M_N] = {B_FX, B_SEL, B_ENV, B_SEQ, B_ARP, B_LFO, B_SAVE, B_GLO};
static const char *const MODE_KEY[M_N] = {"FX", "SEL", "ENV", "SEQ", "ARP", "LFO", "SAVE", "GLO"};

#define RGBX(c) RGB((c) >> 16 & 255u, (c) >> 8 & 255u, (c) & 255u)      /* a colour of common.h */
#define K_ROOT RGBX(C_ROOT)
#define K_TONE RGBX(C_TONE)
#define K_GOOD RGBX(C_GOOD)
#define K_BAD RGBX(C_BAD)
#define K_PAPER RGBX(C_PAPER)
#define K_PANEL RGBX(C_PANEL)
#define K_PICK RGB(24, 60, 88)                      /* behind what is chosen */
#define MODE_RGB(m) RGBX(MODES[m].rgb)

/* ---- saved ---- */
static settings_t set;
static progress_t prog;
static uint8_t set_dirty, prog_dirty;
static uint32_t prog_saved_at, set_saved_at;

/* ---- the screen's state ---- */
enum { O_NONE, O_MENU, O_SET, O_HELP };             /* O_SET: SETTINGS lies over the mode, so a quiz goes on after it */
static struct {
    uint8_t mode, redraw;
    uint32_t keys, btn, touched_at;
    uint8_t note[NKEYS];                 /* the note each held key started */
    int8_t octave;
    char msg[2][24];
    uint32_t msg_until, rec_t;
    uint8_t over, menu_at, help_page;               /* what lies over the mode (O_*); where they are */
    uint8_t scale_on, chord, scale, inv;            /* explore */
    uint8_t lesson, page, trying;                   /* learn; trying: its questions */
    uint8_t deg, pg_on, pg, step, topics;           /* progress: its second page. circle: the chord of the key; the second page, its progression, and the chord in it */
    uint8_t row, ask_new;                           /* settings; ask_new: ASKS_*, what the changes ask for */
    uint16_t held[2];                               /* identify: last shown reading's notes (count, bass) */
    uint8_t id_n, id_note[8];
    uint8_t cell;                                   /* progress: the key pointed at */
} ui;

static flow_t qz;                                   /* the quiz: what is asked and how it goes (flow.h) */

/* ---- MIDI in and the held notes ---- */
static volatile uint32_t midi_held[4];              /* notes held on MIDI, by the audio interrupt */
static volatile uint8_t inq[32];                    /* note-ons from MIDI, for the quiz */
static volatile uint32_t inq_w, inq_r;

static void midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xF0u, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, i;
        if (st == 0x90u && d2) {
            voice_on((int32_t)d1, (uint32_t)settings_vel(&set, (int)d2));
            midi_held[d1 >> 5] |= 1u << (d1 & 31u);
            if (inq_w - inq_r < sizeof inq) {
                inq[inq_w % sizeof inq] = (uint8_t)d1;
                inq_w++;
            }
        } else if (st == 0x80u || st == 0x90u) {
            voice_off((int32_t)d1);
            midi_held[d1 >> 5] &= ~(1u << (d1 & 31u));
        } else if (st == 0xB0u && d1 >= 120u) {     /* all sound / all notes off */
            for (i = 0; i < 128u; i++)
                if (midi_held[i >> 5] >> (i & 31u) & 1u)
                    voice_off((int32_t)i);
            for (i = 0; i < 4u; i++)
                midi_held[i] = 0;
        }
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    midi_in();
    synth_events();
    synth_render(lr, n, master_q12);
}

/* ---- playing an example: notes with their times, by the main loop ---- */
static struct { uint8_t on[PLAY_MAX]; sound_t s[PLAY_MAX]; uint32_t n, t0; uint8_t walk; } pl;      /* walk: a progression, 3 notes a step */

static void pl_stop(void)
{
    uint32_t i;
    for (i = 0; i < pl.n; i++)
        if (pl.on[i] == 1u)
            synth_off(pl.s[i].note);
    pl.n = pl.walk = 0;
}
static void pl_go(int n)                            /* what the core put in pl.s, after pl_stop() */
{
    uint32_t i;
    for (i = 0; i < PLAY_MAX; i++)
        pl.on[i] = 0;
    pl.n = (uint32_t)n;
    pl.t0 = plat_ms();
}
static void pl_run(void)
{
    uint32_t i, t = plat_ms() - pl.t0, busy = 0;
    if (!pl.n)
        return;
    for (i = 0; i < pl.n; i++) {
        if (pl.on[i] == 1u && t >= (uint32_t)pl.s[i].at + pl.s[i].len) {
            synth_off(pl.s[i].note);
            pl.on[i] = 2;
            ui.redraw = 1;
        } else if (!pl.on[i] && t >= pl.s[i].at) {
            synth_on(pl.s[i].note, 96);
            pl.on[i] = 1;
            if (pl.walk)
                ui.step = (uint8_t)(i / 3u);
            ui.redraw = 1;
        }
        busy |= pl.on[i] != 2u;
    }
    if (!busy) {
        if (pl.walk)
            ui.step = 0, ui.redraw = 1;
        pl.n = pl.walk = 0;
    }
}
static int pl_sounding(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < pl.n; i++)
        if (pl.on[i] == 1u && pl.s[i].note == note)
            return 1;
    return 0;
}

void app_panic(void)
{
    uint32_t i;
    pl.n = 0;
    for (i = 0; i < NVOICE; i++)
        voice[i].note = -1;
}

/* the render took nearly all of its time (it shouldn't): let the oldest note go */
void app_overload(void)
{
    uint32_t i;
    voice_t *v = 0;
    for (i = 0; i < NVOICE; i++)
        if (voice[i].note >= 0 && (!v || voice[i].age < v->age))
            v = &voice[i];
    if (v)
        v->note = -1;
}

/* ---- words ---- */
static uint32_t text_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void text_num(char *d, uint32_t v)
{
    char t[12];
    int n = 11;
    t[n] = 0;
    do
        t[--n] = (char)('0' + v % 10u);
    while ((v /= 10u) && n);
    text_cat(d, t + n);
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        char t[52] = "";
        text_cat(t, ui.msg[0]);
        text_cat(t, " ");
        text_cat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* ---- saving ---- */
static mkey_t key(void) { return settings_key(&set); }
static void set_changed(void)                       /* after every change of them */
{
    settings_quiz(&set, &qz);
    synth_sound = set.sound;
    set_dirty = 1;
    ui.redraw = 1;
}
void app_init(void)
{
    uint32_t i;
    for (i = 0; i < sizeof ui; i++)                 /* (the simulator boots again with its RAM as it was) */
        ((uint8_t *)&ui)[i] = 0;
    pl.n = 0;
    set_dirty = prog_dirty = 0;
    synth_init();
    {
        settings_t s = {0};                             /* what an older build saved comes along (settings.c, quiz.c) */
        progress_t p = {0};
        settings_load(&set, &s, plat_store_load(OBJ_SETTINGS, &s, sizeof s));
        progress_load(&prog, &p, plat_store_load(OBJ_PROGRESS, &p, sizeof p));
    }
    synth_sound = set.sound;
    flow_init(&qz, &prog);
    settings_quiz(&set, &qz);
    ui.over = O_MENU;
}
static int save_all(void)
{
    int bad = 0;
    if (set_dirty) {
        set_saved_at = plat_ms();
        if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
            set_dirty = 0;
        else
            bad = 1;
    }
    if (prog_dirty) {
        prog_saved_at = plat_ms();
        if (plat_store_save(OBJ_PROGRESS, &prog, sizeof prog) == 0)
            prog_dirty = 0;
        else
            bad = 1;
    }
    return bad;
}
/* everything is kept by itself: on leaving a mode, or at a quiet moment, but not too often (the flash wears) */
static void autosave(int leaving)
{
    uint32_t now = plat_ms();
    if (pl.n || ui.keys || (!leaving && now - ui.touched_at < 3000u))
        return;
    if ((prog_dirty && (leaving || now - prog_saved_at > 60000u)) || (set_dirty && (leaving || now - set_saved_at > 10000u)))
        save_all();
}

/* ---- explore ---- */
static const shape_t *ex_shape(void) { return ui.scale_on ? &SCALES[ui.scale] : &CHORDS[ui.chord]; }
static void hear_shape(const shape_t *s, note_t root, uint32_t inv, int scale)
{
    pl_stop();
    pl_go(play_shape(s, root, (int)inv, scale, pl.s));
}
static int pg_chord(note_t *root, uint8_t m[TH_MAX]) { return progression_chord(key(), ui.pg, ui.step, root, m); }
static void pg_go(int32_t i, int32_t step)          /* to a progression, and a chord in it */
{
    pl_stop();
    ui.pg = (uint8_t)(i % progressions(key()));
    ui.step = (uint8_t)step;
    ui.redraw = 1;
}
static void pg_say(void)                            /* for the screen reader: its name and its chords */
{
    const progression_t *p = progression(key(), ui.pg);
    char t[16];
    int i;
    if (!ann_on())
        return;
    ann_say(p->name, 0, ANN_NOW);
    for (i = 0; i < p->n; i++) {
        key_roman(key(), p->chord[i], 0, t);
        ann_say(t, 0, 0);
    }
}
static void circle_chord(const shape_t **s, note_t *root) { *s = &CHORDS[key_chord(key(), ui.deg, 0, root)]; }

/* ---- the quiz ---- */
static int is_quiz(void) { return ui.mode == M_QUIZ || ui.mode == M_EAR || (ui.mode == M_LEARN && ui.trying); }

static void q_hear(void)
{
    pl_stop();
    pl_go(flow_hear(&qz, pl.s));
}
static void q_speak(void)
{
    char t[96] = "";
    int i;
    if (!qz.live)
        return;
    text_cat(t, qz.q.prompt[0]);
    text_cat(t, " ");
    text_cat(t, qz.q.prompt[1]);
    ann_say(t, 0, ANN_NOW);
    t[0] = 0;
    for (i = 0; i < qz.q.choice_n; i++) {
        text_cat(t, qz.q.choice[i]);
        text_cat(t, ". ");
    }
    if (t[0])
        ann_say(t, 0, 0);
}
/* what the quiz asks for, after each call to it */
static void q_do(void)
{
    uint32_t out = qz.out;
    qz.out = 0;
    if (out)
        ui.redraw = 1;
    if (out & FLOW_STOP)
        pl_stop();
    if (out & FLOW_BACK)
        ui.msg_until = 0;
    if (out & FLOW_HEAR)
        q_hear();
    if (out & FLOW_SCORED)
        prog_dirty = 1;
    if (out & FLOW_WON) {
        pl_stop();
        pl_go(play_line(FANFARE, FANFARE_N, FANFARE_MS, 1, pl.s));
        if (qz.lesson >= 0 && !(set.learned >> ui.lesson & 1u)) {
            set.learned |= 1u << ui.lesson;
            set_dirty = 1;
        }
        if (ann_on())
            ann_say(PUNS[qz.pun].say, 0, ANN_NOW);
    }
    if (out & FLOW_ASK)
        q_speak();
    if ((out & FLOW_VERDICT) && ann_on())
        ann_say(!qz.missed ? SAID_RIGHT : "THE ANSWER. ", qz.missed && qz.q.answer == A_CHOICE ? qz.q.choice[qz.q.right] : 0, ANN_NOW);
}
static void q_new(void) { flow_new(&qz, plat_ms()); q_do(); }
static void lesson_go(int32_t lesson, int32_t page);
static void q_enter(void)
{
    if (qz.won && qz.lesson >= 0 && !flow_in_history(&qz)) {     /* learned: on to the next */
        lesson_go(ui.lesson + 1, LP_WHAT);
        return;
    }
    flow_enter(&qz, plat_ms());
    q_do();
}
static void q_note(int32_t midi)
{
    if (!is_quiz() || ui.over)
        return;
    flow_note(&qz, midi, plat_ms());
    q_do();
}

/* ---- input ---- */
static uint8_t wrap(int32_t v, int32_t n) { v %= n; return (uint8_t)(v < 0 ? v + n : v); }

static void quiz_start(int ear, int lesson)
{
    qz.lesson = (int8_t)lesson;
    qz.goal = lesson < 0 ? 0 : LESSON_GOAL;
    flow_start(&qz, ear, plat_ms());
    q_do();
}
static void over_close(void)
{
    int asked = ui.over == O_SET || ui.over == O_HELP;
    ui.over = O_NONE;
    if (asked)
        autosave(1);
    if (is_quiz() && flow_changed(&qz, ui.ask_new, plat_ms()))
        q_do();
    ui.ask_new = 0;
}
static void mode_go(uint32_t m)
{
    pl_stop();
    if (m == M_SETTINGS) {
        ui.over = O_SET;
        ui.redraw = 1;
        if (ann_on())
            ann_say(MODES[m].name, 0, ANN_NOW);
        return;
    }
    autosave(1);
    ui.mode = (uint8_t)m;
    ui.over = O_NONE;
    ui.trying = ui.ask_new = ui.pg_on = ui.step = ui.topics = 0;
    ui.cell = (uint8_t)flow_last_key(&qz);
    ui.id_n = 0;                                    /* IDENTIFY begins on its first page */
    ui.held[0] = 0;
    ui.msg_until = 0;
    ui.redraw = 1;
    if (ann_on())
        ann_say(MODES[m].name, 0, ANN_NOW);
    if (is_quiz())
        quiz_start(m == M_EAR, -1);
}
static const shape_t *lesson_shape(void) { return &SCALES[scale_find(LESSONS[ui.lesson].scale)]; }
static void lesson_say(void)
{
    const lesson_t *l = &LESSONS[ui.lesson];
    const char *const *text = lesson_lines(l, lesson_page(l, ui.page, 0));
    char t[40];
    int i;
    if (!ann_on())
        return;
    ann_say(l->scale, 0, ANN_NOW);
    ann_say(lesson_title(l, ui.page), 0, 0);
    if (lesson_page(l, ui.page, 0) == LP_STEPS) {
        scale_steps(lesson_shape(), t);
        ann_say(t, 0, 0);
    }
    for (i = 0; i < LESSON_LINES && text[i]; i++)
        ann_say(text[i], 0, 0);
}
static void lesson_go(int32_t lesson, int32_t page)
{
    pl_stop();
    if (wrap(lesson, LESSON_N) != ui.lesson) {      /* the same kind of page: they have more or fewer tunes */
        int32_t kind = page ? lesson_page(&LESSONS[ui.lesson], page, 0) : 0;
        ui.lesson = wrap(lesson, LESSON_N);
        for (page = 0; lesson_page(&LESSONS[ui.lesson], page, 0) != kind; page++)
            ;
    }
    ui.page = (uint8_t)clamp(page, 0, lesson_pages(&LESSONS[ui.lesson]) - 1);
    ui.trying = 0;
    ui.redraw = 1;
    lesson_say();
}
static void lesson_hear(void)
{
    const tune_t *tune = 0;
    if (lesson_page(&LESSONS[ui.lesson], ui.page, &tune) == LP_TUNE) {
        pl_stop();
        pl_go(tune_notes(tune, key().tonic, pl.s));
    } else {
        hear_shape(lesson_shape(), key().tonic, 0, 1);
    }
}

static void key_set(mkey_t k)
{
    char t[16];
    settings_set_key(&set, k);
    set_changed();
    if (ui.deg >= key_chords(key()))
        ui.deg = 0;
    if (ui.mode == M_CIRCLE)
        pg_go(ui.pg < progressions(key()) ? ui.pg : 0, 0);
    key_name(key(), t);
    if (ann_on())
        ann_later(t, ANN_NOW, 250, plat_ms());
}
static void sound_step(int32_t e)
{
    setting_turn(&set, SR_SOUND, e);
    set_changed();
    app_say("SOUND", SOUND_NAME[set.sound]);
}
static int key_locked(int32_t row) { return row == SR_KEY && is_quiz(); }     /* a quiz keeps its key: the settings lie over it */
static void setting_step(int32_t row, int32_t e)     /* e: 0 the next, and round */
{
    if (key_locked(row))
        return;
    if (!(e ? setting_turn(&set, row, e) : setting_next(&set, row)))
        app_say("KEEP ONE", "TOPIC ON");
    set_changed();
    if (ui.deg >= key_chords(key()))
        ui.deg = 0;
    if (ui.pg >= progressions(key()))
        ui.pg = ui.step = 0;
    ui.ask_new |= (uint8_t)setting_asks(row);
    if (ann_on())
        ann_later(setting_value(&set, row), ANN_NOW, 200, plat_ms());
}
static void app_level(void)
{
    char t[12] = "LEVEL ";
    text_num(t, set.level);
    app_say(t, LEVEL_NAME[set.level - 1u]);
}
static void drill_step(int32_t e)
{
    flow_drill(&qz, e, plat_ms());
    q_do();
    app_say("TOPIC", qz.drill < 0 ? "ALL" : TOPIC_NAME[qz.drill]);
}

/* ---- the help: a page for each mode, but one for QUIZ and EAR, and one for what is the same everywhere. A line for
 * each control: the knobs, then the buttons in the order of the panel. What has a third word is in the bottom row, too,
 * so that the two can't disagree ---- */
#define HELP_ROWS 9
#define HELP_ALL M_N                                /* the page of the controls that never change */
typedef struct { const char *control, *does, *foot; } help_t;
static const help_t HELP[M_N + 1][HELP_ROWS] = {
    {{"SELECT K1", "SHAPE", "SELECT SHAPE"}, {"ALGORITHM", "RELATIVE KEY", 0}, {"K2", "CHORD OR SCALE", "K2 SCALES"}, {"K3", "KEY: THE ROOT", 0}, {"K4", "INVERSION", 0},
     {"PLAY", "HEAR IT, STOP", "PLAY HEAR"}},
    {{"SELECT K1", "PAGE", "SELECT PAGE"}, {"ALGORITHM", "RELATIVE KEY", 0}, {"K2", "LESSON", "K2 LESSON"}, {"K3", "KEY", 0}, {"EDIT", "NEXT PAGE", 0},
     {"PLAY", "HEAR IT, STOP", "PLAY HEAR"}},
    {{"SELECT K1", "KEY, NEXT CHORD", "SELECT KEY"}, {"ALGORITHM", "RELATIVE KEY", 0}, {"K2", "CHORD", "K2 CHORD"},
     {"K3", "PARALLEL KEY, KEY", 0}, {"PLAY", "HEAR IT, STOP", 0}, {"ENV", "PROGRESSIONS", "ENV MORE"}},
    {{"SELECT K1", "CHOOSE ANSWER", 0}, {"K2 OCT-", "HISTORY", 0}, {"K3", "TOPIC", 0}, {"K4", "LEVEL 1-5", 0},
     {"FX SEL ENV LFO", "ANSWER 1 2 3 4", 0}, {"EDIT OCT+", "ENTER / NEXT", 0}, {"PLAY", "HEAR IT, STOP", 0}, {"REC", "SHOW ANSWER", 0}},
    {{0}},                                          /* EAR: on the page of QUIZ */
    {{"KEYS, MIDI", "HOLD NOTES", 0}, {"PLAY", "HEAR THEM, STOP", "PLAY HEAR"}, {"REC LFO", "CLEAR", "REC CLEAR"}},
    {{"SELECT K1", "KEY", 0}, {"SAVE", "TOPICS", 0}, {"HOLD REC", SAID_OVER, 0}},
    {{"SELECT", "ROW", "SELECT ROW"}, {"K1", "CHANGE", "K1 CHANGE"}, {"EDIT", "CHANGE. KEY: MINOR", 0}, {"GLO", "HELP", 0}, {"HOME", "BACK", 0}},
    {{"PRESETS", "SOUND", 0}, {"FX SEL", "EXPLORE, LEARN", 0}, {"ENV LFO", "CIRCLE, IDENTIFY", 0}, {"EDIT", "ENTER", 0},
     {"GLO", "SETTINGS, HELP", 0}, {"HOME", "MENU, AND BACK", 0}, {"SAVE", "PROGRESS", 0}, {"ARP SEQ", "EAR, QUIZ", 0},
     {"OCT- OCT+", "MOVE THE KEYS", 0}},
};
static uint8_t help_of(uint32_t mode) { return (uint8_t)(mode == M_EAR ? M_QUIZ : mode); }
static const char *help_name(void)
{
    return ui.help_page == HELP_ALL ? "EVERYWHERE" : ui.help_page == M_QUIZ ? "QUIZ & EAR" : MODES[ui.help_page].name;
}
static void help_speak(void)
{
    int i;
    if (!ann_on())
        return;
    ann_say("HELP. ", help_name(), ANN_NOW);
    for (i = 0; i < HELP_ROWS && HELP[ui.help_page][i].control; i++) {
        char t[48] = "";
        text_cat(t, HELP[ui.help_page][i].control);
        text_cat(t, ": ");
        ann_say(t, HELP[ui.help_page][i].does, 0);
    }
}

static void turned(uint32_t enc, int32_t e)
{
    int main_knob = enc == EN_SELECT;
    ui.redraw = 1;
    if (enc == EN_PRESET) {
        sound_step(e);
        return;
    }
    if (ui.over == O_HELP) {                        /* any other knob turns to the other pages */
        do
            ui.help_page = wrap(ui.help_page + (e > 0 ? 1 : -1), M_N + 1);
        while (ui.help_page < M_N && help_of(ui.help_page) != ui.help_page);
        help_speak();
        return;
    }
    if (ui.over == O_MENU) {
        ui.menu_at = wrap(ui.menu_at + e, M_N);
        if (ann_on())
            ann_later(MODES[ui.menu_at].name, ANN_NOW, 200, plat_ms());
        return;
    }
    if (ui.over == O_SET) {
        if (main_knob)
            ui.row = (uint8_t)clamp(ui.row + e, 0, SETTING_N - 1);
        else
            setting_step(ui.row, e > 0 ? 1 : -1);
        if (main_knob && ann_on())
            ann_later(setting_name(ui.row), ANN_NOW, 200, plat_ms());
        return;
    }
    main_knob |= enc == EN_K1;                      /* K1 does what SELECT does */
    if (is_quiz()) {
        if (main_knob) {
            if (flow_turn(&qz, e) && ann_on())
                ann_later(qz.q.choice[qz.pick], ANN_NOW, 200, plat_ms());
            q_do();
        } else if (enc == EN_K2) {
            flow_history(&qz, e, plat_ms());
            q_do();
        } else if (qz.lesson >= 0) {
            ;                                       /* a lesson has its own topic and level */
        } else if (enc == EN_K3) {
            drill_step(e);
        } else if (enc == EN_K4) {
            uint8_t was = set.level;
            setting_turn(&set, SR_LEVEL, e);
            if (set.level != was) {
                set_changed();
                q_new();
            }
            app_level();
        }
        return;
    }
    switch (ui.mode) {
    case M_EXPLORE:
        if (enc == EN_K3 || enc == EN_ALGO) {
            key_set(enc == EN_K3 ? key_up(key(), e) : key_relative(key()));
        } else if (enc == EN_K2) {
            ui.scale_on ^= 1u;
        } else if (main_knob) {
            if (ui.scale_on)
                ui.scale = wrap(ui.scale + e, SCALE_N);
            else
                ui.chord = wrap(ui.chord + e, CHORD_N);
            ui.inv = 0;
        } else if (enc == EN_K4 && !ui.scale_on) {
            ui.inv = wrap(ui.inv + e, ex_shape()->n);
        }
        if (ann_on()) {
            char t[40];
            note_name(key().tonic, t);
            text_cat(t, " ");
            text_cat(t, ex_shape()->name);
            ann_later(t, ANN_NOW, 250, plat_ms());
        }
        break;
    case M_LEARN:
        if (enc == EN_K3 || enc == EN_ALGO)
            key_set(enc == EN_K3 ? key_up(key(), e) : key_relative(key()));
        else if (main_knob)
            lesson_go(ui.lesson, ui.page + e);
        else if (enc == EN_K2)
            lesson_go(ui.lesson + e, ui.page);
        break;
    case M_CIRCLE:
        if (ui.pg_on && main_knob) {                /* chord by chord, each heard */
            uint8_t m[TH_MAX];
            note_t r;
            int c;
            char t[24];
            pg_go(ui.pg, wrap(ui.step + e, progression(key(), ui.pg)->n));
            c = pg_chord(&r, m);
            pl_go(play_line(m, 3, 0, 1, pl.s));
            chord_label(&CHORDS[c], r, 0, t);
            if (ann_on())
                ann_later(t, ANN_NOW, 250, plat_ms());
        } else if (ui.pg_on && enc == EN_K2) {
            pg_go(wrap(ui.pg + e, progressions(key())), 0);
            pg_say();
        } else if (ui.pg_on && enc == EN_K3) {
            key_set(key_fifth(key(), e > 0 ? 1 : -1));
        } else if (main_knob) {
            key_set(key_fifth(key(), e > 0 ? 1 : -1));
        } else if (enc == EN_K2) {
            ui.deg = wrap(ui.deg + e, key_chords(key()));
        } else if (enc == EN_K3 || enc == EN_ALGO) {
            ui.deg = 0;
            key_set(enc == EN_K3 ? key_parallel(key()) : key_relative(key()));
        }
        break;
    case M_PROGRESS:
        if (main_knob && !ui.topics)
            ui.cell = wrap(ui.cell + e, KEY_N);
        break;
    default:
        break;
    }
}

static void pressed(uint32_t b)
{
    uint32_t m, pick = 4;
    ui.redraw = 1;
    ui.msg_until = 0;
    if (b == B_MENU) {                              /* the menu; from there, the settings or the help, back */
        if (ui.over) {
            over_close();
        } else {
            ui.over = O_MENU;
            ui.menu_at = ui.mode;
            if (ann_on())
                ann_say("MENU. ", MODES[ui.menu_at].name, ANN_NOW);
        }
        return;
    }
    if (b == MODE_BTN[M_SETTINGS]) {                /* the settings; then the help of the mode below; and round */
        if (ui.over == O_SET) {
            ui.help_page = help_of(ui.mode);
            ui.over = O_HELP;
            help_speak();
        } else {
            mode_go(M_SETTINGS);
        }
        return;
    }
    for (m = 0; m < 4u; m++)
        pick = ANS_BTN[m] == b ? m : pick;
    for (m = 0; m < M_N && MODE_BTN[m] != b; m++)
        ;
    if (m < M_N && (ui.over || pick == 4u || !is_quiz())) {  /* (in a question FX SEL ENV LFO are the answers) */
        if (m != ui.mode || ui.trying)
            mode_go(m);
        else if (ui.mode == M_IDENT)                /* its first page again */
            mode_go(m);
        else if (ui.mode == M_CIRCLE && !ui.over) { /* its two pages */
            pg_go(ui.pg, 0);
            ui.pg_on ^= 1u;
            if (ui.pg_on)
                pg_say();
        } else if (ui.mode == M_PROGRESS && !ui.over) {
            ui.topics ^= 1u;
        } else if (ui.over)                         /* it goes on as it was: a slip would lose the count and the history */
            over_close();
        return;
    }
    if (is_quiz() && !ui.over && (b == B_OCTDN || b == B_OCTUP)) {     /* the question before, the next; OCT+ is EDIT at the newest */
        if (b == B_OCTUP && !flow_in_history(&qz)) {
            if (flow_can_enter(&qz))
                q_enter();
        } else {
            flow_history(&qz, b == B_OCTUP ? 1 : -1, plat_ms());
            q_do();
        }
        return;
    }
    if (b == B_OCTDN || b == B_OCTUP) {
        char t[3];
        ui.octave = (int8_t)clamp(ui.octave + (b == B_OCTUP ? 1 : -1), -2, 2);
        t[0] = ui.octave < 0 ? '-' : '+';
        t[1] = (char)('0' + (ui.octave < 0 ? -ui.octave : ui.octave));
        t[2] = 0;
        app_say("OCTAVE", t);
        return;
    }
    if (ui.over == O_MENU) {                        /* the mode it was opened from goes on as it was */
        if (b == B_ENTER && ui.menu_at == ui.mode && !ui.trying)
            over_close();
        else if (b == B_ENTER)
            mode_go(ui.menu_at);
        return;
    }
    if (ui.over == O_SET) {
        if (b == B_ENTER)
            setting_step(ui.row, 0);
        return;
    }
    if (ui.over) {                                  /* the help: EDIT, PLAY and REC close it, too */
        over_close();
        return;
    }
    if (b == B_PLAY && pl.n && !(is_quiz() && qz.won)) {     /* PLAY/STOP; a progression is back at its beginning. Not the fanfare */
        if (pl.walk)
            pg_go(ui.pg, 0);
        pl_stop();
        return;
    }
    if (is_quiz()) {
        if (pick < 4u) {
            flow_pick(&qz, (int)pick);
            q_do();
        } else if (b == B_ENTER) {
            q_enter();
        } else if (b == B_PLAY && qz.live) {
            q_hear();
        } else if (b == B_REC) {
            flow_reveal(&qz);
            q_do();
        }
        return;
    }
    switch (ui.mode) {
    case M_EXPLORE:
        if (b == B_PLAY)
            hear_shape(ex_shape(), key().tonic, ui.inv, ui.scale_on);
        break;
    case M_LEARN:
        if (b == B_PLAY)
            lesson_hear();
        else if (b == B_ENTER && lesson_page(&LESSONS[ui.lesson], ui.page, 0) != LP_TRY)
            lesson_go(ui.lesson, ui.page + 1);
        else if (b == B_ENTER)
            ui.trying = 1, quiz_start(0, scale_find(LESSONS[ui.lesson].scale));
        break;
    case M_CIRCLE:
        if (b == B_PLAY && ui.pg_on) {
            pg_go(ui.pg, 0);
            pl_go(progression_play(key(), ui.pg, pl.s));
            pl.walk = 1;
        } else if (b == B_PLAY) {
            const shape_t *s;
            note_t r;
            circle_chord(&s, &r);
            hear_shape(s, r, 0, 0);
        }
        break;
    case M_IDENT:
        if (b == B_PLAY && ui.id_n) {
            pl_stop();
            pl_go(play_line(ui.id_note, ui.id_n, PLAY_HELD, 1, pl.s));
        } else if (b == B_REC) {
            ui.id_n = 0;
        }
        break;
    default:
        break;
    }
}

static void ident_update(void)                      /* the notes held now; the last ones stay when they are let go */
{
    uint8_t m[8];
    uint32_t n = 0, i, k;
    for (i = 0; i < 128u && n < 8u; i++) {
        uint32_t on = midi_held[i >> 5] >> (i & 31u) & 1u;
        for (k = 0; k < NKEYS; k++)
            on |= (ui.keys >> k & 1u) && ui.note[k] == i;
        if (on)
            m[n++] = (uint8_t)i;
    }
    if (n < 1u || (n < ui.id_n && ui.held[0]))      /* letting go: keep the fullest */
        goto out;
    for (k = 0, i = n != ui.id_n; i == 0 && k < n; k++)
        i = m[k] != ui.id_note[k];
    if (i) {
        for (k = 0; k < n; k++)
            ui.id_note[k] = m[k];
        ui.id_n = (uint8_t)n;
        ui.redraw = 1;
    }
out:
    ui.held[0] = (uint16_t)n;
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k, v;
        if ((keys & bit) && !(ui.keys & bit)) {
            ui.note[k] = (uint8_t)(53 + (int32_t)k + 12 * ui.octave);
            v = (uint32_t)settings_vel(&set, (int)touch_vel(k));
            synth_on(ui.note[k], v);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)ui.note[k] << 16 | v << 24, TO_USB);
            q_note(ui.note[k]);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            synth_off(ui.note[k]);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)ui.note[k] << 16, TO_USB);
        }
    }
    if (keys != ui.keys || btn != ui.btn) {
        ui.redraw = 1;
        ui.touched_at = now;
        qz.rng = qz.rng * 1664525u + now + keys;
    }
    ui.keys = keys;
    while (inq_r != inq_w) {
        q_note(inq[inq_r % sizeof inq]);
        inq_r++;
        ui.touched_at = now;
        ui.redraw = 1;
    }
    for (k = 0; k < NB; k++)
        if ((btn >> k & 1u) && !(ui.btn >> k & 1u))
            pressed(k);
    if (ui.mode == M_PROGRESS && !ui.over && (btn >> B_REC & 1u)) {   /* REC held two seconds: start over */
        if (!ui.rec_t)
            ui.rec_t = now | 1u;
        else if (ui.rec_t != 2u && now - ui.rec_t > 2000u) {
            ui.rec_t = 2u;
            progress_reset(&prog);
            prog_dirty = 1;
            app_say(save_all() ? "RESET, NOT SAVED" : "PROGRESS RESET", "");
        }
    } else {
        ui.rec_t = 0;
    }
    ui.btn = btn;
    for (k = 0; k < NE; k++)
        if ((e = plat_enc((int)k)) != 0) {
            ui.touched_at = now;
            turned(k, e);
        }
    if (ui.mode == M_IDENT && !ui.over)
        ident_update();
    pl_run();
}
void app_input_only(void) { input(); }

/* ---- drawing ---- */
static void text_mid(int32_t x, int32_t w, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x + (w - text_w(f, s)) / 2, y, f, s, c);
}
static void text_fit(int32_t y, const char *s, uint16_t c)    /* large, or smaller when it would not fit */
{
    int big = text_w(&FONT_M, s) <= 232;
    text_mid(0, 240, big ? y : y + 5, big ? &FONT_M : &FONT_B, s, c);
}
static void frame_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}
/* notes in boxes across the screen: the name, and its degree under it; have: how many are filled in (-1 all) */
static void note_row(int32_t y, const shape_t *s, note_t root)
{
    int32_t n = s->n, w = 236 / n, i;
    w = w > 46 ? 46 : w;
    for (i = 0; i < n; i++) {
        char t[8];
        int32_t x = (240 - w * n) / 2 + i * w;
        note_name(shape_note(s, root, i), t);
        cv_rect(x + 1, y, w - 2, 42, K_PANEL);
        cv_rect(x + 1, y, w - 2, 3, i ? K_TONE : K_ROOT);
        text_mid(x, w, y + 7, w > 34 ? &FONT_M : &FONT_B, t, C_WHITE);
        text_mid(x, w, y + 28, &FONT_XS, DEGREE[s->iv[i]], C_GRAY);
    }
}

/* the keys' colours: 0 none */
static uint16_t kc[NKEYS];
static void key_colours(void)
{
    uint32_t k, now = plat_ms();
    uint16_t mask = 0;
    int root = -1;
    uint8_t m[TH_MAX + 1];
    uint32_t n = 0;
    int32_t shift = 12 * ui.octave;
    int asking = is_quiz() && !ui.over;
    if (ui.over == O_MENU || ui.over == O_HELP) {
        ;
    } else if (ui.over == O_SET) {                  /* the key's own notes, while it is being chosen */
        if (ui.row != SR_KEY && ui.row != SR_LIGHTS)     /* (to see how dim the keys are, too) */
            goto keys;
        root = note_pc(key().tonic);
        mask = shape_mask(&SCALES[key().minor], key().tonic);
    } else if (ui.mode == M_EXPLORE) {
        root = note_pc(key().tonic);
        if (ui.scale_on)
            mask = shape_mask(ex_shape(), key().tonic);
        else
            n = (uint32_t)voicing(ex_shape(), key().tonic, ui.inv, m), shift = 0;
    } else if (ui.mode == M_LEARN && !ui.trying) {
        root = note_pc(key().tonic);
        mask = shape_mask(lesson_shape(), key().tonic);
    } else if (ui.mode == M_CIRCLE) {
        const shape_t *s;
        note_t r;
        if (ui.pg_on)
            pg_chord(&r, m), n = 3;
        else
            circle_chord(&s, &r), n = (uint32_t)voicing(s, r, 0, m);
        root = note_pc(r);
        shift = 0;
    } else if (ui.mode == M_IDENT) {
        n = ui.id_n;
        for (k = 0; k < n; k++)
            m[k] = ui.id_note[k];
    }
keys:
    for (k = 0; k < NKEYS; k++) {
        int32_t note = 53 + (int32_t)k + shift, live = 53 + (int32_t)k + 12 * ui.octave;
        uint32_t i;
        kc[k] = 0;
        if (mask >> (note + 24) % 12 & 1u)
            kc[k] = K_TONE;
        for (i = 0; i < n; i++)
            if (m[i] == note)
                kc[k] = K_TONE;
        if (kc[k] && (note + 24) % 12 == root)
            kc[k] = K_ROOT;
        if (asking && qz.live) {
            uint32_t pc = (uint32_t)(live + 24) % 12u;
            if (qz.state != QS_ASK) {               /* the answer, where it sounds */
                for (i = 0; i < qz.q.midi_n; i++)
                    if (qz.q.answer == A_CHOICE || qz.q.topic == T_CHORD || qz.q.topic == T_SCALE || qz.q.topic == T_STEPS || qz.q.topic == T_DIATONIC)
                        kc[k] = qz.q.midi[i] == 53u + k ? K_GOOD : kc[k];
                if (qz.q.answer == A_PLAY && !kc[k] && (qz.q.mask >> pc & 1u))
                    kc[k] = K_GOOD;
            } else if (qz.q.answer == A_PLAY) {
                if (qz.q.ordered ? 0 : (qz.a.got >> pc & 1u))
                    kc[k] = K_GOOD;
                else if (flow_start_key(&qz) == (int32_t)(53u + k))
                    kc[k] = K_ROOT;                 /* where a scale begins: as far down as it fits going up */
                if (qz.bad_key == live && now < qz.bad_until)
                    kc[k] = K_BAD;
            }
        }
        if (pl.n && !(is_quiz() && qz.live && qz.state == QS_ASK) && pl_sounding(53u + k))
            kc[k] = C_WHITE;
        if ((ui.keys >> k & 1u) && kc[k] != K_BAD && kc[k] != K_GOOD)
            kc[k] = RGBX(C_HELD);
    }
}
static const uint16_t DIM_NS[LIGHTS_N] = {500, 1000, 1600, 2400, 3200, 4000};     /* all the FM-1 can, 500 .. 4,000 */
static uint32_t glow, bright;                       /* the buttons' lights (the simulator's scripts look) */
static void lights(void)
{
    /* the ones that do something on this page glow; bright: where you are, a question's answers, and what
     * sends one or goes on. HOME, OCT and the other modes' buttons work everywhere, unlit: the menu shows them */
    uint32_t k, on = 0, dim = 0, btn = 0, use = 0;
    int asking = is_quiz() && !ui.over, scale = ui.over == O_SET || (ui.mode == M_EXPLORE && ui.scale_on) || (ui.mode == M_LEARN && !ui.trying);
    for (k = 0; k < NKEYS; k++) {
        if (!kc[k])
            continue;
        if (scale && kc[k] == K_TONE)
            dim |= 1u << k;                         /* a scale: its root bright, the rest dim */
        else
            on |= 1u << k;
    }
    if (ui.over == O_MENU)
        btn = 1u << B_MENU;
    else if (ui.over)
        btn = 1u << MODE_BTN[M_SETTINGS];
    else if (!asking || ui.mode != M_LEARN)         /* (in a lesson's questions SEL is an answer) */
        btn = 1u << MODE_BTN[ui.mode];
    if (asking) {
        use = (qz.live ? 1u << B_PLAY : 0) | (flow_can_reveal(&qz) ? 1u << B_REC : 0);
        use |= flow_can_back(&qz) ? 1u << B_OCTDN : 0;
        btn |= flow_can_enter(&qz) ? 1u << B_ENTER | 1u << B_OCTUP : 0;      /* send the answer, or on to the next */
        for (k = 0; qz.live && k < qz.q.choice_n; k++)   /* to choose from; then the right one */
            if (qz.state == QS_ASK || k == qz.q.right)
                btn |= 1u << ANS_BTN[k];
    } else if (ui.over) {
        use = 1u << B_MENU | (ui.over == O_HELP || (ui.over == O_SET && key_locked(ui.row)) ? 0 : 1u << B_ENTER);
        for (k = 0; k < M_N && ui.over == O_MENU; k++)
            use |= 1u << MODE_BTN[k];
    } else if (ui.mode == M_PROGRESS) {
        use = 1u << B_REC;
    } else if (ui.mode == M_IDENT) {
        use = ui.id_n ? 1u << B_PLAY | 1u << B_REC : 0;
    } else {
        use = 1u << B_PLAY | (ui.mode == M_LEARN ? 1u << B_ENTER : 0);
    }
    plat_dim_ns(DIM_NS[set.lights - 1u]);
    bright = btn;
    glow = use & ~btn;
    plat_lights(btn | ui.btn, on, use, dim, 1);
}

static void draw_keys(void)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
    static const uint8_t AT[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
    uint32_t i;
    cv_begin(240, 48, C_BLACK);
    for (i = 0; i < 16u; i++) {
        uint16_t c = kc[WK[i]];
        cv_rect((int32_t)i * 15, 2, 14, 44, c ? c : K_PAPER);
        if (WK[i] % 12u == 7u)                      /* C: a mark to find the octave by */
            cv_text((int32_t)i * 15 + 3, 31, &FONT_XS, "C", C_DIM);
    }
    for (i = 0; i < 11u; i++) {
        uint16_t c = kc[BK[i]];
        int32_t x = AT[i] * 15 + 10;
        cv_rect(x - 1, 2, 11, 28, C_BLACK);
        cv_rect(x, 2, 9, 27, c ? c : RGB(44, 44, 52));
    }
    cv_blit(0, 172);
}

static void draw_explore(void)
{
    const shape_t *s = ex_shape();
    note_t r = key().tonic;
    char t[40];
    note_name(r, t);
    if (ui.scale_on) {
        text_mid(0, 240, 4, &FONT_L, t, K_ROOT);
        text_mid(0, 240, 42, &FONT_B, s->name, C_WHITE);
    } else {
        chord_label(s, r, ui.inv, t);
        text_mid(0, 240, 4, &FONT_L, t, K_ROOT);
        text_mid(0, 240, 42, &FONT_B, s->name, C_WHITE);
    }
    note_row(66, s, r);
    if (ui.scale_on) {                              /* the steps between its notes */
        scale_steps(s, t);
        text_mid(0, 240, 118, &FONT_S, t, C_GRAY);
    } else {
        text_mid(0, 240, 118, &FONT_S, INVERSION[ui.inv], C_GRAY);
    }
}

static int32_t roman(int32_t x, int32_t y, const felucca_font_t *f, int32_t i, uint16_t c)     /* a chord's numeral; the fonts have no degree sign: a small raised o */
{
    char t[16];
    int32_t n = 0, dim;
    key_roman(key(), (int)i, 0, t);
    while (t[n] && t[n] != ' ')
        n++;
    dim = t[n];
    t[n] = 0;
    x = cv_text(x, y, f, t, c);
    return dim ? cv_text(x + 1, y - 3, f, "o", c) : x;
}
/* a progression, a chord in each row; the twelve bars of a blues by fours, as they are written */
static void draw_progression(void)
{
    const progression_t *p = progression(key(), ui.pg);
    int32_t i, bars = p->n > 8, step = p->n > 4 ? 14 : 20;
    cv_text(148, p->n > 4 ? 0 : 2, &FONT_B, p->name, K_ROOT);
    for (i = 0; i < p->n; i++) {
        int32_t x = bars ? 148 + i % 4 * 23 : 148, y = bars ? 20 + i / 4 * 29 : 18 + i * step;
        uint16_t gray = i == ui.step ? C_WHITE : C_GRAY;
        note_t r;
        char t[24];
        chord_label(&CHORDS[key_chord(key(), p->chord[i], 0, &r)], r, 0, t);
        if (i == ui.step)
            cv_rect(x, y, bars ? 22 : 92, bars ? 28 : step - 1, K_PICK);
        roman(x + 4, y + (bars ? 0 : p->n > 4 ? -1 : 2), &FONT_XS, p->chord[i], gray);
        cv_text(x + (bars ? 4 : 34), y + (bars ? 13 : p->n > 4 ? -1 : 1), bars ? &FONT_XS : &FONT_B, t, i == ui.step ? C_WHITE : K_TONE);
    }
    for (i = 0; i < 2; i++)
        cv_text(148, (p->n > 4 && !bars ? 130 : 114) + i * 14, &FONT_XS, p->heard[i], C_GRAY);
}
static void draw_circle(void)
{
    static const int8_t SX[12] = {0, 50, 87, 100, 87, 50, 0, -50, -87, -100, -87, -50};
    static const int8_t CY[12] = {-100, -87, -50, 0, 50, 87, 100, 87, 50, 0, -50, -87};
    mkey_t k = key();
    int32_t sig = key_sig(k), here = (sig + 12) % 12, p, i, rows = key_chords(k), step = rows > 7 ? 14 : 17, y0 = rows > 7 ? 18 : 22, at = -1;
    char t[24];
    note_t r;
    int inner = 0;
    if (ui.pg_on) {                                  /* where the chord is */
        uint8_t m[TH_MAX];
        int c = pg_chord(&r, m);
        at = circle_place(c, r, &inner);
    }
    for (p = 0; p < 12; p++) {
        int32_t d = (p - here + 12) % 12, w, ring;
        int32_t f = circle_key(sig, p);
        int near = d == 0 || d == 1 || d == 11;      /* the key and its neighbours: I, IV and V; inside, i, iv and v */
        for (ring = 0; ring < 2; ring++) {
            int own = ring == k.minor;               /* the ring of the key's own mode; on the other one, its relatives */
            const felucca_font_t *font = ring ? &FONT_XS : &FONT_B;
            int32_t x = 74 + SX[p] * (ring ? 41 : 60) / 100, y = 72 + CY[p] * (ring ? 37 : 60) / 100;
            y += !ring ? 0 : p == 0 ? -4 : p == 6 ? 4 : 0;
            /* (the chord that is lit as the chord is spelled: V of C# minor is G#, not Ab) */
            note_name(p == at && ring == inner ? r : ring ? key_relative_minor(f) : (note_t)f, t);
            text_cat(t, ring ? "m" : "");
            w = text_w(font, t);
            if (own && (ring ? d == 0 : near))
                cv_rect(x - (ring ? w / 2 + 2 : 13), y - (ring ? 7 : 9), ring ? w + 4 : 26, ring ? 14 : 18, d ? RGB(70, 52, 24) : K_ROOT);
            if (p == at && ring == inner)
                cv_rect(x - (ring ? w / 2 + 3 : 13), y - (ring ? 7 : 9), ring ? w + 6 : 26, ring ? 14 : 18, C_WHITE);
            cv_text(x - w / 2, y - (ring ? 7 : 8), font, t, p == at && ring == inner ? C_BLACK : own ? d == 0 ? C_BLACK : near ? K_ROOT : ring ? C_DIM : C_GRAY
                                                              : d == 0 ? C_WHITE : near ? K_TONE : ring ? C_DIM : C_GRAY);
        }
    }
    t[0] = 0;
    text_num(t, (uint32_t)(sig < 0 ? -sig : sig));
    text_cat(t, sig < 0 ? "b" : sig ? "#" : "");
    text_mid(54, 40, 64, &FONT_B, t, C_WHITE);
    if (ui.pg_on) {
        draw_progression();
        return;
    }
    key_name(k, t);
    cv_text(152, rows > 7 ? 0 : 2, &FONT_B, t, K_ROOT);
    for (i = 0; i < rows; i++) {
        int c = key_chord(k, (int)i, 0, &r);
        int32_t y = y0 + i * step;
        uint16_t gray = i == ui.deg ? C_WHITE : C_GRAY;
        if (i == ui.deg)
            cv_rect(148, y, 92, step - 1, K_PICK);
        roman(152, y + (rows > 7 ? -1 : 1), &FONT_XS, i, gray);
        note_name(r, t);
        text_cat(t, CHORDS[c].symbol);
        cv_text(182, y - (rows > 7), &FONT_B, t, i == ui.deg ? C_WHITE : K_TONE);
    }
}

static void check_mark(int32_t x, int32_t y)        /* 14 x 12 */
{
    int32_t i;
    for (i = 0; i < 12; i++)                        /* down to the right, then up */
        cv_rect(x + i, y + (i < 4 ? 5 + i : 12 - i), 2, 4, K_GOOD);
}
/* the logo (logo.h) in the middle, over black */
static void draw_logo(int32_t y, const uint8_t *p, int32_t w, int32_t h)
{
    int32_t i, x = (240 - w) / 2;
    for (i = 0; i < w * h; i++) {
        uint32_t v = i & 1 ? p[i >> 1] & 15u : p[i >> 1] >> 4, a = v & 7u, c = v & 8u ? C_ROOT : C_PAPER;
        if (a)
            cv_pset(x + i % w, y + i / w, RGB((c >> 16) * a / 7u, (c >> 8 & 255u) * a / 7u, (c & 255u) * a / 7u));
    }
}
static void draw_won(void)
{
    char t[48];
    text_fit(4, flow_prompt(&qz), K_ROOT);
    draw_logo(33, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H);
    text_mid(0, 88, 54, &FONT_XS, flow_won_aside(&qz, 0), C_GRAY);
    text_mid(152, 88, 54, &FONT_XS, flow_won_aside(&qz, 1), C_GRAY);
    flow_won_what(&qz, t);
    text_mid(0, 240, 91, &FONT_B, t, C_WHITE);
    flow_won_score(&qz, t);
    text_mid(0, 240, 111, &FONT_S, t, K_GOOD);
    text_mid(0, 240, 128, &FONT_XS, flow_won_note(&qz), C_GRAY);
}
static void draw_quiz(void)
{
    const question_t *q = &qz.q;
    int32_t i;
    char t[40];
    if (qz.won) {
        draw_won();
        return;
    }
    if (!qz.live) {
        text_mid(0, 240, 44, &FONT_B, flow_prompt(&qz), C_WHITE);
        text_mid(0, 240, 68, &FONT_S, "TURN K3, OR SEE SETTINGS", C_GRAY);
        return;
    }
    text_fit(2, flow_prompt(&qz), C_WHITE);
    flow_detail(&qz, t);
    text_mid(0, 240, 29, &FONT_S, t,
             ui.mode == M_EAR ? MODE_RGB(M_EAR) : K_ROOT);
    if (q->answer == A_CHOICE) {
        for (i = 0; i < q->choice_n; i++) {
            int32_t y = 50 + (4 - q->choice_n) * 23 / 2 + i * 23;
            uint16_t bg = K_PANEL, fg = C_WHITE;
            if (qz.state == QS_ASK)
                bg = i == qz.pick ? K_PICK : bg;
            else if (i == q->right && qz.state == QS_WRONG)
                ;                                   /* missed: a checkmark, below */
            else if (i == q->right)
                bg = K_GOOD, fg = C_BLACK;
            else if (i == qz.chosen)
                bg = K_BAD, fg = C_BLACK;
            else
                fg = C_DIM;
            cv_rect(4, y, 38, 21, qz.state == QS_ASK ? RGB(56, 60, 74) : bg);
            text_mid(4, 38, y + 2, &FONT_B, ANS_NAME[i], qz.state == QS_ASK ? K_ROOT : fg);
            cv_rect(44, y, 192, 21, bg);
            if (qz.state == QS_ASK && i == qz.pick)
                frame_box(44, y, 192, 21, K_TONE);
            text_mid(44, 192, y + 2, &FONT_B, q->choice[i], fg);
            if (qz.state == QS_WRONG && i == q->right)
                check_mark(50, y + 4);
        }
        return;
    }
    {   /* a box for each note wanted, filled in as it is found */
        int sig = q->topic == T_KEYSIG && qz.state == QS_ASK;   /* how many there are is part of the question */
        int32_t n = sig ? 7 : q->want_n, w = 236 / n;
        w = w > 46 ? 46 : w;
        for (i = 0; i < q->want_n; i++) {
            int32_t x = (240 - w * n) / 2 + i * w;
            int got = q->ordered ? i < qz.a.at : (int)(qz.a.got >> note_pc(q->want[i]) & 1u);
            if (sig && !got)
                continue;
            cv_rect(x + 1, 56, w - 2, 34, K_PANEL);
            frame_box(x + 1, 56, w - 2, 34, got ? K_GOOD : qz.state != QS_ASK ? K_BAD : C_DIM);
            if (got || qz.state != QS_ASK) {
                note_name(q->want[i], t);
                text_mid(x, w, w > 34 ? 60 : 64, w > 34 ? &FONT_M : &FONT_B, t, got ? K_GOOD : K_BAD);
            }
        }
    }
    if (qz.state == QS_RIGHT)
        text_mid(0, 240, 102, &FONT_M, flow_said(&qz), K_GOOD);
    else
        text_mid(0, 240, 102, &FONT_B, flow_said(&qz), qz.state == QS_WRONG ? K_ROOT : qz.missed ? K_BAD : C_GRAY);
    if (qz.state == QS_WRONG)
        text_mid(0, 240, 122, &FONT_XS, SAID_AGAIN, C_GRAY);
}

static void draw_ident(void)
{
    heard_t h;
    if (!ui.id_n) {
        draw_logo(12, LOGO_SMALL, LOGO_SMALL_W, LOGO_SMALL_H);
        text_mid(0, 240, 76, &FONT_B, SAID_HOLD, C_WHITE);
        text_mid(0, 240, 100, &FONT_S, "ON THE KEYS OR OVER MIDI", C_GRAY);
        return;
    }
    notes_name(ui.id_note, ui.id_n, &h);
    if (h.chord >= 0) {
        text_mid(0, 240, 2, &FONT_L, h.title, K_ROOT);
        text_mid(0, 240, 38, &FONT_B, h.name, C_WHITE);
        note_row(60, &CHORDS[h.chord], h.root);
        text_mid(0, 240, 114, &FONT_S, h.line, C_GRAY);
        return;
    }
    text_fit(14, h.title, K_ROOT);
    text_mid(0, 240, 56, &FONT_B, h.name, ui.id_n == 2 ? C_WHITE : C_GRAY);
    text_mid(0, 240, 78, &FONT_S, h.line, C_GRAY);
}

/* a row for each level, a cell for each key, and the key pointed at in words */
static void draw_levels(void)
{
    enum { X = 88, W = 6, Y = 31, ROW = 15 };
    uint32_t pct = (uint32_t)progress_percent(&prog, 0);
    int32_t i, k, x;
    char t[40] = "";
    cv_text(6, 0, &FONT_B, SAID_COMPLETE, K_ROOT);
    cv_rect(X, 4, 108, 9, K_PANEL);
    cv_rect(X, 4, (int32_t)(108u * pct / 100u), 9, K_GOOD);
    text_num(t, pct);
    text_cat(t, "%");
    cv_text(234 - text_w(&FONT_B, t), 0, &FONT_B, t, C_WHITE);
    cv_text(X, 18, &FONT_T, CHORDS[0].name, C_GRAY);
    cv_text(X + 12 * W + 4, 18, &FONT_T, CHORDS[1].name, C_GRAY);
    for (i = 0; i < LEVEL_N; i++) {
        t[0] = 0;
        text_num(t, (uint32_t)i + 1u);
        text_cat(t, " ");
        text_cat(t, LEVEL_NAME[i]);
        cv_text(6, Y + i * ROW, &FONT_XS, t, i + 1 == set.level ? C_WHITE : C_GRAY);
        for (k = 0; k < KEY_N; k++)
            cv_rect(X + k * W + (k > 11 ? 4 : 0), Y + 1 + i * ROW, W - 1, ROW - 2, RGBX(fill_rgb((uint32_t)progress_set(&prog, i + 1, k), PLACES)));
    }
    x = X + ui.cell * W + (ui.cell > 11 ? 4 : 0);
    cv_rect(x, Y + LEVEL_N * ROW, W - 1, 3, K_ROOT);
    key_name(progress_key(ui.cell), t);
    text_cat(t, "  ");
    text_num(t, (uint32_t)progress_key_percent(&prog, ui.cell));
    text_cat(t, "%");
    cv_text(6, 111, &FONT_B, t, K_ROOT);
    t[0] = 0;
    text_cat(t, SAID_STREAK);
    text_cat(t, " ");
    text_num(t, prog.streak);
    text_cat(t, "   ");
    text_cat(t, SAID_BEST);
    text_cat(t, " ");
    text_num(t, prog.best);
    cv_text(6, 128, &FONT_XS, t, C_GRAY);
}
static void draw_progress(void)
{
    int32_t i, y = 0;
    char t[48];
    int tp, it;
    if (!ui.topics) {
        draw_levels();
        return;
    }
    for (i = 0; i < T_N; i++, y += 15) {
        uint32_t pct = prog.seen[i] ? prog.hit[i] * 100u / prog.seen[i] : 0;
        cv_text(6, y, &FONT_XS, TOPIC_NAME[i], prog.seen[i] ? C_WHITE : C_GRAY);
        cv_rect(112, y + 4, 84, 7, K_PANEL);
        cv_rect(112, y + 4, (int32_t)(84u * pct / 100u), 7, RGBX(score_rgb(pct)));
        t[0] = 0;
        if (prog.seen[i]) {
            text_num(t, pct);
            text_cat(t, "%");
        } else {
            text_cat(t, "-");
        }
        cv_text(234 - text_w(&FONT_XS, t), y, &FONT_XS, t, C_WHITE);
    }
    t[0] = 0;
    text_cat(t, SAID_STREAK);
    text_cat(t, " ");
    text_num(t, prog.streak);
    text_cat(t, "   ");
    text_cat(t, SAID_BEST);
    text_cat(t, " ");
    text_num(t, prog.best);
    cv_text(6, y + 4, &FONT_B, t, K_ROOT);
    t[0] = 0;
    if (weakest(&prog, 0, &tp, &it)) {
        text_cat(t, SAID_REVIEW);
        text_cat(t, ": ");
        item_name(tp, it, t + text_len(t));
    }
    cv_text(6, y + 23, &FONT_XS, t[0] ? t : SAID_NO_REVIEW, C_GRAY);
}

static void draw_settings(void)
{
    enum { ROWS = 9 };                              /* as many as fit: it scrolls */
    static int32_t top;
    int32_t i;
    top = clamp(top, ui.row - ROWS + 1, ui.row);
    cv_rect(237, top * 144 / SETTING_N, 3, ROWS * 144 / SETTING_N, C_DIM);
    for (i = top; i < top + ROWS; i++) {
        const char *t = setting_value(&set, i);
        int32_t y = (i - top) * 16;
        int on = i == ui.row;
        if (on)
            cv_rect(0, y, 236, 16, K_PICK);
        cv_text(6, y, &FONT_S, setting_name(i), on ? C_WHITE : C_GRAY);
        cv_text(230 - text_w(&FONT_B, t), y, &FONT_B, t, key_locked(i) ? C_GRAY : on ? C_WHITE : K_TONE);
    }
}

static void draw_learn(void)
{
    const lesson_t *l = &LESSONS[ui.lesson];
    const shape_t *s = lesson_shape();
    const tune_t *tune = 0;
    int kind = lesson_page(l, ui.page, &tune);
    const char *const *lines = lesson_lines(l, kind);
    char t[48];
    int32_t i, w, pages = lesson_pages(l), top = kind == LP_STEPS ? 78 : 50;
    if (ui.trying) {
        draw_quiz();
        return;
    }
    note_name(key().tonic, t);
    text_cat(t, " ");
    text_cat(t, s->name);
    w = text_w(&FONT_B, t);
    text_mid(0, 240, 1, &FONT_B, t, MODE_RGB(M_LEARN));
    if (set.learned >> ui.lesson & 1u)
        check_mark(124 + w / 2, 3);
    for (i = 0; i < pages; i++)                     /* which page */
        cv_rect(122 - pages * 15 / 2 + i * 15, 20, 11, 3, i == ui.page ? MODE_RGB(M_LEARN) : RGB(56, 60, 74));
    text_mid(0, 240, 26, &FONT_S, lesson_title(l, ui.page), C_WHITE);
    for (i = 0; i < LESSON_LINES && lines[i]; i++)
        text_mid(0, 240, top + i * 16, &FONT_S, lines[i], K_PAPER);
    if (kind == LP_SCALE) {
        note_row(58, s, key().tonic);
        scale_steps(s, t);
        text_mid(0, 240, 112, &FONT_S, t, C_GRAY);
    } else if (kind == LP_STEPS) {
        scale_steps(s, t);
        text_fit(48, t, K_TONE);
    } else if (kind == LP_TUNE) {                /* the tune as it goes up and down */
        sound_t m[PLAY_MAX];
        int32_t n = tune_notes(tune, key().tonic, m), all = m[n - 1].at + m[n - 1].len, lo = 127, hi = 0;
        for (i = 0; i < n; i++)
            lo = m[i].note < lo ? m[i].note : lo, hi = m[i].note > hi ? m[i].note : hi;
        for (i = 0; i < n; i++) {
            int now = pl.n == (uint32_t)n && pl.on[i] == 1u;
            cv_rect(6 + m[i].at * 228 / all, 128 - (m[i].note - lo) * 74 / (hi - lo), 1 + m[i].len * 228 / all, 5,
                    now ? C_WHITE : m[i].note % 12 == note_pc(key().tonic) ? K_ROOT : K_TONE);
        }
    } else if (kind == LP_TRY) {
        text_mid(0, 240, 112, &FONT_B, "EDIT TO START", MODE_RGB(M_LEARN));
    }
}

#define MENU_X 114
static void draw_menu(void)
{
    int32_t i;
    for (i = 0; i < M_N; i++) {
        int on = i == ui.menu_at;
        cv_rect(0, i * 18, 4, 17, MODE_RGB(i));
        if (on)
            cv_rect(4, i * 18, 236, 17, K_PICK);
        text_mid(6, 30, i * 18 + 1, &FONT_XS, MODE_KEY[i], on ? C_WHITE : C_GRAY);      /* its own button */
        cv_text(40, i * 18, &FONT_B, MODES[i].name, on ? C_WHITE : MODE_RGB(i));
        cv_text(MENU_X, i * 18 + 1, &FONT_XS, MODES[i].about, on ? C_WHITE : C_GRAY);
    }
}

static void draw_help(void)
{
    int32_t i;
    for (i = 0; i < HELP_ROWS && HELP[ui.help_page][i].control; i++) {
        cv_text(6, i * 16, &FONT_B, HELP[ui.help_page][i].control, K_ROOT);
        cv_text(108, i * 16, &FONT_S, HELP[ui.help_page][i].does, C_WHITE);
    }
}

/* the bottom row: what to do here, the most important first; on the right, always, the way out */
#define FOOT_RIGHT (ui.over ? "HOME BACK" : "HOME MENU")
static void foot_text(char t[64])
{
    const char *say = 0;
    uint32_t i;
    t[0] = 0;
    if (ui.over == O_MENU)
        say = "SELECT TURN  EDIT OPEN, OR ITS BUTTON";
    else if (ui.over == O_SET)
        say = key_locked(ui.row) ? "SELECT ROW  NOT IN A QUIZ  GLO HELP" : ui.row == SR_KEY ? "K1 KEY  EDIT MAJOR/MINOR  GLO HELP" : "SELECT ROW  K1 CHANGE  GLO HELP";
    else if (ui.over == O_HELP)
        say = "K1 MORE PAGES";
    else if (is_quiz())
        say = flow_in_history(&qz) ? "EDIT BACK  OCT- OCT+ HISTORY"
              : qz.won ? "EDIT OCT+ "
              : !qz.live ? "K3 TOPIC"
              : qz.state != QS_ASK ? "EDIT OCT+ NEXT  PLAY HEAR"
              : flow_can_reveal(&qz) ? "PLAY HEAR  REC ANSWER"
              : qz.q.answer == A_CHOICE ? qz.lesson >= 0 ? "EDIT OCT+ ENTER" : "EDIT OCT+ ENTER  K4 LEVEL"
              : qz.lesson >= 0 ? "PLAY HEAR" : "PLAY HEAR  K4 LEVEL";
    else if (ui.mode == M_CIRCLE && ui.pg_on)
        say = "SELECT STEP  K2 OTHERS  PLAY HEAR";
    else if (ui.mode == M_PROGRESS)
        say = ui.topics ? "SAVE BACK  HOLD REC TO START OVER" : "SELECT KEY  SAVE TOPICS";
    if (say) {
        text_cat(t, say);
        if (is_quiz() && !ui.over && qz.won && !flow_in_history(&qz)) {
            text_cat(t, flow_go_on(&qz));
            text_cat(t, qz.lesson >= 0 ? "" : "  K4 LEVEL");
        }
        return;
    }
    for (i = 0; i < HELP_ROWS; i++)                 /* as the help: the knobs, SELECT first, then the buttons */
        if (HELP[ui.mode][i].control && HELP[ui.mode][i].foot) {
            text_cat(t, t[0] ? "  " : "");
            text_cat(t, HELP[ui.mode][i].foot);
        }
}

static int32_t foot_w;
static void draw(void)
{
    static void (*const BODY[M_N])(void) = {draw_explore, draw_learn, draw_circle, draw_quiz, draw_quiz, draw_ident,
                                            draw_progress, draw_settings};     /* (the last over the others: O_SET) */
    char t[64] = "";
    key_colours();
    lights();
    cv_begin(240, 28, C_BLACK);
    cv_rect(0, 25, 240, 2, ui.over == O_MENU ? K_ROOT : MODE_RGB(ui.over == O_SET ? M_SETTINGS : ui.mode));
    if (plat_ms() < ui.msg_until) {
        int32_t x = cv_text(6, 4, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 4, &FONT_B, ui.msg[1], K_ROOT);
    } else if (ui.over == O_HELP) {
        int32_t x = cv_text(6, 4, &FONT_B, "HELP", C_WHITE);
        cv_text(x + 8, 4, &FONT_B, help_name(), ui.help_page < M_N ? MODE_RGB(ui.help_page) : K_ROOT);
    } else {
        cv_text(6, 4, &FONT_B, ui.over == O_MENU ? "WOLF FIFTHS" : MODES[ui.over == O_SET ? M_SETTINGS : ui.mode].name,
                ui.over == O_MENU ? K_ROOT : MODE_RGB(ui.over == O_SET ? M_SETTINGS : ui.mode));
        if (ui.over == O_SET) {
            text_cat(t, "VERSION " APP_VERSION);
        } else if (is_quiz() && !ui.over && flow_in_history(&qz)) {
            text_cat(t, "HISTORY ");
            text_num(t, qz.hist_at + 1u);
            text_cat(t, "/");
            text_num(t, flow_answered(&qz));
        } else if (is_quiz() && !ui.over) {
            if (qz.lesson < 0) {
                text_cat(t, "L");
                text_num(t, set.level);
                text_cat(t, "   ");
            }
            {
                int all, n = flow_places(&qz, &all);
                text_num(t, (uint32_t)n);
                text_cat(t, "/");
                text_num(t, (uint32_t)all);
            }
            if (flow_in_a_key(&qz)) {
                text_cat(t, "   ");
                key_short(qz.set.n ? qz.set_key : key(), t + text_len(t));
            }
        } else if (ui.over == O_MENU || ui.mode == M_CIRCLE || ui.mode == M_EXPLORE || ui.mode == M_LEARN) {
            key_short(key(), t);                    /* (D MAJOR over D DORIAN would only confuse) */
        }
        cv_text(234 - text_w(&FONT_XS, t), 6, &FONT_XS, t, ui.over == O_SET || is_quiz() || (!ui.over && ui.mode != M_CIRCLE) ? C_GRAY : K_ROOT);
    }
    cv_blit(0, 0);
    cv_begin(240, 144, C_BLACK);
    if (ui.over == O_HELP)
        draw_help();
    else if (ui.over == O_MENU)
        draw_menu();
    else if (ui.over == O_SET)
        draw_settings();
    else
        BODY[ui.mode]();
    cv_blit(0, 28);
    draw_keys();
    foot_text(t);
    cv_begin(240, 20, C_BLACK);
    foot_w = cv_text(4, 4, &FONT_T, t, C_WHITE) + 6 + text_w(&FONT_T, FOOT_RIGHT);
    cv_text(236 - text_w(&FONT_T, FOOT_RIGHT), 4, &FONT_T, FOOT_RIGHT, C_GRAY);
    cv_blit(0, 220);
}

void app_splash(void)                               /* the first screen: the logo and the name */
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    cv_begin(240, 150, C_BLACK);
    draw_logo(1, LOGO_BIG, LOGO_BIG_W, LOGO_BIG_H);
    cv_blit(0, 22);
    cv_begin(240, 40, C_BLACK);
    text_mid(0, 240, 0, &FONT_L, "Wolf Fifths", K_ROOT);
    cv_blit(0, 184);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    uint32_t now;
    input();
    now = plat_ms();
    if (is_quiz()) {
        flow_tick(&qz, now);
        q_do();
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ann_on() && ann_where()) {
        ann_say(APP_NAME ". ", ui.over == O_MENU ? "MENU" : MODES[ui.over == O_SET ? M_SETTINGS : ui.mode].name, ANN_NOW);
        if (is_quiz() && qz.live)
            q_speak();
    }
    ann_tick(now);
    autosave(0);
    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    }
}

#ifdef PLAT_HOST
/* the simulator's checks, and "answer right|wrong|note N": an answer given as a player would, whatever was asked */
static question_t host_mark;
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "mode")) *got = ui.mode;
    else if (!strcmp(what, "level")) *got = set.level;
    else if (!strcmp(what, "sound")) *got = set.sound;
    else if (!strcmp(what, "topics")) *got = set.topics;
    else if (!strcmp(what, "done")) *got = qz.done;
    else if (!strcmp(what, "octave")) *got = ui.octave;
    else if (!strcmp(what, "right")) *got = qz.right;
    else if (!strcmp(what, "places")) { int all; *got = flow_places(&qz, &all); }
    else if (!strcmp(what, "places_all")) flow_places(&qz, got);
    else if (!strcmp(what, "complete")) *got = progress_percent(&prog, 0);
    else if (!strcmp(what, "cell")) *got = ui.cell;
    else if (!strcmp(what, "cell_places")) *got = progress_set(&prog, set.level, ui.cell);
    else if (!strcmp(what, "set_cell")) *got = progress_key_at(qz.set_key);
    else if (!strcmp(what, "state")) *got = qz.state;
    else if (!strcmp(what, "live")) *got = qz.live;
    else if (!strcmp(what, "topic")) *got = qz.q.topic;
    else if (!strcmp(what, "choices")) *got = qz.q.choice_n;
    else if (!strcmp(what, "drill")) *got = qz.drill;
    else if (!strcmp(what, "help")) *got = ui.over == O_HELP ? ui.help_page : -1;
    else if (!strcmp(what, "choice_w")) {           /* the widest answer there is: a checkmark must fit beside it */
        int k, w;
        for (*got = k = 0; k < CHORD_N; k++) w = text_w(&FONT_B, CHORDS[k].name), *got = w > *got ? w : *got;
        for (k = 0; k < SCALE_N; k++) w = text_w(&FONT_B, SCALES[k].name), *got = w > *got ? w : *got;
        for (k = 0; k < qz.q.choice_n; k++) w = text_w(&FONT_B, qz.q.choice[k]), *got = w > *got ? w : *got;
    }
    else if (!strcmp(what, "foot_w")) *got = foot_w;
    else if (!strcmp(what, "msg")) *got = plat_ms() < ui.msg_until;
    else if (!strcmp(what, "asked")) *got = (int)qz.hist_n;
    else if (!strcmp(what, "at")) *got = (int)qz.hist_at;
    else if (!strcmp(what, "same")) {               /* 1: the question marked (command "mark") is the one shown */
        *got = !memcmp(&host_mark, &qz.q, sizeof host_mark);
    }
    else if (!strcmp(what, "streak")) *got = prog.streak;
    else if (!strcmp(what, "best")) *got = prog.best;
    else if (!strcmp(what, "seen")) { int t; for (*got = t = 0; t < T_N; t++) *got += prog.seen[t]; }
    else if (!strcmp(what, "root")) *got = set.tonic;
    else if (!strcmp(what, "fifths")) *got = key_sig(key());
    else if (!strcmp(what, "over")) *got = ui.over;
    else if (!strcmp(what, "menu")) *got = ui.menu_at;
    else if (!strcmp(what, "minor")) *got = set.minor;
    else if (!strcmp(what, "in_key")) *got = set.in_key;
    else if (!strcmp(what, "won")) *got = qz.won;
    else if (!strcmp(what, "lesson")) *got = ui.lesson;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "trying")) *got = ui.trying;
    else if (!strcmp(what, "learned")) *got = (int)set.learned;
    else if (!strcmp(what, "row")) *got = ui.row;
    else if (!strcmp(what, "learn_w") || !strcmp(what, "pun_w") || !strcmp(what, "help_w") || !strcmp(what, "head_w")) {
        int k, w, j;                                /* the widest line of the lessons; pun; help; "C# DIMINISHED .." */
        *got = 0;
        for (k = 0; *what == 'l' && k < LESSON_N; k++) for (j = 0; j < 3 * LESSON_LINES + LP_N + TUNES; j++) {
            const char *l = j < LESSON_LINES ? LESSONS[k].what[j] : j < 2 * LESSON_LINES ? LESSONS[k].tips[j - LESSON_LINES]
                            : j < 3 * LESSON_LINES ? LESSONS[k].steps[j - 2 * LESSON_LINES] : lesson_title(&LESSONS[k], j - 3 * LESSON_LINES);
            w = l ? text_w(&FONT_S, l) : 0, *got = w > *got ? w : *got;
        }
        for (k = 0; *what == 'p' && k < PUN_N; k++) w = text_w(&FONT_B, PUNS[k].say), *got = w > *got ? w : *got;
        for (k = 0; !strcmp(what, "help_w") && k <= M_N; k++) for (j = 0; j < HELP_ROWS && HELP[k][j].control; j++)
            w = 108 + text_w(&FONT_S, HELP[k][j].does), *got = w > *got ? w : *got;
        for (k = 0; !strcmp(what, "head_w") && k < M_N; k++) w = MENU_X + text_w(&FONT_XS, MODES[k].about), *got = w > *got ? w : *got;
    }
    else if (!strcmp(what, "prog_w")) {             /* the widest of a progression's words, and chord names, in every key */
        int k, j, i, w;
        for (*got = k = 0; k < 30; k++) for (j = 0; j < progressions(key_make(k % 15 - 7, k >= 15)); j++) {
            mkey_t y = key_make(k % 15 - 7, k >= 15);
            const progression_t *p = progression(y, j);
            w = 148 + text_w(&FONT_B, p->name), *got = w > *got ? w : *got;
            for (i = 0; i < 2; i++) w = 148 + text_w(&FONT_XS, p->heard[i]), *got = w > *got ? w : *got;
            for (i = 0; i < p->n; i++) {
                char t[24];
                note_t r;
                chord_label(&CHORDS[key_chord(y, p->chord[i], 0, &r)], r, 0, t);
                w = p->n > 8 ? 221 + text_w(&FONT_XS, t) : 182 + text_w(&FONT_B, t), *got = w > *got ? w : *got;
            }
        }
    }
    else if (!strcmp(what, "touch")) *got = set.touch;
    else if (!strcmp(what, "lights")) *got = set.lights;
    else if (!strcmp(what, "start")) *got = flow_start_key(&qz);
    else if (!strcmp(what, "lit")) { uint32_t k; for (*got = 0, k = 0; k < NKEYS; k++) *got += kc[k] != 0; }
    else if (!strcmp(what, "step")) *got = ui.step;
    else if (!strcmp(what, "prog")) *got = ui.pg_on ? ui.pg : -1;
    else if (!strcmp(what, "deg")) *got = ui.deg;
    else if (!strcmp(what, "chord")) *got = ui.chord;
    else if (!strcmp(what, "inv")) *got = ui.inv;
    else if (!strcmp(what, "id_n")) *got = ui.id_n;
    else if (!strcmp(what, "id_chord")) { reading_t r[1]; *got = identify(ui.id_note, ui.id_n, r, 1) ? r[0].chord : -1; }
    else if (!strcmp(what, "id_inv")) { reading_t r[1]; *got = identify(ui.id_note, ui.id_n, r, 1) ? r[0].inversion : -1; }
    else if (!strcmp(what, "voices")) { int i; for (*got = i = 0; i < NVOICE; i++) *got += voice[i].note >= 0; }
    else if (!strcmp(what, "dirty")) *got = set_dirty | prog_dirty << 1;
    else return 0;
    return 1;
}
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    int i, ok = !strcmp(a, "right");
    (void)b; (void)c; (void)d;
    if (!strcmp(cmd, "mark")) {
        host_mark = qz.q;
        return 1;
    }
    if (!strcmp(cmd, "expect")) {                   /* the buttons lit: expect glow EDIT+PLAY, expect bright SEL; or NONE */
        static const char *const NAME[] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
        uint32_t got = !strcmp(a, "glow") ? glow : bright;
        char t[80] = "";
        if (strcmp(a, "glow") && strcmp(a, "bright"))
            return 0;
        for (i = 0; i < NB; i++)
            if (got >> i & 1u) {
                text_cat(t, t[0] ? "+" : "");
                text_cat(t, NAME[i]);
            }
        ok = !strcmp(t[0] ? t : "NONE", b);
        printf("%s %s %s%s%s\n", ok ? "  ok" : "FAIL", a, t[0] ? t : "NONE", ok ? "" : ", not ", ok ? "" : b);
        if (!ok)
            exit(1);
        return 1;
    }
    if (!strcmp(cmd, "go")) {                       /* to a mode by the menu, as a player would: go LEARN */
        for (i = 0; i < M_N && strcmp(MODES[i].name, a); i++)
            ;
        if (i == M_N)
            return 0;
        while (ui.over != O_MENU)
            pressed(B_MENU);
        turned(EN_SELECT, i - ui.menu_at);
        pressed(B_ENTER);
        return 1;
    }
    if (!strcmp(cmd, "old_save")) {                 /* as build 10 would have: level 2, BRASS, two topics, 12 answers */
        static const uint8_t s[SETTINGS_OLD] = {0x31, 0x54, 0x49, 0x46, 2, 5, 0, 3};
        static union { uint32_t version; uint8_t b[PROGRESS_OLD]; uint16_t h[PROGRESS_OLD / 2]; } p;
        p.version = 1;
        p.b[4 + 3] = 4;
        p.h[(4 + 2 * 6 * 24) / 2] = 12;
        p.h[(4 + 2 * 6 * 24) / 2 + 6] = 10;
        p.h[(4 + 2 * 6 * 24) / 2 + 2 * 6] = 5;
        p.h[(4 + 2 * 6 * 24) / 2 + 2 * 6 + 1] = 9;
        if (!strcmp(a, "1.0")) {                    /* or as 1.0.0 would: the same, and the key of D, hints off, a lesson learned */
            static const uint8_t t[16] = {0x31, 0x54, 0x49, 0x46, 2, 5, 0, 3, 2, 0, 0, 0, 4};
            static union { uint32_t version; uint8_t b[PROGRESS_1_0]; uint16_t h[PROGRESS_1_0 / 2]; } o;
            o.version = 2;
            o.b[4 + 3] = 4;
            o.h[(4 + 2 * 6 * 30) / 2] = 12;
            o.h[(4 + 2 * 6 * 30) / 2 + 6] = 10;
            o.h[(4 + 2 * 6 * 30) / 2 + 12] = 5;
            o.h[(4 + 2 * 6 * 30) / 2 + 13] = 9;
            return !plat_store_save(OBJ_SETTINGS, t, sizeof t) && !plat_store_save(OBJ_PROGRESS, &o, sizeof o);
        }
        return !plat_store_save(OBJ_SETTINGS, s, sizeof s) && !plat_store_save(OBJ_PROGRESS, &p, sizeof p);
    }
    if (!strcmp(cmd, "win")) {                      /* answer everything there is right, up to the end of the set */
        for (i = 0; i < 4000 && qz.won != WON_ALL; i++) {
            app_host_cmd("answer", "right", "", "", "");
            if (qz.won != WON_ALL)
                q_enter();
        }
        return 1;
    }
    if (!strcmp(cmd, "pun")) {                      /* the celebration, with the Nth phrase */
        qz.pun = (uint8_t)((uint32_t)atoi(a) % PUN_N);
        ui.redraw = 1;
        return 1;
    }
    if (!strcmp(cmd, "run_answers")) {              /* N questions answered right, one after another; or "wrong" */
        for (i = 0; i < atoi(a); i++) {
            app_host_cmd("answer", strcmp(b, "wrong") ? "right" : "wrong", "", "", "");
            if (!strcmp(b, "wrong") && qz.state == QS_ASK)
                pressed(B_REC);
            q_enter();
        }
        return 1;
    }
    if (!strcmp(cmd, "run_to_play")) {              /* on to a question played on the keys */
        for (i = 0; i < 200 && qz.q.answer != A_PLAY; i++)
            q_new();
        return 1;
    }
    if (!strcmp(cmd, "run_to_choice")) {            /* on to one with choices */
        for (i = 0; i < 200 && qz.q.answer != A_CHOICE; i++)
            q_new();
        return 1;
    }
    if (!strcmp(cmd, "press_answer")) {             /* the right choice's own button */
        pressed(ANS_BTN[qz.q.right]);
        return 1;
    }
    if (strcmp(cmd, "answer"))
        return 0;
    if (!qz.live)                                   /* a celebration: nothing to answer */
        return 1;
    if (qz.q.answer == A_CHOICE) {
        turned(EN_SELECT, (ok ? qz.q.right : qz.q.right + 1) - qz.pick);
        pressed(B_EDIT);
    } else if (!ok) {
        for (i = 0; i < 12; i++)
            if (qz.q.ordered ? qz.q.seq[qz.a.at] != i : !(qz.q.mask >> i & 1u)) {
                q_note(60 + i);
                break;
            }
    } else if (qz.q.ordered) {
        while (qz.state == QS_ASK)
            q_note(60 + qz.q.seq[qz.a.at]);
    } else {
        for (i = 0; i < 12; i++)
            if (qz.q.mask >> i & 1u)
                q_note(60 + i);
    }
    return 1;
}
#endif
