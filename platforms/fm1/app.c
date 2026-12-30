/* SPDX-License-Identifier: MPL-2.0 */
/* Wolf Fifths, the app: the modes, the screen and the controls. Part of the platform's unity build, after gfx.c and
 * announce.c. The music is in src/core/, which knows nothing of the FM-1. */
#include "fastmath.h"
#include "theory.c"
#include "quiz.c"
#include "synth.c"

enum { M_EXPLORE, M_CIRCLE, M_QUIZ, M_EAR, M_IDENT, M_PROGRESS, M_SETTINGS, M_N };
static const char *const MODE_NAME[M_N] = {"EXPLORE", "CIRCLE", "QUIZ", "EAR", "IDENTIFY", "PROGRESS", "SETTINGS"};
static const uint8_t MODE_BTN[M_N] = {B_HOME, B_GLO, B_SEQ, B_ARP, B_FX, B_ENV, B_EDIT};
/* the four answers' buttons, side by side on the panel */
static const uint8_t ANS_BTN[4] = {B_FX, B_SEL, B_ENV, B_LFO};
static const char *const ANS_NAME[4] = {"FX", "SEL", "ENV", "LFO"};
static const char *const TOPIC_NAME[T_N] = {"INTERVALS", "CHORDS", "SCALES", "KEY SIGNATURES", "CIRCLE", "CHORDS IN KEYS"};
/* a degree as musicians write it, by IV_* */
static const char *const DEGREE[IV_N] = {"1", "b2", "2", "b3", "3", "4", "#4", "b5", "5", "#5", "b6", "6", "bb7", "b7",
                                         "7", "8", "b9", "9", "#9", "11", "#11", "13"};

#define K_ROOT RGB(255, 176, 64)
#define K_TONE RGB(80, 190, 255)
#define K_GOOD RGB(90, 220, 120)
#define K_BAD RGB(240, 80, 70)
#define K_PAPER RGB(214, 214, 220)
#define K_PANEL RGB(26, 28, 36)
static const uint16_t MODE_RGB[M_N] = {RGB(80, 190, 255), RGB(255, 176, 64), RGB(120, 220, 130), RGB(200, 140, 255),
                                       RGB(255, 130, 150), RGB(110, 220, 210), RGB(170, 170, 180)};

/* ---- saved ---- */
#define SET_MAGIC 0x46495431u            /* "FIT1" */
typedef struct { uint32_t magic; uint8_t level, sound, hints, topics; } settings_t;
static settings_t set;
static progress_t prog;
static uint8_t set_dirty, prog_dirty;
static uint32_t prog_saved_at;

/* ---- the screen's state ---- */
static struct {
    uint8_t mode, redraw;
    uint32_t keys, btn, touched_at;
    uint8_t note[NKEYS];                 /* the note each held key started */
    int8_t octave;
    char msg[2][24];
    uint32_t msg_until, rec_t;
    uint8_t root, scale_on, chord, scale, inv;      /* explore */
    int8_t fifths;                                  /* circle */
    uint8_t deg;
    uint8_t row;                                    /* settings */
    uint8_t help, help_page;                        /* the help is up; the mode it tells about */
    uint16_t held[2];                               /* identify: last shown reading's notes (count, bass) */
    uint8_t id_n, id_note[8];
    uint32_t rng;
} ui;

/* ---- the quiz's state ---- */
enum { QS_ASK, QS_RIGHT, QS_WRONG };
static struct {
    question_t q;
    answer_t a;
    uint8_t live, state, pick, chosen, missed, shown;   /* missed: scored wrong already; shown: the answer given up */
    int8_t drill;                                   /* -1 every topic chosen in SETTINGS, else one */
    uint16_t done, right;
    int16_t bad_key;                                /* the last wrong note, shown a moment */
    uint32_t bad_until, next_at, hear_at;
} qz;

/* the questions answered since the mode was entered, each as it was left, and after them the one being asked */
#define HIST_N 32u
typedef struct { question_t q; answer_t a; uint8_t live, state, pick, chosen, missed, shown; } card_t;
static card_t hist[HIST_N];
static uint32_t hist_n, hist_at;                    /* how many; the one on the screen (hist_n > 0) */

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
            voice_on((int32_t)d1, d2);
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
#define PL_MAX 20
static struct { uint8_t n, note[PL_MAX], on[PL_MAX]; uint16_t at[PL_MAX], len[PL_MAX]; uint32_t t0; } pl;

static void pl_stop(void)
{
    uint32_t i;
    for (i = 0; i < pl.n; i++)
        if (pl.on[i] == 1u)
            synth_off(pl.note[i]);
    pl.n = 0;
}
static void pl_add(uint32_t note, uint32_t at, uint32_t len)
{
    if (pl.n < PL_MAX) {
        pl.note[pl.n] = (uint8_t)note;
        pl.on[pl.n] = 0;
        pl.at[pl.n] = (uint16_t)at;
        pl.len[pl.n++] = (uint16_t)len;
    }
}
static void pl_line(const uint8_t *m, uint32_t n, uint32_t step, int then_together)
{
    uint32_t i;
    pl_stop();
    for (i = 0; i < n; i++)
        pl_add(m[i], i * step, step - 20u);
    for (i = 0; i < n && then_together; i++)
        pl_add(m[i], n * step + 120u, 1300);
    pl.t0 = plat_ms();
}
static void pl_run(void)
{
    uint32_t i, t = plat_ms() - pl.t0, busy = 0;
    if (!pl.n)
        return;
    for (i = 0; i < pl.n; i++) {
        if (pl.on[i] == 1u && t >= (uint32_t)pl.at[i] + pl.len[i]) {
            synth_off(pl.note[i]);
            pl.on[i] = 2;
            ui.redraw = 1;
        } else if (!pl.on[i] && t >= pl.at[i]) {
            synth_on(pl.note[i], 96);
            pl.on[i] = 1;
            ui.redraw = 1;
        }
        busy |= pl.on[i] != 2u;
    }
    if (!busy)
        pl.n = 0;
}
static int pl_sounding(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < pl.n; i++)
        if (pl.on[i] == 1u && pl.note[i] == note)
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

