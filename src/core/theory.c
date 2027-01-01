/* SPDX-License-Identifier: MPL-2.0 */
#include "theory.h"

static int mod(int a, int m) { a %= m; return a < 0 ? a + m : a; }

int note_pc(note_t n) { return mod(n * 7, 12); }
int note_letter(note_t n) { return mod(n * 4, 7); }
/* F C G D A E B are -1..5: each seven further on is one more sharp */
int note_acc(note_t n) { return (n + 1 - mod(n + 1, 7)) / 7; }

void note_name(note_t n, char *o)
{
    int a = note_acc(n);
    *o++ = "CDEFGAB"[note_letter(n)];
    for (; a >= 2; a -= 2)
        *o++ = 'x';
    if (a == 1)
        *o++ = '#';
    for (; a < 0; a++)
        *o++ = 'b';
    *o = 0;
}

const interval_t INTERVALS[IV_N] = {
    {0, 0, "P1", "UNISON"},          {1, -5, "m2", "MINOR 2ND"},      {2, 2, "M2", "MAJOR 2ND"},
    {3, -3, "m3", "MINOR 3RD"},      {4, 4, "M3", "MAJOR 3RD"},       {5, -1, "P4", "PERFECT 4TH"},
    {6, 6, "A4", "AUGMENTED 4TH"},   {6, -6, "d5", "DIMINISHED 5TH"}, {7, 1, "P5", "PERFECT 5TH"},
    {8, 8, "A5", "AUGMENTED 5TH"},   {8, -4, "m6", "MINOR 6TH"},      {9, 3, "M6", "MAJOR 6TH"},
    {9, -9, "d7", "DIMINISHED 7TH"}, {10, -2, "m7", "MINOR 7TH"},     {11, 5, "M7", "MAJOR 7TH"},
    {12, 0, "P8", "OCTAVE"},         {13, -5, "b9", "MINOR 9TH"},     {14, 2, "9", "MAJOR 9TH"},
    {15, 9, "#9", "AUGMENTED 9TH"},  {17, -1, "11", "PERFECT 11TH"},  {18, 6, "#11", "AUGMENTED 11TH"},
    {21, 3, "13", "MAJOR 13TH"},
};

const shape_t CHORDS[] = {
    {"MAJOR", "", 3, 1, {IV_P1, IV_M3, IV_P5}},
    {"MINOR", "m", 3, 1, {IV_P1, IV_m3, IV_P5}},
    {"DIMINISHED", "dim", 3, 2, {IV_P1, IV_m3, IV_d5}},
    {"AUGMENTED", "aug", 3, 2, {IV_P1, IV_M3, IV_A5}},
    {"SUSPENDED 2ND", "sus2", 3, 2, {IV_P1, IV_M2, IV_P5}},
    {"SUSPENDED 4TH", "sus4", 3, 2, {IV_P1, IV_P4, IV_P5}},
    {"DOMINANT 7", "7", 4, 2, {IV_P1, IV_M3, IV_P5, IV_m7}},
    {"MAJOR 7", "maj7", 4, 2, {IV_P1, IV_M3, IV_P5, IV_M7}},
    {"MINOR 7", "m7", 4, 2, {IV_P1, IV_m3, IV_P5, IV_m7}},
    {"HALF DIMINISHED 7", "m7b5", 4, 3, {IV_P1, IV_m3, IV_d5, IV_m7}},
    {"DIMINISHED 7", "dim7", 4, 3, {IV_P1, IV_m3, IV_d5, IV_d7}},
    {"MINOR MAJOR 7", "m(maj7)", 4, 3, {IV_P1, IV_m3, IV_P5, IV_M7}},
    {"MAJOR 6", "6", 4, 3, {IV_P1, IV_M3, IV_P5, IV_M6}},
    {"MINOR 6", "m6", 4, 3, {IV_P1, IV_m3, IV_P5, IV_M6}},
    {"ADDED 9", "add9", 4, 3, {IV_P1, IV_M3, IV_P5, IV_M9}},
    {"DOMINANT 9", "9", 5, 3, {IV_P1, IV_M3, IV_P5, IV_m7, IV_M9}},
    {"MAJOR 9", "maj9", 5, 3, {IV_P1, IV_M3, IV_P5, IV_M7, IV_M9}},
    {"MINOR 9", "m9", 5, 3, {IV_P1, IV_m3, IV_P5, IV_m7, IV_M9}},
};
const int CHORD_N = (int)(sizeof CHORDS / sizeof CHORDS[0]);

