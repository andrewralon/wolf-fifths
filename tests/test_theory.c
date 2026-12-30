/* SPDX-License-Identifier: MPL-2.0 */
/* Expected values are written out by hand from standard theory, not computed by the code under test. */
#include <stdio.h>
#include <string.h>
#include "../src/core/theory.h"
#include "../src/core/quiz.h"
#include "../src/core/study.h"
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
        for (i = 0; i < 4000; i++) for (lv = 2; lv <= 3; lv++) {
            quiz_next(&q, &p, 1u << T_DIATONIC, lv, 0, &rng);
            if (q.item == 6) { int ok = !strncmp(q.prompt[0], lv == 3 ? "vii7b5 IN " : "vii dim IN ", lv == 3 ? 10 : 11); CHECK(ok, "%s", q.prompt[0]); lv == 3 ? seventh++ : triad++; }
            else CHECK(!strstr(q.prompt[0], "dim") && !strstr(q.prompt[0], "b5") && !strstr(q.prompt[0], "77"), "%s", q.prompt[0]);
            for (t = 0; t < 2; t++) {
                quiz_next(&q, &p, 1u << T_INTERVAL, lv, t, &rng);
                if (q.answer == A_PLAY || q.item != 7) continue;
                CHECK(!strcmp(q.choice[q.right], t ? "TRITONE" : "DIMINISHED 5TH"), "%s", q.choice[q.right]); t ? heard++ : seen_it++;
            }
        }
        CHECK(triad && seventh && heard && seen_it, "each was asked");
        item_name(T_DIATONIC, 6, o); CHECK(!strcmp(o, "vii dim CHORD"), "%s", o);
        item_name(T_DIATONIC, 4, o); CHECK(!strcmp(o, "V CHORD"), "%s", o);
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
    id("C", 0, 3, 60, 64, 67, 0); id("C", 1, 3, 64, 67, 72, 0); id("C", 2, 3, 55, 60, 64, 0); id("Eb", 0, 3, 63, 67, 70, 0);
    id("G7", 0, 4, 55, 59, 62, 65); id("G7", 3, 4, 53, 55, 59, 62); id("Am7", 0, 4, 57, 60, 64, 67); id("C6", 0, 4, 60, 64, 67, 69);
    id("Bdim7", 0, 4, 59, 62, 65, 68); id("Dsus4", 0, 3, 62, 67, 69, 0);
    { uint8_t m[2] = {60, 61}; reading_t r[2]; CHECK(identify(m, 2, r, 2) == 0 && identify(m, 0, r, 2) == 0, "no chord"); }

    { /* every question generated must be well formed and answerable */
        progress_t p; question_t q; uint32_t rng = 1; long made = 0; int seen[T_N][ITEMS_MAX] = {{0}};
        progress_reset(&p); CHECK(progress_valid(&p), "fresh progress");
        for (lv = 1; lv <= 3; lv++) for (int ear = 0; ear < 2; ear++) for (i = 0; i < 60000; i++) {
            int bad = 0;
            if (!quiz_next(&q, &p, (1u << T_N) - 1, lv, ear, &rng)) { CHECK(0, "no question"); break; }
            made++; seen[q.topic][q.item]++;
            bad |= !q.prompt[0][0] || strlen(q.prompt[0]) > 26 || strlen(q.prompt[1]) > 26;
            bad |= !q.midi_n;
            for (j = 0; j < q.midi_n; j++) bad |= q.midi[j] < 53 || q.midi[j] > 79;  /* the FM-1's own keys: F3..G5 */
            if (q.answer == A_PLAY) {
                answer_t a = {0}; int r = ANS_MORE;
                bad |= !q.mask || ear || !q.want_n;
                { uint16_t w = 0; for (j = 0; j < q.want_n; j++) { w |= (uint16_t)(1u << note_pc(q.want[j])); bad |= note_acc(q.want[j]) > 1 || note_acc(q.want[j]) < -2; } bad |= w != q.mask; }
                if (q.ordered) for (j = 0; j < q.seq_n; j++) r = answer_note(&a, &q, 60 + q.seq[j]);
                else for (j = 0; j < 12; j++) if (q.mask >> j & 1) r = answer_note(&a, &q, 60 + j);
                bad |= r != ANS_DONE || a.wrong;
            } else {
                bad |= q.right > 3;
                for (j = 0; j < 4; j++) { bad |= !q.choice[j][0]; for (t = 0; t < j; t++) bad |= !strcmp(q.choice[j], q.choice[t]); }
            }
            if (bad) { CHECK(0, "bad question lv%d ear%d topic%d item%d [%s|%s]", lv, ear, q.topic, q.item, q.prompt[0], q.prompt[1]); if (fails > 12) return 1; }
        }
        checks += (int)made;
        for (t = 0; t < T_N; t++) for (i = 0; i < topic_items(t, 3); i++) CHECK(seen[t][topic_item(t, 3, i)], "never asked: topic %d item %d", t, i);
        CHECK(!quiz_next(&q, &p, 1u << T_KEYSIG, 1, 1, &rng), "ear quiz with nothing to hear");
        /* review: known items fade, a missed one returns */
        { int c = 0, k = 0; for (i = 0; i < topic_items(T_CHORD, 3); i++) p.box[T_CHORD][i] = 4; p.box[T_CHORD][6] = 0;
          for (i = 0; i < 4000; i++) { quiz_next(&q, &p, 1u << T_CHORD, 3, 0, &rng); c += q.item == 6; k += q.item == 7; }
          CHECK(c > 10 * k, "missed %d known %d", c, k); }
        q.topic = T_CHORD; q.item = 0; progress_reset(&p);
        quiz_score(&q, &p, 1); quiz_score(&q, &p, 1); CHECK(p.box[T_CHORD][0] == 2 && p.streak == 2 && p.best == 2, "right twice");
        quiz_score(&q, &p, 0); CHECK(p.box[T_CHORD][0] == 0 && p.streak == 0 && p.best == 2 && p.seen[T_CHORD] == 3 && p.hit[T_CHORD] == 2, "missed");
        { int tt, it; CHECK(weakest(&p, 0, &tt, &it) && tt == T_CHORD && it == 0 && !weakest(&p, 1, &tt, &it), "weakest"); }
        p.box[0][0] = 9; CHECK(!progress_valid(&p), "corrupt progress");
        { answer_t a = {0}; question_t w; memset(&w, 0, sizeof w); w.mask = 1u << 0 | 1u << 4 | 1u << 7;
          CHECK(answer_note(&a, &w, 60) == ANS_MORE && answer_note(&a, &w, 61) == ANS_WRONG && answer_note(&a, &w, 64) == ANS_MORE && answer_note(&a, &w, 79) == ANS_DONE && a.wrong == 1, "played answer"); }
    }
    printf("%d checks, %d failures\n", checks, fails);
    return fails != 0;
}
