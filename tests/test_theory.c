/* SPDX-License-Identifier: MPL-2.0 */
/* Expected values are written out by hand from standard theory, not computed by the code under test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/core/theory.h"
#include "../src/core/quiz.h"
#include "../src/core/study.h"
#include "../src/core/learn.h"
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static note_t N(const char *s)
{
    int n;
    char t[8];
    for (n = -20; n <= 20; n++) { note_name((note_t)n, t); if (!strcmp(t, s)) return (note_t)n; }
    printf("no note %s\n", s); fails++; return 0;
}
static void spell(const shape_t *s, const char *root, const char *want)
{
    char got[64] = "", t[8];
    int i;
    for (i = 0; i < s->n; i++) { note_name(shape_note(s, N(root), i), t); if (i) strcat(got, " "); strcat(got, t); }
    CHECK(!strcmp(got, want), "%s %s: got %s want %s", root, s->name, got, want);
}
static void C(const char *r, const char *sym, const char *w) { int i = chord_find(sym); CHECK(i >= 0, "chord %s", sym); if (i >= 0) spell(&CHORDS[i], r, w); }
static void S(const char *r, const char *nm, const char *w) { int i = scale_find(nm); CHECK(i >= 0, "scale %s", nm); if (i >= 0) spell(&SCALES[i], r, w); }

static void id(const char *want, int inv, int n, int a, int b, int c, int d)
{
    uint8_t m[4] = {(uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)d};
    reading_t r[4];
    char got[24] = "none";
    int k = identify(m, n, r, 4);
    if (k) { note_name(r[0].root, got); strcat(got, CHORDS[r[0].chord].symbol); }
    CHECK(k && !strcmp(got, want) && r[0].inversion == inv, "identify: got %s inv %d want %s inv %d", got, k ? r[0].inversion : -1, want, inv);
}

/* a question of these topics in some key, with nothing asked before */
/* a choice that the level has not come to: a player can't know it */
static int unmet(const question_t *q, int level)
{
    int i, j, n = 0;
    for (j = 0; j < q->choice_n; j++) {
        for (i = 0; i < CHORD_N && q->topic == T_CHORD; i++) n += CHORDS[i].level > level && !strcmp(q->choice[j], CHORDS[i].name);
        for (i = 0; i < SCALE_N && (q->topic == T_SCALE || q->topic == T_STEPS); i++) {
            char st[40]; scale_steps(&SCALES[i], st);
            n += SCALES[i].level > level && (!strcmp(q->choice[j], SCALES[i].name) || !strcmp(q->choice[j], st));
        }
        n += level == 1 && q->topic == T_INTERVAL && (strstr(q->choice[j], "7TH") || strstr(q->choice[j], "6TH") || strstr(q->choice[j], "AUG"));
        n += level < 5 && !strncmp(q->choice[j], "AUGMENTED ", 10) && q->topic == T_INTERVAL;
    }
    return n;
}
static int any(question_t *q, const progress_t *p, unsigned topics, int level, int ear, uint32_t *rng)
{
    static asked_t none;
    ask_t a = {(uint8_t)topics, (uint8_t)level, (uint8_t)ear, (uint8_t)!ear, {0, 0}, -1};
    a.key = progress_key((int)quiz_rnd(rng, KEY_N));
    memset(&none, 0, sizeof none);
    return quiz_next(q, p, &a, &none, 0, 0, rng);
}
static uint8_t was[PROGRESS_1_1];                /* progress as older versions saved it */
static void old_put16(int at, unsigned v) { was[at] = (uint8_t)v; was[at + 1] = (uint8_t)(v >> 8); }