const shape_t SCALES[] = {
    {"MAJOR (IONIAN)", "", 7, 1, {IV_P1, IV_M2, IV_M3, IV_P4, IV_P5, IV_M6, IV_M7}},
    {"MINOR (AEOLIAN)", "", 7, 1, {IV_P1, IV_M2, IV_m3, IV_P4, IV_P5, IV_m6, IV_m7}},
    {"MAJOR PENTATONIC", "", 5, 1, {IV_P1, IV_M2, IV_M3, IV_P5, IV_M6}},
    {"MINOR PENTATONIC", "", 5, 1, {IV_P1, IV_m3, IV_P4, IV_P5, IV_m7}},
    {"DORIAN", "", 7, 2, {IV_P1, IV_M2, IV_m3, IV_P4, IV_P5, IV_M6, IV_m7}},
    {"MIXOLYDIAN", "", 7, 2, {IV_P1, IV_M2, IV_M3, IV_P4, IV_P5, IV_M6, IV_m7}},
    {"HARMONIC MINOR", "", 7, 2, {IV_P1, IV_M2, IV_m3, IV_P4, IV_P5, IV_m6, IV_M7}},
    {"BLUES", "", 6, 2, {IV_P1, IV_m3, IV_P4, IV_d5, IV_P5, IV_m7}},
    {"PHRYGIAN", "", 7, 3, {IV_P1, IV_m2, IV_m3, IV_P4, IV_P5, IV_m6, IV_m7}},
    {"LYDIAN", "", 7, 3, {IV_P1, IV_M2, IV_M3, IV_A4, IV_P5, IV_M6, IV_M7}},
    {"LOCRIAN", "", 7, 3, {IV_P1, IV_m2, IV_m3, IV_P4, IV_d5, IV_m6, IV_m7}},
    {"MELODIC MINOR", "", 7, 3, {IV_P1, IV_M2, IV_m3, IV_P4, IV_P5, IV_M6, IV_M7}},
    {"WHOLE TONE", "", 6, 3, {IV_P1, IV_M2, IV_M3, IV_A4, IV_A5, IV_m7}},
    {"DIMINISHED (W-H)", "", 8, 3, {IV_P1, IV_M2, IV_m3, IV_P4, IV_d5, IV_m6, IV_M6, IV_M7}},
};
const int SCALE_N = (int)(sizeof SCALES / sizeof SCALES[0]);

static int same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
int chord_find(const char *s)
{
    int i;
    for (i = 0; i < CHORD_N; i++)
        if (same(CHORDS[i].symbol, s))
            return i;
    return -1;
}
int scale_find(const char *s)
{
    int i;
    for (i = 0; i < SCALE_N; i++)
        if (same(SCALES[i].name, s))
            return i;
    return -1;
}

note_t shape_note(const shape_t *s, note_t root, int i) { return (note_t)(root + INTERVALS[s->iv[i]].fifths); }

uint16_t shape_mask(const shape_t *s, note_t root)
{
    uint16_t m = 0;
    int i;
    for (i = 0; i < s->n; i++)
        m |= (uint16_t)(1u << note_pc(shape_note(s, root, i)));
    return m;
}

int shape_max_acc(const shape_t *s, note_t root)
{
    int i, most = 0;
    for (i = 0; i < s->n; i++) {
        int a = note_acc(shape_note(s, root, i));
        a = a < 0 ? -a : a;
        most = a > most ? a : most;
    }
    return most;
}

/* ---- keys ---- */
const char *const ROMAN[7] = {"I", "ii", "iii", "IV", "V", "vi", "vii"};
static const int8_t MAJOR_FIFTHS[7] = {0, 2, 4, -1, 1, 3, 5};

note_t key_relative_minor(int f) { return (note_t)(f + 3); }

int key_sig_note(int f, int i, note_t *out)
{
    if (i < 0 || i >= (f < 0 ? -f : f))
        return 0;
    *out = (note_t)(f > 0 ? 6 + i : -2 - i);     /* F# C# G# ... ; Bb Eb Ab ... */
    return 1;
}
note_t key_degree(int f, int deg) { return (note_t)(f + MAJOR_FIFTHS[mod(deg, 7)]); }

int key_triad(int f, int deg, note_t *root)
{
    static const uint8_t Q[7] = {0, 1, 1, 0, 0, 1, 2};
    *root = key_degree(f, deg);
    return Q[mod(deg, 7)];
}
int key_seventh(int f, int deg, note_t *root)
{
    static const uint8_t Q[7] = {7, 8, 8, 7, 6, 8, 9};
    *root = key_degree(f, deg);
    return Q[mod(deg, 7)];
}