/* ---- words ---- */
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
static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.level = 1;
    set.sound = 0;
    set.hints = 1;
    set.topics = (1u << T_N) - 1u;
}
void app_init(void)
{
    uint32_t i;
    for (i = 0; i < sizeof ui; i++)                 /* (the simulator boots again with its RAM as it was) */
        ((uint8_t *)&ui)[i] = 0;
    for (i = 0; i < sizeof qz; i++)
        ((uint8_t *)&qz)[i] = 0;
    pl.n = 0;
    hist_n = hist_at = 0;
    set_dirty = prog_dirty = 0;
    synth_init();
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.level < 1
        || set.level > 3 || set.sound >= NSOUND || set.hints > 1 || !set.topics || set.topics >> T_N)
        settings_defaults();
    if (plat_store_load(OBJ_PROGRESS, &prog, sizeof prog) != (int)sizeof prog || !progress_valid(&prog))
        progress_reset(&prog);
    synth_sound = set.sound;
    qz.drill = -1;
    qz.bad_key = -1;
}
static int save_all(void)
{
    int bad = 0;
    if (set_dirty) {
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
/* progress is kept by itself: on leaving a quiz, or at a quiet moment, at most once a minute (the flash wears) */
static void autosave(int leaving)
{
    uint32_t now = plat_ms();
    if (prog_dirty && !pl.n && !ui.keys && (leaving || (now - ui.touched_at > 3000u && now - prog_saved_at > 60000u)))
        save_all();
}

/* ---- explore ---- */
/* the roots by pitch, each with the spellings in use */
static const int8_t ROOTS[] = {0, 7, -5, 2, 9, -3, 4, -1, 6, -6, 1, 8, -4, 3, 10, -2, 5, -7};
#define NROOTS sizeof ROOTS

static const shape_t *ex_shape(void) { return ui.scale_on ? &SCALES[ui.scale] : &CHORDS[ui.chord]; }
static uint32_t voicing(const shape_t *s, note_t root, uint32_t inv, uint8_t *m)   /* on the FM-1's own keys */
{
    uint32_t i, hi = 0, lo = 127;
    for (i = 0; i < s->n; i++) {
        m[i] = (uint8_t)(root_midi(root) + INTERVALS[s->iv[i]].semi + (i < inv ? 12 : 0));
        hi = m[i] > hi ? m[i] : hi;
        lo = m[i] < lo ? m[i] : lo;
    }
    for (i = 0; hi > 79u && lo >= 65u && i < s->n; i++)
        m[i] = (uint8_t)(m[i] - 12);
    return s->n;
}
static void play_shape(const shape_t *s, note_t root, uint32_t inv, int scale)
{
    uint8_t m[TH_MAX + 1], t;
    uint32_t n = voicing(s, root, scale ? 0 : inv, m), i, j;
    if (scale)
        m[n++] = (uint8_t)(m[0] + 12);
    for (i = 1; i < n; i++)                         /* from the bottom up (an inversion moved its low notes) */
        for (j = i; j && m[j] < m[j - 1]; j--)
            t = m[j], m[j] = m[j - 1], m[j - 1] = t;
    pl_line(m, n, scale ? 260 : 190, !scale);
}
static void circle_chord(const shape_t **s, note_t *root) { *s = &CHORDS[key_triad(ui.fifths, ui.deg, root)]; }

/* ---- the quiz ---- */
static int is_quiz(void) { return ui.mode == M_QUIZ || ui.mode == M_EAR; }

static void q_hear(void)
{
    const question_t *q = &qz.q;
    if (q->topic == T_SCALE)
        pl_line(q->midi, q->midi_n, 280, 0);
    else
        pl_line(q->midi, q->midi_n, q->topic == T_INTERVAL ? 520 : 200, 1);
}
static void q_speak(void)
{
    char t[96] = "";
    int i;
    text_cat(t, qz.q.prompt[0]);
    text_cat(t, " ");
    text_cat(t, qz.q.prompt[1]);
    ann_say(t, 0, ANN_NOW);
    t[0] = 0;
    for (i = 0; i < 4 && qz.q.answer == A_CHOICE; i++) {
        text_cat(t, qz.q.choice[i]);
        text_cat(t, ". ");
    }
    if (t[0])
        ann_say(t, 0, 0);
}
static void card_keep(void)
{
    card_t *c = &hist[hist_at % HIST_N];
    c->q = qz.q;
    c->a = qz.a;
    c->live = qz.live;
    c->state = qz.state;
    c->pick = qz.pick;
    c->chosen = qz.chosen;
    c->missed = qz.missed;
    c->shown = qz.shown;
}
static void card_show(uint32_t at)
{
    const card_t *c = &hist[at % HIST_N];
    pl_stop();
    card_keep();
    hist_at = at;
    qz.q = c->q;
    qz.a = c->a;
    qz.live = c->live;
    qz.state = c->state;
    qz.pick = c->pick;
    qz.chosen = c->chosen;
    qz.missed = c->missed;
    qz.shown = c->shown;
    qz.bad_key = -1;
    qz.next_at = 0;                                 /* one answered before stays until the player goes on */
    qz.hear_at = qz.live && ui.mode == M_EAR ? plat_ms() + 350u : 0;   /* once the knob rests */
    ui.msg_until = 0;
    ui.redraw = 1;
    if (qz.live)
        q_speak();
}
static void q_new(void)
{
    uint32_t topics = qz.drill >= 0 ? 1u << qz.drill : set.topics;
    ui.rng ^= plat_ms() * 2654435761u;
    pl_stop();
    qz.hear_at = 0;
    if (hist_n) {
        card_t *c = &hist[(hist_n - 1u) % HIST_N];
        card_keep();
        if (c->state == QS_ASK && !c->missed) {     /* never answered: the new one takes its place */
            hist_n--;
        } else if (c->state == QS_ASK) {            /* left after a slip: counted, so it is history */
            c->state = QS_WRONG;
            c->shown = 1;
        }
    }
    hist_at = hist_n++;
    qz.live = (uint8_t)quiz_next(&qz.q, &prog, topics, set.level, ui.mode == M_EAR, &ui.rng);
    qz.a.got = 0;
    qz.a.at = qz.a.wrong = 0;
    qz.state = QS_ASK;
    qz.pick = qz.missed = qz.shown = 0;
    qz.bad_key = -1;
    qz.next_at = 0;
    ui.redraw = 1;
    if (!qz.live)
        return;
    if (ui.mode == M_EAR)
        q_hear();
    q_speak();
}
static int in_history(void) { return hist_at + 1u < hist_n; }
static void q_next(void)                            /* on: from the history to the question being asked, else a new one */
{
    if (in_history() && hist[(hist_n - 1u) % HIST_N].state == QS_ASK)
        card_show(hist_n - 1u);
    else
        q_new();
}
static void q_history(int32_t e)
{
    if (e < 0 && hist_at && hist_n - hist_at < HIST_N)
        card_show(hist_at - 1u);
    else if (e > 0 && in_history())
        card_show(hist_at + 1u);
    else if (e > 0 && qz.state != QS_ASK)           /* past the newest answered one: back to the quiz, as EDIT does */
        q_next();
}
static void q_score(int ok)
{
    if (qz.missed)
        return;                                     /* counted already */
    quiz_score(&qz.q, &prog, ok);
    prog_dirty = 1;
    qz.done++;
    qz.right = (uint16_t)(qz.right + (ok != 0));
    qz.missed = (uint8_t)!ok;
}
static void q_finish(int ok)
{
    q_score(ok);
    qz.state = qz.missed ? QS_WRONG : QS_RIGHT;
    qz.next_at = qz.missed ? 0 : plat_ms() + 1500u;
    ui.redraw = 1;
    if (ann_on())
        ann_say(!qz.missed ? "CORRECT" : "THE ANSWER. ", qz.missed && qz.q.answer == A_CHOICE ? qz.q.choice[qz.q.right] : 0, ANN_NOW);
}
/* REC shows the answer only where it is played on the keys, and only after a miss */
static int q_can_show(void) { return qz.live && qz.q.answer == A_PLAY && qz.state == QS_ASK && qz.missed; }
static void q_reveal(void)
{
    if (!q_can_show())
        return;
    qz.shown = 1;
    q_finish(0);
    q_hear();
}
static void q_choose(void)
{
    if (!qz.live || qz.q.answer != A_CHOICE || qz.state != QS_ASK)
        return;
    qz.chosen = qz.pick;
    pl_stop();
    q_finish(qz.pick == qz.q.right);
    if (qz.missed)
        q_hear();
}
static void q_note(int32_t midi)
{
    int r;
    if (!is_quiz() || ui.help || !qz.live || qz.q.answer != A_PLAY || qz.state != QS_ASK)
        return;
    r = answer_note(&qz.a, &qz.q, midi);
    ui.redraw = 1;
    if (r == ANS_WRONG) {
        qz.bad_key = (int16_t)midi;
        qz.bad_until = plat_ms() + 900u;
        q_score(0);
    } else if (r == ANS_DONE) {
        q_finish(1);
    }
}

/* ---- input ---- */
static uint8_t wrap(int32_t v, int32_t n) { v %= n; return (uint8_t)(v < 0 ? v + n : v); }

static void mode_go(uint32_t m)
{
    pl_stop();
    if (is_quiz())
        autosave(1);
    ui.mode = (uint8_t)m;
    ui.msg_until = 0;
    ui.redraw = 1;
    if (ann_on())
        ann_say(MODE_NAME[m], 0, ANN_NOW);
    if (is_quiz()) {
        qz.done = qz.right = 0;
        hist_n = hist_at = 0;
        if (m == M_EAR && qz.drill > T_SCALE)
            qz.drill = -1;
        q_new();
    }
}
static void sound_step(int32_t e)
{
    set.sound = wrap(set.sound + e, NSOUND);
    synth_sound = set.sound;
    set_dirty = 1;
    app_say("SOUND", SOUND_NAME[set.sound]);
}
static void level_step(int32_t e)
{
    int32_t l = clamp(set.level + e, 1, 3);
    if (l == set.level)
        return;
    set.level = (uint8_t)l;
    set_dirty = 1;
}
static void setting_turn(int32_t e)
{
    if (ui.row == 0) {
        level_step(e);
    } else if (ui.row == 1) {
        sound_step(e);
        ui.msg_until = 0;
    } else if (ui.row == 2) {
        set.hints ^= 1u;
    } else if (set.topics ^ 1u << (ui.row - 3)) {   /* one topic always stays on */
        set.topics ^= (uint8_t)(1u << (ui.row - 3));
    } else {
        app_say("KEEP ONE", "TOPIC ON");
    }
    set_dirty = 1;
    ui.redraw = 1;
}
static void drill_step(int32_t e)
{
    int32_t n = ui.mode == M_EAR ? T_SCALE + 1 : T_N;
    qz.drill = (int8_t)(wrap(qz.drill + 1 + e, n + 1) - 1);
    q_new();
    app_say("TOPIC", qz.drill < 0 ? "ALL" : TOPIC_NAME[qz.drill]);
}

/* ---- the help: a page for each mode, but one for QUIZ and EAR; a line for each control ---- */
#define HELP_ROWS 9
static const char *const HELP[M_N][HELP_ROWS][2] = {
    {{"K1", "ROOT"}, {"K2 SEL", "CHORD OR SCALE"}, {"K3 SELECT", "SHAPE"}, {"K4", "INVERSION"}, {"PLAY", "HEAR IT"},
     {"SEQ / ARP", "QUIZ / EAR"}, {"GLO / FX", "CIRCLE / IDENTIFY"}, {"ENV / EDIT", "SCORES / SETTINGS"},
     {"PRESETS", "SOUND"}},
    {{"K1 SELECT", "KEY"}, {"K2 SEL", "CHORD IN THE KEY"}, {"PLAY", "HEAR IT"}, {"PRESETS", "SOUND"},
     {"HOME", "EXPLORE"}},
    {{"FX SEL ENV LFO", "PICK 1 2 3 4"}, {"K1 SELECT", "CHOOSE ANSWER"}, {"K2", "HISTORY"}, {"K3", "TOPIC"},
     {"K4", "LEVEL 1-3"}, {"EDIT", "ENTER / NEXT"}, {"PLAY", "HEAR IT AGAIN"}, {"HOME", "OTHER MODES"}},
    {{0}},                                          /* EAR: on the page of QUIZ */
    {{"KEYS, MIDI", "HOLD NOTES"}, {"PLAY", "HEAR THEM"}, {"REC", "CLEAR"}, {"OCT- OCT+", "MOVE THE KEYS"},
     {"HOME", "EXPLORE"}},
    {{"HOLD REC", "START OVER"}, {"HOME", "EXPLORE"}},
    {{"SELECT", "ROW"}, {"K1 SEL", "CHANGE"}, {"SAVE", "KEEP"}, {"HOME", "EXPLORE"}},
};
static uint8_t help_of(uint32_t mode) { return (uint8_t)(mode == M_EAR ? M_QUIZ : mode); }
static const char *help_name(void) { return ui.help_page == M_QUIZ ? "QUIZ & EAR" : MODE_NAME[ui.help_page]; }
static void help_speak(void)
{
    int i;
    if (!ann_on())
        return;
    ann_say("HELP. ", help_name(), ANN_NOW);
    for (i = 0; i < HELP_ROWS && HELP[ui.help_page][i][0]; i++) {
        char t[48] = "";
        text_cat(t, HELP[ui.help_page][i][0]);
        text_cat(t, ": ");
        ann_say(t, HELP[ui.help_page][i][1], 0);
    }
}

static void turned(uint32_t enc, int32_t e)
{
    int main_knob = enc == EN_SELECT;
    ui.redraw = 1;
    if (ui.help) {                                  /* the help: any knob turns to the other modes' pages */
        do
            ui.help_page = wrap(ui.help_page + (e > 0 ? 1 : -1), M_N);
        while (help_of(ui.help_page) != ui.help_page);
        help_speak();
        return;
    }
    if (enc == EN_PRESET) {
        sound_step(e);
        return;
    }
    switch (ui.mode) {
    case M_EXPLORE:
        if (enc == EN_K1) {
            ui.root = wrap(ui.root + e, NROOTS);
        } else if (enc == EN_K2) {
            ui.scale_on ^= 1u;
        } else if (enc == EN_K3 || main_knob) {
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
            note_name(ROOTS[ui.root], t);
            text_cat(t, " ");
            text_cat(t, ex_shape()->name);
            ann_later(t, ANN_NOW, 250, plat_ms());
        }
        break;
    case M_CIRCLE:
        if (enc == EN_K1 || main_knob) {
            int32_t f = ui.fifths + (e > 0 ? 1 : -1);   /* past C# or Cb the circle closes: G# is Ab, Fb is E */
            ui.fifths = (int8_t)(f > 7 ? f - 12 : f < -7 ? f + 12 : f);
        } else if (enc == EN_K2) {
            ui.deg = wrap(ui.deg + e, 7);
        }
        break;
    case M_QUIZ:
    case M_EAR:
        if (main_knob || enc == EN_K1) {
            if (qz.state == QS_ASK && qz.live && qz.q.answer == A_CHOICE) {
                qz.pick = wrap(qz.pick + e, 4);
                if (ann_on())
                    ann_later(qz.q.choice[qz.pick], ANN_NOW, 200, plat_ms());
            }
        } else if (enc == EN_K2) {
            q_history(e);
        } else if (enc == EN_K3 || enc == EN_ALGO) {
            drill_step(e);
        } else if (enc == EN_K4) {
            uint8_t was = set.level;
            char t[2] = {0, 0};
            level_step(e);
            if (set.level != was)
                q_new();
            t[0] = (char)('0' + set.level);
            app_say("LEVEL", t);
        }
        break;
    case M_SETTINGS:
        if (main_knob)
            ui.row = (uint8_t)clamp(ui.row + e, 0, 3 + T_N - 1);
        else
            setting_turn(e > 0 ? 1 : -1);
        break;
    default:
        break;
    }
}

static void pressed(uint32_t b)
{
    uint32_t m;
    ui.redraw = 1;
    if (b == (is_quiz() ? B_GLO : B_LFO) || ui.help) {   /* the help. Any button leaves it, and does nothing else */
        ui.help ^= 1u;
        ui.help_page = help_of(ui.mode);
        ui.msg_until = 0;
        if (ui.help)
            help_speak();
        else if (is_quiz() && qz.state == QS_RIGHT && !in_history())
            qz.next_at = plat_ms() + 1500u;
        return;
    }
    if (is_quiz()) {                                /* the answers' buttons and ENTER; HOME, then the other modes */
        for (m = 0; m < 4u; m++)
            if (ANS_BTN[m] == b) {
                if (qz.live && qz.q.answer == A_CHOICE && qz.state == QS_ASK) {
                    qz.pick = (uint8_t)m;
                    q_choose();
                }
                return;
            }
        if (b == B_EDIT) {
            if (qz.state != QS_ASK || !qz.live)
                q_next();
            else
                q_choose();
            return;
        }
        if (b == MODE_BTN[ui.mode])                 /* (a slip would lose the count and the history) */
            return;
    }
    for (m = 0; m < M_N; m++)
        if (MODE_BTN[m] == b) {
            mode_go(m);
            return;
        }
    if (b == B_OCTDN || b == B_OCTUP) {
        char t[3];
        ui.octave = (int8_t)clamp(ui.octave + (b == B_OCTUP ? 1 : -1), -2, 2);
        t[0] = ui.octave < 0 ? '-' : '+';
        t[1] = (char)('0' + (ui.octave < 0 ? -ui.octave : ui.octave));
        t[2] = 0;
        app_say("OCTAVE", t);
    } else if (b == B_SAVE) {
        app_say(save_all() ? "SAVE FAILED" : "SAVED", "");
    } else if (is_quiz()) {
        if (b == B_PLAY) {
            q_hear();
        } else if (b == B_REC) {
            q_reveal();
        }
    } else if (ui.mode == M_EXPLORE) {
        if (b == B_PLAY)
            play_shape(ex_shape(), ROOTS[ui.root], ui.inv, ui.scale_on);
        else if (b == B_SEL)
            ui.scale_on ^= 1u;
    } else if (ui.mode == M_CIRCLE) {
        const shape_t *s;
        note_t r;
        circle_chord(&s, &r);
        if (b == B_PLAY)
            play_shape(s, r, 0, 0);
        else if (b == B_SEL)
            ui.deg = wrap(ui.deg + 1, 7);
    } else if (ui.mode == M_IDENT) {
        if (b == B_PLAY && ui.id_n)
            pl_line(ui.id_note, ui.id_n, 190, 1);
        else if (b == B_REC)
            ui.id_n = 0;
    } else if (ui.mode == M_SETTINGS && b == B_SEL) {
        setting_turn(1);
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
            v = touch_vel(k);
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
        ui.rng = ui.rng * 1664525u + now + keys;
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
    if (ui.mode == M_PROGRESS && (btn >> B_REC & 1u)) {   /* REC held two seconds: start over */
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
    if (ui.mode == M_IDENT)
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
    if (ui.mode == M_EXPLORE) {
        root = note_pc(ROOTS[ui.root]);
        if (ui.scale_on)
            mask = shape_mask(ex_shape(), ROOTS[ui.root]);
        else
            n = voicing(ex_shape(), ROOTS[ui.root], ui.inv, m), shift = 0;
    } else if (ui.mode == M_CIRCLE) {
        const shape_t *s;
        note_t r;
        circle_chord(&s, &r);
        root = note_pc(r);
        n = voicing(s, r, 0, m);
        shift = 0;
    } else if (ui.mode == M_IDENT) {
        n = ui.id_n;
        for (k = 0; k < n; k++)
            m[k] = ui.id_note[k];
    }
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
        if (is_quiz() && qz.live) {
            uint32_t pc = (uint32_t)(live + 24) % 12u;
            if (qz.state != QS_ASK) {               /* the answer, where it sounds */
                for (i = 0; i < qz.q.midi_n; i++)
                    if (qz.q.answer == A_CHOICE || qz.q.topic == T_CHORD || qz.q.topic == T_SCALE || qz.q.topic == T_DIATONIC)
                        kc[k] = qz.q.midi[i] == 53u + k ? K_GOOD : kc[k];
                if (qz.q.answer == A_PLAY && !kc[k] && (qz.q.mask >> pc & 1u))
                    kc[k] = K_GOOD;
            } else if (qz.q.answer == A_PLAY) {
                if (qz.q.ordered ? 0 : (qz.a.got >> pc & 1u))
                    kc[k] = K_GOOD;
                else if (set.hints && qz.missed && (qz.q.ordered ? qz.q.seq[qz.a.at] == pc : (qz.q.mask >> pc & 1u)))
                    kc[k] = K_TONE;
                if (qz.bad_key == live && now < qz.bad_until)
                    kc[k] = K_BAD;
            }
        }
        if (pl.n && !(is_quiz() && qz.state == QS_ASK) && pl_sounding(53u + k))
            kc[k] = C_WHITE;
        if ((ui.keys >> k & 1u) && kc[k] != K_BAD && kc[k] != K_GOOD)
            kc[k] = RGB(255, 235, 120);
    }
}
static void lights(void)
{
    uint32_t k, on = 0, dim = 0, btn = 1u << MODE_BTN[ui.mode], use = 0;
    for (k = 0; k < NKEYS; k++) {
        if (!kc[k])
            continue;
        if (ui.mode == M_EXPLORE && ui.scale_on && kc[k] == K_TONE)
            dim |= 1u << k;                         /* a scale: its root bright, the rest dim */
        else
            on |= 1u << k;
    }
    for (k = 0; k < M_N; k++)
        use |= 1u << MODE_BTN[k];
    if (is_quiz() && !ui.help) {
        use = 1u << B_HOME | 1u << B_EDIT | 1u << B_SEQ | 1u << B_ARP;
        for (k = 0; k < 4u && qz.live && qz.q.answer == A_CHOICE; k++)   /* to choose from; then the right one */
            if (qz.state == QS_ASK || k == qz.q.right)
                btn |= 1u << ANS_BTN[k];
    } else {
        use |= 1u << B_SEL | 1u << B_LFO;
    }
    if (!is_quiz() || q_can_show())
        use |= 1u << B_REC;
    use |= 1u << B_GLO | 1u << B_PLAY | 1u << B_OCTDN | 1u << B_OCTUP | 1u << B_SAVE;
    if (set_dirty || prog_dirty)
        btn |= 1u << B_SAVE;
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
    note_t r = ROOTS[ui.root];
    char t[32];
    note_name(r, t);
    if (ui.scale_on) {
        text_mid(0, 240, 4, &FONT_L, t, K_ROOT);
        text_mid(0, 240, 42, &FONT_B, s->name, C_WHITE);
    } else {
        text_cat(t, s->symbol);
        if (ui.inv) {                               /* over its bass note */
            char b[8];
            note_name(shape_note(s, r, ui.inv), b);
            text_cat(t, "/");
            text_cat(t, b);
        }
        text_mid(0, 240, 4, &FONT_L, t, K_ROOT);
        text_mid(0, 240, 42, &FONT_B, s->name, C_WHITE);
    }
    note_row(66, s, r);
    if (ui.scale_on) {                              /* the steps between its notes */
        int i;
        t[0] = 0;
        for (i = 0; i < s->n; i++) {
            int d = (i + 1 < s->n ? INTERVALS[s->iv[i + 1]].semi : 12) - INTERVALS[s->iv[i]].semi;
            text_cat(t, i ? " " : "");
            text_cat(t, d == 1 ? "H" : d == 2 ? "W" : "W+H");
        }
        text_mid(0, 240, 118, &FONT_S, t, C_GRAY);
    } else {
        static const char *const INV[5] = {"ROOT POSITION", "1ST INVERSION", "2ND INVERSION", "3RD INVERSION", "4TH INVERSION"};
        text_mid(0, 240, 118, &FONT_S, INV[ui.inv], C_GRAY);
    }
}

static void draw_circle(void)
{
    static const int8_t SX[12] = {0, 50, 87, 100, 87, 50, 0, -50, -87, -100, -87, -50};
    static const int8_t CY[12] = {-100, -87, -50, 0, 50, 87, 100, 87, 50, 0, -50, -87};
    int32_t here = (ui.fifths + 12) % 12, p, i;
    char t[24];
    note_t r;
    for (p = 0; p < 12; p++) {
        int32_t d = (p - here + 12) % 12, w;
        /* the key's neighbours as that key spells them (beside C#, G# and not Ab), the rest as usual */
        int32_t f = d <= 1 ? ui.fifths + d : d == 11 ? ui.fifths - 1 : p <= 6 ? p : p - 12;
        int near = d == 0 || d == 1 || d == 11;      /* I, V and IV: the key's own major chords; ii, iii, vi inside */
        int32_t x = 74 + SX[p] * 60 / 100, y = 72 + CY[p] * 60 / 100;
        note_name((note_t)f, t);
        w = text_w(&FONT_B, t);
        if (near)
            cv_rect(x - 13, y - 9, 26, 18, d ? RGB(70, 52, 24) : K_ROOT);
        cv_text(x - w / 2, y - 8, &FONT_B, t, d ? near ? K_ROOT : C_GRAY : C_BLACK);
        x = 74 + SX[p] * 41 / 100;
        y = 72 + CY[p] * 37 / 100 + (p == 0 ? -4 : p == 6 ? 4 : 0);
        note_name(key_relative_minor(f), t);
        text_cat(t, "m");
        w = text_w(&FONT_XS, t);
        cv_text(x - w / 2, y - 7, &FONT_XS, t, d == 0 ? C_WHITE : near ? K_TONE : C_DIM);
    }
    t[0] = 0;
    text_num(t, (uint32_t)(ui.fifths < 0 ? -ui.fifths : ui.fifths));
    text_cat(t, ui.fifths < 0 ? "b" : ui.fifths ? "#" : "");
    text_mid(54, 40, 64, &FONT_B, t, C_WHITE);
    note_name(ui.fifths, t);
    text_cat(t, " MAJOR");
    cv_text(152, 2, &FONT_B, t, K_ROOT);
    for (i = 0; i < 7; i++) {
        int c = key_triad(ui.fifths, (int)i, &r);
        int32_t y = 22 + i * 17;
        if (i == ui.deg)
            cv_rect(148, y, 92, 16, RGB(24, 60, 88));
        cv_text(152, y + 1, &FONT_XS, ROMAN[i], i == ui.deg ? C_WHITE : C_GRAY);
        note_name(r, t);
        text_cat(t, CHORDS[c].symbol);
        cv_text(182, y, &FONT_B, t, i == ui.deg ? C_WHITE : K_TONE);
    }
}

static void check_mark(int32_t x, int32_t y)        /* 14 x 12 */
{
    int32_t i;
    for (i = 0; i < 12; i++)                        /* down to the right, then up */
        cv_rect(x + i, y + (i < 4 ? 5 + i : 12 - i), 2, 4, K_GOOD);
}
static void draw_quiz(void)
{
    const question_t *q = &qz.q;
    int32_t i;
    char t[40];
    if (!qz.live) {
        text_mid(0, 240, 44, &FONT_B, "NO EAR TOPICS ARE ON", C_WHITE);
        text_mid(0, 240, 68, &FONT_S, "TURN K3, OR HOME THEN EDIT", C_GRAY);
        return;
    }
    text_fit(2, q->prompt[0], C_WHITE);
    t[0] = 0;
    if (q->form == Q_EAR && qz.state != QS_ASK) {   /* what it was, now that it is answered */
        if (q->topic == T_INTERVAL) {
            note_name(q->root, t);
            text_cat(t, " UP TO ");
            note_name((note_t)(q->root + INTERVALS[IV_ITEMS[q->item]].fifths), t + 7 + (t[1] == ' ' ? 1 : 2));
        } else {
            note_list(t, t + sizeof t - 1, q->topic == T_CHORD ? &CHORDS[q->item] : &SCALES[q->item], q->root);
        }
    }
    text_mid(0, 240, 29, &FONT_S, t[0] ? t : q->prompt[1][0] ? q->prompt[1] : "LISTEN",
             ui.mode == M_EAR ? MODE_RGB[M_EAR] : K_ROOT);
    if (q->answer == A_CHOICE) {
        for (i = 0; i < 4; i++) {
            int32_t y = 50 + i * 23;
            uint16_t bg = K_PANEL, fg = C_WHITE;
            if (qz.state == QS_ASK)
                bg = i == qz.pick ? RGB(24, 60, 88) : bg;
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
    if (qz.state == QS_RIGHT) {
        text_mid(0, 240, 102, &FONT_M, "CORRECT", K_GOOD);
    } else if (qz.state == QS_WRONG) {
        text_mid(0, 240, 102, &FONT_B, qz.shown ? "THAT IS THE ANSWER" : "FOUND IT, WITH A SLIP", K_ROOT);
        text_mid(0, 240, 122, &FONT_XS, "IT WILL COME BACK SOON", C_GRAY);
    } else if (qz.missed) {
        text_mid(0, 240, 102, &FONT_B, "NOT THAT ONE. KEEP GOING", K_BAD);
    } else {
        text_mid(0, 240, 104, &FONT_S, "ANY OCTAVE", C_GRAY);
    }
}

static void draw_ident(void)
{
    reading_t r[4];
    char t[40];
    int n = identify(ui.id_note, ui.id_n, r, 4), i;
    if (!ui.id_n) {
        text_mid(0, 240, 42, &FONT_B, "HOLD SOME NOTES", C_WHITE);
        text_mid(0, 240, 66, &FONT_S, "ON THE KEYS OR OVER MIDI", C_GRAY);
        return;
    }
    if (n) {
        const shape_t *s = &CHORDS[r[0].chord];
        note_name(r[0].root, t);
        text_cat(t, s->symbol);
        if (r[0].inversion) {
            char b[8];
            note_name(shape_note(s, r[0].root, r[0].inversion), b);
            text_cat(t, "/");
            text_cat(t, b);
        }
        text_mid(0, 240, 2, &FONT_L, t, K_ROOT);
        text_mid(0, 240, 38, &FONT_B, s->name, C_WHITE);
        note_row(60, s, r[0].root);
        t[0] = 0;
        for (i = 1; i < n && i < 3; i++) {          /* the same notes under another name */
            char b[8];
            text_cat(t, i == 1 ? "ALSO " : ", ");
            note_name(r[i].root, b);
            text_cat(t, b);
            text_cat(t, CHORDS[r[i].chord].symbol);
        }
        text_mid(0, 240, 114, &FONT_S, t, C_GRAY);
        return;
    }
    t[0] = 0;
    for (i = 0; i < ui.id_n; i++) {
        static const int8_t PLAIN[12] = {0, 7, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5};
        char b[8];
        note_name(PLAIN[ui.id_note[i] % 12], b);
        text_cat(t, i ? " " : "");
        text_cat(t, b);
    }
    text_fit(14, t, K_ROOT);
    if (ui.id_n == 2) {
        int d = ui.id_note[1] - ui.id_note[0], k;
        static const uint8_t BY[13] = {IV_P8, IV_m2, IV_M2, IV_m3, IV_M3, IV_P4, IV_d5, IV_P5, IV_m6, IV_M6, IV_m7, IV_M7, IV_P8};
        k = BY[d <= 12 ? d : d % 12];
        text_mid(0, 240, 56, &FONT_B, k == IV_d5 ? "TRITONE" : INTERVALS[k].name, C_WHITE);
        if (d > 12)
            text_mid(0, 240, 78, &FONT_S, "PLUS AN OCTAVE OR MORE", C_GRAY);
    } else {
        text_mid(0, 240, 56, &FONT_B, ui.id_n == 1 ? "ONE NOTE" : "NO CHORD I KNOW", C_GRAY);
    }
}

static void draw_progress(void)
{
    int32_t i, y = 0;
    char t[48];
    int tp, it;
    for (i = 0; i < T_N; i++, y += 17) {
        uint32_t pct = prog.seen[i] ? prog.hit[i] * 100u / prog.seen[i] : 0;
        cv_text(6, y, &FONT_XS, TOPIC_NAME[i], prog.seen[i] ? C_WHITE : C_GRAY);
        cv_rect(112, y + 4, 84, 7, K_PANEL);
        cv_rect(112, y + 4, (int32_t)(84u * pct / 100u), 7, pct >= 80u ? K_GOOD : pct >= 50u ? K_ROOT : K_BAD);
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
    text_cat(t, "STREAK ");
    text_num(t, prog.streak);
    text_cat(t, "   BEST ");
    text_num(t, prog.best);
    cv_text(6, y + 4, &FONT_B, t, K_ROOT);
    t[0] = 0;
    if (weakest(&prog, 0, &tp, &it)) {
        text_cat(t, "REVIEW: ");
        item_name(tp, it, t + 8);
    }
    cv_text(6, y + 23, &FONT_XS, t[0] ? t : "NOTHING TO REVIEW YET", C_GRAY);
}

static void draw_settings(void)
{
    int32_t i;
    for (i = 0; i < 3 + T_N; i++) {
        char t[16] = "";
        int32_t y = i * 16;
        int on = i == ui.row;
        if (on)
            cv_rect(0, y, 240, 16, RGB(24, 60, 88));
        cv_text(6, y, &FONT_S, i == 0 ? "LEVEL" : i == 1 ? "SOUND" : i == 2 ? "HINTS" : TOPIC_NAME[i - 3], on ? C_WHITE : C_GRAY);
        if (i == 0)
            text_num(t, set.level);
        else
            text_cat(t, i == 1 ? SOUND_NAME[set.sound] : (i == 2 ? set.hints : set.topics >> (i - 3) & 1) ? "ON" : "OFF");
        cv_text(234 - text_w(&FONT_B, t), y, &FONT_B, t, on ? C_WHITE : K_TONE);
    }
}

static void draw_help(void)
{
    int32_t i;
    for (i = 0; i < HELP_ROWS && HELP[ui.help_page][i][0]; i++) {
        cv_text(6, i * 16, &FONT_B, HELP[ui.help_page][i][0], K_ROOT);
        cv_text(108, i * 16, &FONT_S, HELP[ui.help_page][i][1], C_WHITE);
    }
}

#ifdef PLAT_HOST
static const char *foot_now = "";
#endif
static void draw(void)
{
    static void (*const BODY[M_N])(void) = {draw_explore, draw_circle, draw_quiz, draw_quiz, draw_ident, draw_progress,
                                            draw_settings};
    static const char *const FOOT[M_N] = {"K1 ROOT  K2 TYPE  K3 SHAPE  K4 INV  LFO HELP", "K1 KEY  K2 CHORD  PLAY HEAR  LFO HELP", 0, 0,
                                          "PLAY HEAR  REC CLEAR  LFO HELP", "HOLD REC TO START OVER  LFO HELP",
                                          "SELECT ROW  K1 CHANGE  SAVE  LFO HELP"};
    const char *foot = FOOT[ui.mode];
    char t[40] = "";
    key_colours();
    lights();
    cv_begin(240, 28, C_BLACK);
    cv_rect(0, 25, 240, 2, MODE_RGB[ui.mode]);
    if (plat_ms() < ui.msg_until) {
        int32_t x = cv_text(6, 4, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 4, &FONT_B, ui.msg[1], K_ROOT);
    } else if (ui.help) {
        int32_t x = cv_text(6, 4, &FONT_B, "HELP", C_WHITE);
        cv_text(x + 8, 4, &FONT_B, help_name(), MODE_RGB[ui.help_page]);
    } else {
        cv_text(6, 4, &FONT_B, MODE_NAME[ui.mode], MODE_RGB[ui.mode]);
        if (is_quiz() && in_history()) {
            text_cat(t, "HISTORY ");
            text_num(t, hist_at + 1u);
            text_cat(t, "/");
            text_num(t, hist_n - (hist[(hist_n - 1u) % HIST_N].state == QS_ASK));
        } else if (is_quiz()) {
            text_cat(t, "L");
            text_num(t, set.level);
            text_cat(t, "   ");
            text_num(t, qz.right);
            text_cat(t, "/");
            text_num(t, qz.done);
            text_cat(t, "   STREAK ");
            text_num(t, prog.streak);
        } else {
            text_cat(t, ui.mode == M_SETTINGS ? "TEST BUILD 9" : SOUND_NAME[set.sound]);
        }
        cv_text(234 - text_w(&FONT_XS, t), 6, &FONT_XS, t, C_GRAY);
    }
    cv_blit(0, 0);
    cv_begin(240, 144, C_BLACK);
    if (ui.help)
        draw_help();
    else
        BODY[ui.mode]();
    cv_blit(0, 28);
    draw_keys();
    if (ui.help)
        foot = is_quiz() ? "TURN A KNOB FOR OTHER MODES  GLO CLOSE" : "TURN A KNOB FOR OTHER MODES  LFO CLOSE";
    else if (is_quiz() && in_history())
        foot = "K2 HISTORY  PLAY HEAR  EDIT BACK TO QUIZ  GLO HELP";
    else if (is_quiz())
        foot = qz.state != QS_ASK ? "EDIT NEXT  PLAY HEAR  K2 HISTORY  GLO HELP"
               : qz.live && qz.q.answer == A_CHOICE ? "PLAY HEAR  K2 HISTORY  K3 TOPIC  GLO HELP"
               : !q_can_show() ? "PLAY THE KEYS  K2 HISTORY  K3 TOPIC  GLO HELP"
                               : "PLAY THE KEYS  REC SHOW  K3 TOPIC  GLO HELP";
    cv_begin(240, 20, C_BLACK);
    text_mid(0, 240, 4, &FONT_T, foot, C_GRAY);
#ifdef PLAT_HOST
    foot_now = foot;
#endif
    cv_blit(0, 220);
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
    if (qz.hear_at && now >= qz.hear_at) {
        qz.hear_at = 0;
        if (is_quiz() && qz.live)
            q_hear();
    }
    if (is_quiz() && !ui.help && qz.next_at && now >= qz.next_at && !ui.keys)
        q_next();
    if (qz.bad_key >= 0 && now >= qz.bad_until) {
        qz.bad_key = -1;
        ui.redraw = 1;
    }
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ann_on() && ann_where()) {
        ann_say(APP_NAME ". ", MODE_NAME[ui.mode], ANN_NOW);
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
    else if (!strcmp(what, "right")) *got = qz.right;
    else if (!strcmp(what, "state")) *got = qz.state;
    else if (!strcmp(what, "live")) *got = qz.live;
    else if (!strcmp(what, "topic")) *got = qz.q.topic;
    else if (!strcmp(what, "drill")) *got = qz.drill;
    else if (!strcmp(what, "help")) *got = ui.help ? ui.help_page : -1;
    else if (!strcmp(what, "choice_w")) {           /* the widest answer there is: a checkmark must fit beside it */
        int k, w;
        for (*got = k = 0; k < CHORD_N; k++) w = text_w(&FONT_B, CHORDS[k].name), *got = w > *got ? w : *got;
        for (k = 0; k < SCALE_N; k++) w = text_w(&FONT_B, SCALES[k].name), *got = w > *got ? w : *got;
        for (k = 0; k < 4; k++) w = text_w(&FONT_B, qz.q.choice[k]), *got = w > *got ? w : *got;
    }
    else if (!strcmp(what, "foot_w")) *got = text_w(&FONT_T, foot_now);
    else if (!strcmp(what, "msg")) *got = plat_ms() < ui.msg_until;
    else if (!strcmp(what, "asked")) *got = (int)hist_n;
    else if (!strcmp(what, "at")) *got = (int)hist_at;
    else if (!strcmp(what, "same")) {               /* 1: the question marked (command "mark") is the one shown */
        *got = !memcmp(&host_mark, &qz.q, sizeof host_mark);
    }
    else if (!strcmp(what, "streak")) *got = prog.streak;
    else if (!strcmp(what, "best")) *got = prog.best;
    else if (!strcmp(what, "seen")) { int t; for (*got = t = 0; t < T_N; t++) *got += prog.seen[t]; }
    else if (!strcmp(what, "root")) *got = ROOTS[ui.root];
    else if (!strcmp(what, "fifths")) *got = ui.fifths;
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
    if (!strcmp(cmd, "run_answers")) {              /* N questions answered right, one after another */
        for (i = 0; i < atoi(a); i++) {
            app_host_cmd("answer", "right", "", "", "");
            q_next();
        }
        return 1;
    }
    if (!strcmp(cmd, "run_to_play")) {              /* on to a question played on the keys */
        for (i = 0; i < 200 && qz.q.answer != A_PLAY; i++)
            q_new();
        return 1;
    }
    if (!strcmp(cmd, "press_answer")) {             /* the right choice's own button */
        pressed(ANS_BTN[qz.q.right]);
        return 1;
    }
    if (strcmp(cmd, "answer"))
        return 0;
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