int main(void)
{
    int i, j, lv, t;
    char s[8];
    {   /* what the study modes show */
        char o[40];
        uint8_t m[TH_MAX + 1];
        chord_label(&CHORDS[chord_find("maj7")], N("D"), 1, o); CHECK(!strcmp(o, "Dmaj7/F#"), "label %s", o);
        chord_label(&CHORDS[0], N("Bb"), 0, o); CHECK(!strcmp(o, "Bb"), "label %s", o);
        scale_steps(&SCALES[0], o); CHECK(!strcmp(o, "W W H W W W H"), "steps %s", o);
        CHECK(example(&CHORDS[0], N("C"), 1, 0, m) == 3 && m[0] == 64 && m[1] == 67 && m[2] == 72, "C/E is E G C");
        CHECK(example(&SCALES[0], N("C"), 0, 1, m) == 8 && m[0] == 60 && m[7] == 72, "a scale goes home");
        note_name(circle_key(7, 8), o); CHECK(!strcmp(o, "G#"), "beside C#: %s", o);
        note_name(circle_key(0, 8), o); CHECK(!strcmp(o, "Ab"), "opposite C: %s", o);
        CHECK(circle_wrap(8) == N("Ab") && circle_wrap(-8) == N("E"), "the circle closes");
        CHECK(!strcmp(interval_between(6), "TRITONE") && !strcmp(interval_between(19), "PERFECT 5TH"), "between");
    }
    static const char *const PCS[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    for (i = 0; i < 12; i++) CHECK(note_pc(N(PCS[i])) == i, "pc %s", PCS[i]);
    CHECK(note_pc(N("Cb")) == 11 && note_pc(N("E#")) == 5 && note_pc(N("Bbb")) == 9 && note_pc(N("Fx")) == 7, "enharmonics");
    /* fifths must agree with semitones for every interval */
    for (i = 0; i < IV_N; i++) CHECK(note_pc(INTERVALS[i].fifths) == INTERVALS[i].semi % 12, "interval %s", INTERVALS[i].name);

    C("C", "", "C E G"); C("F#", "", "F# A# C#"); C("Eb", "m", "Eb Gb Bb"); C("B", "dim", "B D F"); C("C", "aug", "C E G#");
    C("D", "sus2", "D E A"); C("G", "sus4", "G C D"); C("G", "7", "G B D F"); C("Ab", "maj7", "Ab C Eb G"); C("F", "m7", "F Ab C Eb");
    C("B", "m7b5", "B D F A"); C("C", "dim7", "C Eb Gb Bbb"); C("A", "m(maj7)", "A C E G#"); C("C", "6", "C E G A"); C("C", "m6", "C Eb G A");
    C("E", "add9", "E G# B F#"); C("D", "9", "D F# A C E"); C("Bb", "maj9", "Bb D F A C"); C("C", "m9", "C Eb G Bb D");
    S("F#", "MAJOR (IONIAN)", "F# G# A# B C# D# E#"); S("Cb", "MAJOR (IONIAN)", "Cb Db Eb Fb Gb Ab Bb");
    S("C", "MINOR (AEOLIAN)", "C D Eb F G Ab Bb"); S("D", "DORIAN", "D E F G A B C"); S("E", "PHRYGIAN", "E F G A B C D");
    S("F", "LYDIAN", "F G A B C D E"); S("G", "MIXOLYDIAN", "G A B C D E F"); S("B", "LOCRIAN", "B C D E F G A");
    S("A", "HARMONIC MINOR", "A B C D E F G#"); S("A", "MELODIC MINOR", "A B C D E F# G#"); S("C", "MAJOR PENTATONIC", "C D E G A");
    S("A", "MINOR PENTATONIC", "A C D E G"); S("A", "BLUES", "A C D Eb E G"); S("C", "WHOLE TONE", "C D E F# G# Bb");
    S("C", "DIMINISHED (W-H)", "C D Eb F Gb Ab A B");

    { /* the steps, as Open Music Theory gives them (viva.pressbooks.pub/openmusictheory: Major Scales, Minor Scales,
       * Introduction to Diatonic Modes, Collections; its 3Hs is W+H here) */
        static const char *const STEPS[][2] = {
            {"MAJOR (IONIAN)", "W W H W W W H"}, {"MINOR (AEOLIAN)", "W H W W H W W"}, {"HARMONIC MINOR", "W H W W H W+H H"},
            {"MELODIC MINOR", "W H W W W W H"}, {"DORIAN", "W H W W W H W"}, {"PHRYGIAN", "H W W W H W W"},
            {"LYDIAN", "W W W H W W H"}, {"MIXOLYDIAN", "W W H W W H W"}, {"MAJOR PENTATONIC", "W W W+H W W+H"},
            {"WHOLE TONE", "W W W W W W"}, {"DIMINISHED (W-H)", "W H W H W H W H"}};
        for (i = 0; i < (int)(sizeof STEPS / sizeof STEPS[0]); i++) {
            char o[40];
            scale_steps(&SCALES[scale_find(STEPS[i][0])], o);
            CHECK(!strcmp(o, STEPS[i][1]), "%s: %s", STEPS[i][0], o);
        }
    }
    { /* two notes are spelled as the interval they are called */
        static const struct { int low, high; const char *want, *is; } TWO[] = {
            {60, 61, "C Db", "MINOR 2ND"}, {61, 65, "Db F", "MAJOR 3RD"}, {66, 69, "F# A", "MINOR 3RD"}, {60, 66, "C F#", "TRITONE"},
            {65, 71, "F B", "TRITONE"}, {59, 65, "B F", "TRITONE"}, {64, 72, "E C", "MINOR 6TH"}, {63, 70, "Eb Bb", "PERFECT 5TH"}};
        note_t w[2];
        char o[16], b[8];
        for (i = 0; i < (int)(sizeof TWO / sizeof TWO[0]); i++) {
            interval_spell(TWO[i].low, TWO[i].high, w);
            note_name(w[0], o); note_name(w[1], b); strcat(o, " "); strcat(o, b);
            CHECK(!strcmp(o, TWO[i].want) && !strcmp(interval_between(TWO[i].high - TWO[i].low), TWO[i].is), "%s is %s", TWO[i].want, o);
        }
        for (i = 48; i < 72; i++) for (j = i + 1; j < 90; j++) {
            static const int LETTERS[13] = {0, 1, 1, 2, 2, 3, 0, 4, 5, 5, 6, 6, 0};     /* a 3rd is two letters up, and so on */
            int d = (j - i) % 12, up;
            interval_spell(i, j, w);
            up = (note_letter(w[1]) - note_letter(w[0]) + 7) % 7;
            CHECK(note_pc(w[0]) == i % 12 && note_pc(w[1]) == j % 12 && (d == 6 ? up == 3 || up == 4 : up == LETTERS[d]), "%d %d", i, j);
        }
    }
    { /* the 7th degree is diminished, and its 7th chord half diminished; a tritone by ear is neither a 4th nor a 5th */
        progress_t p; question_t q; uint32_t rng = 9; char o[20]; int triad = 0, seventh = 0, heard = 0, seen_it = 0;
        progress_reset(&p);
        for (i = 0; i < 4000; i++) for (lv = 2; lv <= 4; lv += 2) {
            any(&q, &p, 1u << T_DIATONIC, lv, 0, &rng);
            if (q.item >= 7) continue;
            if (q.item == 6) { int ok = !strncmp(q.prompt[0], lv == 4 ? "vii7b5 IN " : "vii dim IN ", lv == 4 ? 10 : 11); CHECK(ok, "%s", q.prompt[0]); lv == 4 ? seventh++ : triad++; }
            else CHECK(!strstr(q.prompt[0], "dim") && !strstr(q.prompt[0], "b5") && !strstr(q.prompt[0], "77"), "%s", q.prompt[0]);
            for (t = 0; t < 2; t++) {
                any(&q, &p, 1u << T_INTERVAL, 2, t, &rng);
                if (q.answer == A_PLAY || q.item != 7) continue;
                CHECK(!strcmp(q.choice[q.right], t ? "TRITONE" : "DIMINISHED 5TH"), "%s", q.choice[q.right]); t ? heard++ : seen_it++;
            }
        }
        CHECK(triad && seventh && heard && seen_it, "each was asked");
        item_name(T_DIATONIC, 6, o); CHECK(!strcmp(o, "vii dim IN MAJOR"), "%s", o);
        item_name(T_DIATONIC, 4, o); CHECK(!strcmp(o, "V IN MAJOR"), "%s", o);
    }

    { /* keys */
        static const char *const SIG[15] = {"Bb Eb Ab Db Gb Cb Fb","Bb Eb Ab Db Gb Cb","Bb Eb Ab Db Gb","Bb Eb Ab Db","Bb Eb Ab","Bb Eb","Bb","","F#","F# C#","F# C# G#","F# C# G# D#","F# C# G# D# A#","F# C# G# D# A# E#","F# C# G# D# A# E# B#"};
        static const char *const MAJ[15] = {"Cb","Gb","Db","Ab","Eb","Bb","F","C","G","D","A","E","B","F#","C#"};
        static const char *const MIN[15] = {"Ab","Eb","Bb","F","C","G","D","A","E","B","F#","C#","G#","D#","A#"};
        for (i = 0; i < 15; i++) {
            char got[40] = ""; note_t x;
            for (j = 0; key_sig_note(i - 7, j, &x); j++) { note_name(x, s); if (j) strcat(got, " "); strcat(got, s); }
            CHECK(!strcmp(got, SIG[i]), "sig %d: %s", i - 7, got);
            note_name((note_t)(i - 7), s); CHECK(!strcmp(s, MAJ[i]), "major %s", s);
            note_name(key_relative_minor(i - 7), s); CHECK(!strcmp(s, MIN[i]), "minor %s", s);
        }
        static const char *const TRI[7] = {"D","Em","F#m","G","A","Bm","C#dim"}, *const SEV[7] = {"Dmaj7","Em7","F#m7","Gmaj7","A7","Bm7","C#m7b5"};
        for (i = 0; i < 7; i++) {
            note_t r; int c = key_triad(2, i, &r); char g[16];
            note_name(r, g); strcat(g, CHORDS[c].symbol); CHECK(!strcmp(g, TRI[i]), "triad %s", g);
            c = key_seventh(2, i, &r); note_name(r, g); strcat(g, CHORDS[c].symbol); CHECK(!strcmp(g, SEV[i]), "7th %s", g);
        }
    }
    { /* minor keys: the chords in use, checked against Open Music Theory (Roman Numerals) and Puget Sound (Diatonic
       * Chords in Minor) */
        static const char *const AM[9][4] = {{"i", "Am", "i7", "Am7"}, {"ii dim", "Bdim", "ii7b5", "Bm7b5"}, {"III", "C", "IIImaj7", "Cmaj7"},
            {"iv", "Dm", "iv7", "Dm7"}, {"v", "Em", "v7", "Em7"}, {"V", "E", "V7", "E7"}, {"VI", "F", "VImaj7", "Fmaj7"}, {"VII", "G", "VII7", "G7"},
            {"vii dim", "G#dim", "vii dim7", "G#dim7"}};
        static const char *const FM[9] = {"Fm", "Gdim", "Ab", "Bbm", "Cm", "C", "Db", "Eb", "Edim"};
        mkey_t am = key_make(0, 1), fm = key_make(-4, 1), k;
        char o[16], g[16]; note_t r; int c;
        for (i = 0; i < 7; i++) {                   /* a 7 alone is never a major 7th */
            static const char *const MAJ[7] = {"Imaj7", "ii7", "iii7", "IVmaj7", "V7", "vi7", "vii7b5"};
            key_roman(key_make(0, 0), i, 1, o); CHECK(!strcmp(o, MAJ[i]), "C major %d: %s", i, o);
        }
        CHECK(key_chords(am) == 9 && key_chords(key_make(0, 0)) == 7, "how many chords");
        for (i = 0; i < 9; i++) for (j = 0; j < 2; j++) {
            key_roman(am, i, j, o); CHECK(!strcmp(o, AM[i][2 * j]), "A minor %d: %s", i, o);
            c = key_chord(am, i, j, &r); note_name(r, g); strcat(g, CHORDS[c].symbol); CHECK(!strcmp(g, AM[i][2 * j + 1]), "A minor %s: %s", o, g);
        }
        for (i = 0; i < 9; i++) { c = key_chord(fm, i, 0, &r); note_name(r, g); strcat(g, CHORDS[c].symbol); CHECK(!strcmp(g, FM[i]), "F minor: %s", g); }
        for (i = 0; i < 7; i++) for (j = 0; j < 2; j++) { note_t x; k = key_make(3, 0);
            CHECK(key_chord(k, i, j, &r) == (j ? key_seventh(3, i, &x) : key_triad(3, i, &x)) && r == x, "major as before"); }
        for (i = -7; i <= 7; i++) for (j = 0; j < 2; j++) {
            k = key_make(i, j);
            CHECK(key_ok(k) && key_sig(k) == i && key_sig(key_relative(k)) == i && key_relative(key_relative(k)).tonic == k.tonic, "key %d %d", i, j);
            CHECK(key_ok(key_parallel(k)) && note_pc(key_parallel(k).tonic) == note_pc(k.tonic), "parallel %d %d", i, j);
        }
        key_short(key_make(-5, 1), o); CHECK(!strcmp(o, "Bbm"), "%s", o);
        key_short(key_make(2, 0), o); CHECK(!strcmp(o, "D"), "%s", o);
        key_name(key_relative(key_make(0, 0)), o); CHECK(!strcmp(o, "A MINOR"), "%s", o);
        key_name(key_parallel(key_make(0, 0)), o); CHECK(!strcmp(o, "C MINOR") && key_sig(key_parallel(key_make(0, 0))) == -3, "%s", o);
        key_name(key_parallel(key_make(4, 1)), o); CHECK(!strcmp(o, "C# MAJOR"), "%s", o);
        k.tonic = 8; k.minor = 0; key_name(key_near(k), o); CHECK(!strcmp(o, "Ab MAJOR"), "%s", o);
    }
    id("C", 0, 3, 60, 64, 67, 0); id("C", 1, 3, 64, 67, 72, 0); id("C", 2, 3, 55, 60, 64, 0); id("Eb", 0, 3, 63, 67, 70, 0);
    id("G7", 0, 4, 55, 59, 62, 65); id("G7", 3, 4, 53, 55, 59, 62); id("Am7", 0, 4, 57, 60, 64, 67); id("C6", 0, 4, 60, 64, 67, 69);
    id("Bdim7", 0, 4, 59, 62, 65, 68); id("Dsus4", 0, 3, 62, 67, 69, 0);
    { uint8_t m[2] = {60, 61}; reading_t r[2]; CHECK(identify(m, 2, r, 2) == 0 && identify(m, 0, r, 2) == 0, "no chord"); }

    { /* every question generated must be well formed and answerable */
        progress_t p; question_t q; uint32_t rng = 1; long made = 0; int seen[T_N][ITEMS_MAX] = {{0}};
        progress_reset(&p); CHECK(progress_valid(&p), "fresh progress");
        for (lv = 1; lv <= LEVEL_N; lv++) for (int ear = 0; ear < 2; ear++) for (i = 0; i < 40000; i++) {
            int bad = 0;
            if (!any(&q, &p, (1u << T_N) - 1, lv, ear, &rng)) { CHECK(0, "no question"); break; }
            made++; seen[q.topic][q.item]++; bad |= !topic_asked(q.topic, lv, ear);
            bad |= !q.prompt[0][0] || strlen(q.prompt[0]) > 26 || strlen(q.prompt[1]) > 26;
            bad |= !q.midi_n;
            for (j = 0; j < q.midi_n; j++) bad |= q.midi[j] < 53 || q.midi[j] > 79;  /* the FM-1's own keys: F3..G5 */
            if (q.answer == A_PLAY) {
                answer_t a = {0}; int r = ANS_MORE;
                bad |= !q.mask || ear || !q.want_n;
                { uint16_t w = 0; for (j = 0; j < q.want_n; j++) { w |= (uint16_t)(1u << note_pc(q.want[j])); bad |= note_acc(q.want[j]) > 1 + (q.topic == T_DIATONIC) || note_acc(q.want[j]) < -2; } bad |= w != q.mask; }
                if (q.ordered) for (j = 0; j < q.seq_n; j++) r = answer_note(&a, &q, 60 + q.seq[j]);
                else for (j = 0; j < 12; j++) if (q.mask >> j & 1) r = answer_note(&a, &q, 60 + j);
                bad |= r != ANS_DONE || a.wrong;
            } else {
                bad |= q.right >= q.choice_n || unmet(&q, lv);
                bad |= q.choice_n != 4 && !(q.topic == T_CHORD && q.choice_n == lv + 1) && !(q.topic == T_SCALE && lv == 1 && q.choice_n == 2);
                for (j = 0; j < q.choice_n; j++) { bad |= !q.choice[j][0]; for (t = 0; t < j; t++) bad |= !strcmp(q.choice[j], q.choice[t]); }
            }
            if (bad) { CHECK(0, "bad question lv%d ear%d topic%d item%d [%s|%s]", lv, ear, q.topic, q.item, q.prompt[0], q.prompt[1]); if (fails > 12) return 1; }
        }
        checks += (int)made;
        /* and every question there is, one by one, in every key too; the same numbers make the same question */
        for (lv = 1; lv <= LEVEL_N; lv++) for (int ear = 0; ear < 2; ear++) for (int ky = -1; ky < 30; ky++) {
            ask_t a = {(1u << T_N) - 1u, (uint8_t)lv, (uint8_t)ear, (uint8_t)(ky >= 0), {0, 0}, -1};
            int count = 0, all;
            static asked_t none;
            if (ky >= 0) a.key = key_make(ky % 15 - 7, ky >= 15);
            for (t = 0; t < T_N; t++) for (i = 0; i < ITEMS_MAX; i++) { variants_t v = i < topic_items(t) ? quiz_variants(&a, t, i) : 0;
                CHECK(!v || topic_asked(t, lv, ear), "topic %d has questions at level %d", t, lv);
                for (int b = 0; b < 64; b++) if (v >> b & 1u) {
                    question_t w; int bad = 0;
                    quiz_make(&q, &a, t, i, b, &rng); quiz_make(&w, &a, t, i, b, &rng); count++; checks++; seen[t][i]++;
                    bad |= strcmp(q.prompt[0], w.prompt[0]) || strcmp(q.prompt[1], w.prompt[1]) || q.mask != w.mask || q.root != w.root;
                    bad |= q.item != i || q.variant != b || q.topic != t || !q.prompt[0][0] || !q.midi_n || strlen(q.prompt[0]) > 26;
                    if (q.answer == A_PLAY) { uint16_t m = 0; for (j = 0; j < q.want_n; j++) { m |= (uint16_t)(1u << note_pc(q.want[j])); bad |= note_acc(q.want[j]) > 2 || note_acc(q.want[j]) < -2; } bad |= m != q.mask || !m; }
                    else for (bad |= q.choice_n < 2 || unmet(&q, lv), j = 0; j < q.choice_n; j++) for (int c = 0; c < j; c++) bad |= !strcmp(q.choice[j], q.choice[c]);
                    for (j = 0; j < q.midi_n; j++) bad |= q.midi[j] < 53 || q.midi[j] > 79;
                    if (bad) CHECK(0, "bad: lv%d ear%d key%d topic%d item%d v%d [%s|%s]", lv, ear, ky, t, i, b, q.prompt[0], q.prompt[1]);
                } }
            CHECK(quiz_left(&a, &none, (1u << T_N) - 1u, &all) == count && all == count && count, "counted %d", count);
        }
        { /* in a key: its own chords, 7ths at their level; and its own signature */
            ask_t a = {(1u << T_N) - 1u, 2, 0, 1, {0, 0}, -1}; static asked_t none; int all;
            a.key = key_make(0, 1);
            quiz_left(&a, &none, 1u << T_DIATONIC, &all); CHECK(all == 8, "A minor's chords: %d", all);
            quiz_left(&a, &none, 1u << T_KEYSIG, &all); CHECK(all == 1, "and its signature: %d", all);
            quiz_make(&q, &a, T_DIATONIC, 11, 10, &rng); CHECK(!strcmp(q.prompt[0], "V IN A MINOR") && q.mask == (1u << 4 | 1u << 8 | 1u << 11), "%s", q.prompt[0]);
            a.level = 4;
            quiz_make(&q, &a, T_DIATONIC, 14, 28, &rng); CHECK(!strcmp(q.prompt[0], "vii dim7 IN A MINOR"), "%s", q.prompt[0]);
            a.level = 1;
            quiz_make(&q, &a, T_KEYSIG, 15 + 4, 1, &rng); CHECK(!strcmp(q.prompt[0], "3 FLATS") && !strcmp(q.prompt[1], "WHICH MINOR KEY?") && !strcmp(q.choice[q.right], "C MINOR"), "%s %s", q.prompt[0], q.choice[q.right]);
            quiz_make(&q, &a, T_CIRCLE, 15 + 7, 2, &rng); CHECK(!strcmp(q.prompt[0], "A MINOR") && !strcmp(q.choice[q.right], "C MAJOR"), "%s %s", q.prompt[0], q.choice[q.right]);
        }
        { /* the sets: each key has questions enough at each level; every right answer fills a place, and a set can be finished.
             All of them: 100 percent */
            progress_t g; progress_reset(&g);
            CHECK(!progress_percent(&g, 0), "0 at first");
            for (i = 0; i < KEY_N; i++) CHECK(progress_key_at(progress_key(i)) == i, "key %d", i);
            CHECK(progress_key_at(key_make(6, 0)) == progress_key_at(key_make(-6, 0)), "F# and Gb are one");
            for (lv = 1; lv <= LEVEL_N; lv++) for (int ky = 0; ky < 30; ky++) {
                places_t s_; asked_t k; uint32_t filled = 0; int n = 0, fresh;
                ask_t a = {(1u << T_N) - 1u, (uint8_t)lv, 0, 1, {0, 0}, -1};
                a.key = key_make(ky % 15 - 7, ky >= 15);
                memset(&k, 0, sizeof k);
                fresh = !progress_set(&g, lv, progress_key_at(a.key));
                quiz_places(&s_, lv, a.key);
                CHECK(s_.n == PLACES || ((ky % 15 < 2 || ky % 15 == 14) && s_.n >= 10), "level %d key %d: %d places", lv, ky, s_.n);
                while (n < 99 && quiz_next(&q, &g, &a, &k, &s_, filled, &rng)) {
                    uint32_t f = quiz_place(&s_, filled, &q);
                    CHECK(f, "level %d key %d: a question without a place", lv, ky);
                    filled |= f; quiz_done(&k, &q, 1); n++;
                    quiz_keep(&g, lv, a.key, &s_, filled);
                    if (fresh && n < s_.n) CHECK(progress_set(&g, lv, progress_key_at(a.key)) == n, "kept as it goes");
                }
                CHECK(n == s_.n && progress_set(&g, lv, progress_key_at(a.key)) == PLACES, "level %d key %d: %d of %d", lv, ky, n, s_.n);
            }
            CHECK(progress_percent(&g, 0) == 100 && progress_percent(&g, 3) == 100 && progress_key_percent(&g, 7) == 100 && progress_valid(&g), "complete");
            { progress_t h; CHECK(progress_load(&h, &g, sizeof g) && progress_percent(&h, 0) == 100, "and saved"); }
        }
        { /* progress saved by build 10 comes back, item by item */
            progress_t n;
            was[0] = 1; was[4 + 24 * T_CHORD + 5] = 3; was[4 + 144 + 24 * T_KEYSIG + 14] = 7; was[4 + 24 * T_DIATONIC + 6] = 2;
            old_put16(292 + 2 * T_CHORD, 900); old_put16(304 + 2 * T_CHORD, 800); old_put16(316, 5); old_put16(318, 12);
            CHECK(progress_load(&n, was, PROGRESS_OLD) && n.version == QUIZ_VERSION && n.box[T_CHORD][5] == 3 && n.miss[T_KEYSIG][14] == 7
                  && n.box[T_DIATONIC][6] == 2 && n.seen[T_CHORD] == 900 && n.hit[T_CHORD] == 800 && n.streak == 5 && n.best == 12, "old progress");
            { progress_t again; CHECK(progress_load(&again, &n, sizeof n) && !memcmp(&again, &n, sizeof n), "and is kept"); }
            was[0] = 7; CHECK(!progress_load(&n, was, PROGRESS_OLD) && !n.best, "nonsense is not");
            CHECK(!progress_load(&n, was, 100), "nor another size");
            /* and by 1.0.0, with 30 items a topic */
            memset(was, 0, sizeof was); was[0] = 2; was[4 + 30 * T_DIATONIC + 14] = 3; was[4 + 180 + 30 * T_CIRCLE + 29] = 9;
            old_put16(364 + 2 * T_DIATONIC, 50); old_put16(376 + 2 * T_DIATONIC, 40); old_put16(388, 3); old_put16(390, 8);
            CHECK(progress_load(&n, was, PROGRESS_1_0) && n.box[T_DIATONIC][14] == 3 && n.miss[T_CIRCLE][29] == 9 && n.seen[T_DIATONIC] == 50 && n.hit[T_DIATONIC] == 40
                  && n.streak == 3 && n.best == 8 && !n.seen[T_STEPS] && !n.box[T_STEPS][0], "1.0.0's progress");
            /* and by 1.1.0, before there were sets */
            progress_reset(&n); n.box[T_STEPS][13] = 4; n.seen[T_STEPS] = 30; n.hit[T_STEPS] = 20; n.streak = 2; n.best = 31;
            memcpy(was, &n, PROGRESS_1_1); memset(&n, 255, sizeof n);
            CHECK(progress_load(&n, was, PROGRESS_1_1) && n.box[T_STEPS][13] == 4 && n.hit[T_STEPS] == 20 && n.best == 31 && !progress_percent(&n, 0), "1.1.0's progress");
        }
        for (t = 0; t < T_N; t++) for (i = 0; i < topic_items(t); i++) CHECK(seen[t][i], "never asked: topic %d item %d", t, i);
        CHECK(!any(&q, &p, 1u << T_KEYSIG, 2, 1, &rng), "ear quiz with nothing to hear");
        { /* an altered interval always has the one that sounds the same beside it, and is not asked by ear */
          int n = 0;
          for (i = 0; i < 500; i++) {
              if (!any(&q, &p, 1u << T_INTERVAL, 5, 0, &rng) || q.answer != A_CHOICE) continue;
              const char *twin = q.item == 12 ? "DIMINISHED 5TH" : q.item == 13 ? "MINOR 6TH" : "MAJOR 6TH"; int has = 0;
              for (j = 0; j < q.choice_n; j++) has += !strcmp(q.choice[j], twin);
              CHECK(has == 1 && q.item >= 12, "%s without %s", q.choice[q.right], twin); n++; }
          CHECK(n > 100 && !topic_asked(T_INTERVAL, 5, 1), "%d of them", n); }
        /* one right answer only: no other choice is the same notes from another root */
        for (i = 0; i < 20000; i++) {
            any(&q, &p, 1u << T_CHORD, 1 + i % LEVEL_N, i & 1, &rng);
            for (j = 0; j < q.choice_n; j++) for (t = 0; t < CHORD_N; t++) if (j != q.right && !strcmp(q.choice[j], CHORDS[t].name))
                for (int r = -5; r < 7; r++) CHECK(shape_mask(&CHORDS[t], (note_t)r) != shape_mask(&CHORDS[q.item], 0), "%s and %s", CHORDS[t].name, CHORDS[q.item].name);
        }
        /* nothing is asked before what it is made of: the chords of a key at their own level or below */
        for (int m = 0; m < 2; m++) for (i = 0; i < key_chords(key_make(0, m)); i++) { note_t r;
            CHECK(CHORDS[key_chord(key_make(0, m), i, 0, &r)].level <= 2 && CHORDS[key_chord(key_make(0, m), i, 1, &r)].level <= 4, "chord %d of a key", i); }
        /* review: known items fade, a missed one returns */
        { int c = 0, k = 0; for (i = 0; i < topic_items(T_CHORD); i++) p.box[T_CHORD][i] = 4; p.box[T_CHORD][6] = 0;
          for (i = 0; i < 4000; i++) { any(&q, &p, 1u << T_CHORD, 3, 0, &rng); c += q.item == 6; k += q.item == 7; }
          CHECK(c > 10 * k, "missed %d known %d", c, k); }
        q.topic = T_CHORD; q.item = 0; progress_reset(&p);
        quiz_score(&q, &p, 1); quiz_score(&q, &p, 1); CHECK(p.box[T_CHORD][0] == 2 && p.streak == 2 && p.best == 2, "right twice");
        quiz_score(&q, &p, 0); CHECK(p.box[T_CHORD][0] == 0 && p.streak == 0 && p.best == 2 && p.seen[T_CHORD] == 3 && p.hit[T_CHORD] == 2, "missed");
        { int tt, it; CHECK(weakest(&p, 0, &tt, &it) && tt == T_CHORD && it == 0 && !weakest(&p, 1, &tt, &it), "weakest"); }
        p.box[0][0] = 9; CHECK(!progress_valid(&p), "corrupt progress");
        { answer_t a = {0}; question_t w; memset(&w, 0, sizeof w); w.mask = 1u << 0 | 1u << 4 | 1u << 7;
          CHECK(answer_note(&a, &w, 60) == ANS_MORE && answer_note(&a, &w, 61) == ANS_WRONG && answer_note(&a, &w, 64) == ANS_MORE && answer_note(&a, &w, 79) == ANS_DONE && a.wrong == 1, "played answer"); }
    }
    { /* the lessons: every scale has one, with two tunes or more that keep to it (two also have minor notes going down) */
        int s2, used = 0;
        for (i = 0; i < LESSON_N; i++) {
            const lesson_t *l = &LESSONS[i];
            sound_t m[PLAY_MAX];
            uint16_t in;
            int page, tunes = 0;
            s2 = scale_find(l->scale); CHECK(s2 >= 0 && !(used >> s2 & 1), "lesson %s", l->scale); used |= 1 << s2;
            CHECK(l->what[0] && l->steps[0] && l->tips[0], "lesson %s", l->scale);
            CHECK(lesson_page(l, 0, 0) == LP_WHAT && lesson_page(l, 2, 0) == LP_STEPS && lesson_page(l, lesson_pages(l) - 2, 0) == LP_TIPS && lesson_page(l, lesson_pages(l) - 1, 0) == LP_TRY, "pages %s", l->scale);
            for (page = 0; page < lesson_pages(l); page++) {
                const tune_t *u = 0;
                if (lesson_page(l, page, &u) != LP_TUNE) { CHECK(!u, "no tune"); continue; }
                tunes++;
                CHECK(u && u->n <= PLAY_MAX && !strcmp(lesson_title(l, page), u->name), "tune %s", l->scale);
                for (t = -7; t <= 10; t++) {
                    int n = tune_notes(u, (note_t)t, m), k;
                    in = shape_mask(&SCALES[s2], (note_t)t);
                    if (!strcmp(l->scale, "MELODIC MINOR")) in |= (uint16_t)(1u << note_pc((note_t)(t - 2)));
                    if (!strncmp(u->name, "BOURREE", 7)) in |= (uint16_t)(1u << note_pc((note_t)(t - 4)));
                    for (k = 0; k < n; k++) CHECK(m[k].note >= 53 && m[k].note <= 79 && (in >> m[k].note % 12 & 1u) && m[k].len && (!k || m[k].at > m[k - 1].at), "%s in %d: note %d is %d", u->name, t, k, m[k].note);
                    CHECK(m[n - 1].note % 12 == note_pc((note_t)t) || !strcmp(u->name, "AMAZING GRACE") || !strcmp(u->name, "GOD REST YE MERRY"), "%s comes home", u->name);
                }
            }
            CHECK(tunes >= 2, "%s: %d tunes", l->scale, tunes);
        }
        CHECK(LESSON_N == SCALE_N, "a lesson for each scale");
    }
    { /* the steps, by hand, and their questions in all three ways */
        static const char *const STEP[][2] = {{"MAJOR (IONIAN)", "W W H W W W H"}, {"MINOR (AEOLIAN)", "W H W W H W W"}, {"MAJOR PENTATONIC", "W W W+H W W+H"},
            {"MINOR PENTATONIC", "W+H W W W+H W"}, {"DORIAN", "W H W W W H W"}, {"MIXOLYDIAN", "W W H W W H W"}, {"HARMONIC MINOR", "W H W W H W+H H"},
            {"BLUES", "W+H W H H W+H W"}, {"PHRYGIAN", "H W W W H W W"}, {"LYDIAN", "W W W H W W H"}, {"LOCRIAN", "H W W H W W W"},
            {"MELODIC MINOR", "W H W W W W H"}, {"WHOLE TONE", "W W W W W W"}, {"DIMINISHED (W-H)", "W H W H W H W H"}};
        ask_t a = {1u << T_STEPS, 5, 0, 0, {0, 0}, -1}; question_t q; uint32_t rng = 5; char o[40]; uint8_t r[2];
        CHECK((int)(sizeof STEP / sizeof STEP[0]) == SCALE_N, "all of them");
        for (i = 0; i < SCALE_N; i++) {
            scale_steps(&SCALES[i], o); CHECK(!strcmp(SCALES[i].name, STEP[i][0]) && !strcmp(o, STEP[i][1]), "%s: %s", SCALES[i].name, o);
            quiz_make(&q, &a, T_STEPS, i, 0, &rng); CHECK(q.answer == A_CHOICE && !strcmp(q.prompt[0], STEP[i][1]) && !strcmp(q.choice[q.right], STEP[i][0]), "%s", q.prompt[0]);
            quiz_make(&q, &a, T_STEPS, i, 1, &rng); CHECK(q.answer == A_CHOICE && !strcmp(q.prompt[0], STEP[i][0]) && !strcmp(q.choice[q.right], STEP[i][1]), "%s", q.prompt[0]);
            for (j = 0; j < q.choice_n; j++) { int k, real = 0; for (k = 0; k < SCALE_N; k++) real |= !strcmp(q.choice[j], STEP[k][1]); CHECK(real, "a real scale's steps: %s", q.choice[j]); }
        }
        quiz_make(&q, &a, T_STEPS, 4, 2 + 7 + 2, &rng);
        CHECK(q.answer == A_PLAY && q.ordered && q.root == 2 && !strcmp(q.prompt[0], "W H W W W H W") && !strcmp(q.prompt[1], "PLAY THESE STEPS FROM D") && q.mask == 2741, "%s %s", q.prompt[0], q.prompt[1]);
        quiz_heard(&q, o); CHECK(!strcmp(o, "D DORIAN"), "%s", o);
        keys_range(q.midi, q.midi_n, r); CHECK(r[0] == 62 && r[1] == 74, "D to D: %d %d", r[0], r[1]);
        { uint8_t n[2] = {60, 74}; keys_range(n, 2, r); CHECK(r[0] == 60 && r[1] == 74, "a 9th"); keys_range(n, 0, r); CHECK(r[0] == 60 && r[1] == 72, "nothing"); }
        for (i = t = 0; i < 2000; i++) { static const progress_t p0; any(&q, &p0, 1u << T_STEPS, 2, 0, &rng); t += q.answer == A_CHOICE; }
        CHECK(t > 1500 && t < 1800, "most of them about the steps themselves: %d", t);
    }
    { /* the progressions: numerals, chords in a few keys, in reach of the FM-1's keys and close together in every key */
        static const char *const IN_C[] = {"I V vi IV", "I vi IV V", "I IV V", "ii V I", "I vi ii V", "I V vi iii IV I IV V", "I IV vii dim iii vi ii V I", "I I I I IV IV I I V IV I I"},
                          *const IN_A[] = {"i VII VI V", "i VI III VII", "i VII VI VII", "i iv V", "ii dim V i", "i iv VII III VI ii dim V i"};
        CHECK(progressions(key_make(0, 0)) == 8 && progressions(key_make(0, 1)) == 6, "how many progressions");
        for (i = 0; i < 30; i++) for (j = 0; j < progressions(key_make(i % 15 - 7, i >= 15)); j++) {
            mkey_t k = key_make(i % 15 - 7, i >= 15); const progression_t *p = progression(k, j); char all[80] = "", o[16]; int lo = 127, hi = 0, s, n, in, moved = 0;
            uint8_t m[TH_MAX], was[3]; note_t r; sound_t out[PLAY_MAX];
            for (s = 0; s < p->n; s++) {
                int c = progression_chord(k, j, s, &r, m), want = key_chord(k, p->chord[s], 0, &r), place = circle_place(c, r, &in); uint16_t got = 0;
                key_roman(k, p->chord[s], 0, o); strcat(all, s ? " " : ""); strcat(all, o);
                for (n = 0; n < 3; n++) { got |= (uint16_t)(1u << m[n] % 12); lo = m[n] < lo ? m[n] : lo; hi = m[n] > hi ? m[n] : hi; }
                CHECK(c == want && got == shape_mask(&CHORDS[c], r) && m[0] < m[1] && m[1] < m[2], "%s chord %d", p->name, s);
                CHECK(c == 2 ? place == -1 : note_pc((note_t)(circle_key(key_sig(k), place) + 3 * in)) == note_pc(r) && in == (c == 1), "%s: chord %d on the circle", p->name, s);
                for (n = 0; n < 3 && s; n++) moved = abs(m[n] - was[n]) > moved ? abs(m[n] - was[n]) : moved;
                memcpy(was, m, 3);
            }
            CHECK(p->n != 8 || !p->heard[1][0], "%s: one line", p->name);
            CHECK(!strcmp(all, k.minor ? IN_A[j] : IN_C[j]), "%s: %s", p->name, all);
            CHECK(lo >= 53 && hi <= 79 && hi - lo <= 16 && moved <= 7, "%s in key %d: %d to %d, moves %d", p->name, i, lo, hi, moved);
            CHECK(progression_play(k, j, out) == 3 * p->n && out[3 * p->n - 1].at == (p->n - 1) * PG_STEP, "%s: played", p->name);
        }
    }
    printf("%d checks, %d failures\n", checks, fails);
    return fails != 0;
}