/* ---- keys with a mode ---- */
int key_sig(mkey_t k) { return k.minor ? k.tonic - 3 : k.tonic; }
int key_ok(mkey_t k) { int f = key_sig(k); return k.minor < 2 && f >= -7 && f <= 7; }
mkey_t key_make(int sig, int minor)
{
    mkey_t k;
    k.minor = (uint8_t)(minor != 0);
    k.tonic = (int8_t)(sig + 3 * k.minor);
    return k;
}
mkey_t key_near(mkey_t k)
{
    int f = key_sig(k);
    k.tonic = (int8_t)(k.tonic + (f > 7 ? -12 : f < -7 ? 12 : 0));
    return k;
}
mkey_t key_relative(mkey_t k) { return key_make(key_sig(k), !k.minor); }
mkey_t key_parallel(mkey_t k) { k.minor = !k.minor; return key_near(k); }
static char *join(char *d, const char *s)
{
    while (*d)
        d++;
    while ((*d = *s++))
        d++;
    return d;
}
void key_short(mkey_t k, char *o)
{
    note_name(k.tonic, o);
    join(o, k.minor ? "m" : "");
}
void key_name(mkey_t k, char *o)
{
    note_name(k.tonic, o);
    join(o, k.minor ? " MINOR" : " MAJOR");
}
static const struct { const char *roman; int8_t fifths; uint8_t triad, seventh; } KEY_CHORD[2][KEY_CHORDS] = {
    {{"I", 0, 0, 7}, {"ii", 2, 1, 8}, {"iii", 4, 1, 8}, {"IV", -1, 0, 7}, {"V", 1, 0, 6}, {"vi", 3, 1, 8}, {"vii", 5, 2, 9}},
    {{"i", 0, 1, 8}, {"ii", 2, 2, 9}, {"III", -3, 0, 7}, {"iv", -1, 1, 8}, {"v", 1, 1, 8}, {"V", 1, 0, 6}, {"VI", -4, 0, 7},
     {"VII", -2, 0, 6}, {"vii", 5, 2, 10}},
};
int key_chords(mkey_t k) { return k.minor ? 9 : 7; }
int key_chord(mkey_t k, int i, int seventh, note_t *root)
{
    *root = (note_t)(k.tonic + KEY_CHORD[k.minor][i].fifths);
    return seventh ? KEY_CHORD[k.minor][i].seventh : KEY_CHORD[k.minor][i].triad;
}
void key_roman(mkey_t k, int i, int seventh, char *o)
{
    int c = seventh ? KEY_CHORD[k.minor][i].seventh : KEY_CHORD[k.minor][i].triad;
    *o = 0;
    join(o, KEY_CHORD[k.minor][i].roman);
    join(o, c == 2 ? " dim" : c == 7 ? "maj7" : c == 9 ? "7b5" : c == 10 ? " dim7" : seventh ? "7" : "");
}

/* ---- naming held notes ---- */
int identify(const uint8_t *midi, int n, reading_t *out, int max)
{
    uint16_t mask = 0;
    int i, c, step, bass = 128, got = 0;
    for (i = 0; i < n; i++) {
        mask |= (uint16_t)(1u << (midi[i] % 12));
        bass = midi[i] < bass ? midi[i] : bass;
    }
    if (!mask)
        return 0;
    /* roots from the bass up, so root position reads first and symmetrical chords take the bass as root */
    for (step = 0; step < 12; step++) {
        int pc = (bass + step) % 12;
        if (!(mask >> pc & 1u))
            continue;
        for (c = 0; c < CHORD_N && got < max; c++) {
            int f, best = 0, best_cost = 99, k, inv = 0;
            for (f = -7; f <= 10; f++) {         /* the plainest spelling of this root */
                int cost;
                if (note_pc((note_t)f) != pc)
                    continue;
                cost = shape_max_acc(&CHORDS[c], (note_t)f) * 16 + (f < 0 ? -f : f);
                if (cost < best_cost)
                    best_cost = cost, best = f;
            }
            if (shape_mask(&CHORDS[c], (note_t)best) != mask)
                continue;
            for (k = 0; k < CHORDS[c].n; k++)
                if (note_pc(shape_note(&CHORDS[c], (note_t)best, k)) == bass % 12)
                    inv = k;
            out[got].root = (note_t)best;
            out[got].chord = (uint8_t)c;
            out[got++].inversion = (uint8_t)inv;
        }
    }
    return got;
}
