/* SPDX-License-Identifier: MPL-2.0 */
#include "study.h"

const note_t ROOTS[NROOTS] = {0, 7, -5, 2, 9, -3, 4, -1, 6, -6, 1, 8, -4, 3, 10, -2, 5, -7};
const char *const DEGREE[IV_N] = {"1", "b2", "2", "b3", "3", "4", "#4", "b5", "5", "#5", "b6", "6", "bb7", "b7",
                                  "7", "8", "b9", "9", "#9", "11", "#11", "13"};
const char *const INVERSION[5] = {"ROOT POSITION", "1ST INVERSION", "2ND INVERSION", "3RD INVERSION", "4TH INVERSION"};

static void add(char *d, const char *s)
{
    while (*d)
        d++;
    while ((*d++ = *s++))
        ;
}

int root_midi(note_t r) { return 53 + (note_pc(r) + 12 - 5) % 12; }
int voicing(const shape_t *s, note_t root, int inv, uint8_t m[TH_MAX])
{
    int i, hi = 0, lo = 127;
    for (i = 0; i < s->n; i++) {
        m[i] = (uint8_t)(root_midi(root) + INTERVALS[s->iv[i]].semi + (i < inv ? 12 : 0));
        hi = m[i] > hi ? m[i] : hi;
        lo = m[i] < lo ? m[i] : lo;
    }
    for (i = 0; hi > 79 && lo >= 65 && i < s->n; i++)
        m[i] = (uint8_t)(m[i] - 12);
    return s->n;
}
int example(const shape_t *s, note_t root, int inv, int scale, uint8_t m[TH_MAX + 1])
{
    int n = voicing(s, root, scale ? 0 : inv, m), i, j;
    if (scale)
        m[n++] = (uint8_t)(m[0] + 12);
    for (i = 1; i < n; i++)                         /* from the bottom up (an inversion moved its low notes) */
        for (j = i; j && m[j] < m[j - 1]; j--) {
            uint8_t t = m[j];
            m[j] = m[j - 1];
            m[j - 1] = t;
        }
    return n;
}
void scale_steps(const shape_t *s, char out[40])
{
    int i;
    out[0] = 0;
    for (i = 0; i < s->n; i++) {
        int d = (i + 1 < s->n ? INTERVALS[s->iv[i + 1]].semi : 12) - INTERVALS[s->iv[i]].semi;
        add(out, i ? " " : "");
        add(out, d == 1 ? "H" : d == 2 ? "W" : "W+H");
    }
}
void chord_label(const shape_t *s, note_t root, int inv, char out[24])
{
    char b[8];
    note_name(root, out);
    add(out, s->symbol);
    if (inv) {                                      /* over its bass note */
        add(out, "/");
        note_name(shape_note(s, root, inv), b);
        add(out, b);
    }
}

note_t circle_key(int key, int place)
{
    int d = (place - key + 24) % 12;
    return (note_t)(d <= 1 ? key + d : d == 11 ? key - 1 : place <= 6 ? place : place - 12);
}
int circle_wrap(int key) { return key > 7 ? key - 12 : key < -7 ? key + 12 : key; }

note_t plain_note(int midi)
{
    static const int8_t PLAIN[12] = {0, 7, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5};
    return PLAIN[midi % 12];
}
static int between(int d)
{
    static const uint8_t BY[13] = {IV_P8, IV_m2, IV_M2, IV_m3, IV_M3, IV_P4, IV_d5, IV_P5, IV_m6, IV_M6, IV_m7, IV_M7, IV_P8};
    return BY[d <= 12 ? d : d % 12];
}
const char *interval_between(int d)
{
    int k = between(d);
    return k == IV_d5 ? "TRITONE" : INTERVALS[k].name;
}
void interval_spell(int low, int high, note_t out[2])
{
    int k = between(high - low), tritone = k == IV_d5, f, best = 999;
    for (k = tritone ? IV_A4 : k;; k = IV_d5) {     /* a tritone is either */
        for (f = -7; f <= 10; f++) {                /* the fewest flats and sharps */
            note_t a = (note_t)f, b = (note_t)(f + INTERVALS[k].fifths);
            int x = note_acc(a), y = note_acc(b), cost = ((x < 0 ? -x : x) + (y < 0 ? -y : y)) * 16 + (f < 0 ? -f : f);
            if (note_pc(a) == low % 12 && cost < best)
                best = cost, out[0] = a, out[1] = b;
        }
        if (!tritone || k == IV_d5)
            return;
    }
}

int play_line(const uint8_t *m, int n, int step, int together, sound_t out[PLAY_MAX])
{
    int i, k = 0;
    for (i = 0; i < n; i++, k++)
        out[k].note = m[i], out[k].at = (uint16_t)(i * step), out[k].len = (uint16_t)(step - 20);
    for (i = 0; i < n && together; i++, k++)
        out[k].note = m[i], out[k].at = (uint16_t)(n * step + 120), out[k].len = 1300;
    return k;
}
int play_shape(const shape_t *s, note_t root, int inv, int scale, sound_t out[PLAY_MAX])
{
    uint8_t m[TH_MAX + 1];
    int n = example(s, root, inv, scale, m);
    return play_line(m, n, scale ? 260 : 190, !scale, out);
}

mkey_t key_fifth(mkey_t k, int e) { return key_make(circle_wrap(key_sig(k) + e), k.minor); }
mkey_t key_up(mkey_t k, int e)
{
    int i = 0;
    while (i < NROOTS - 1 && ROOTS[i] != k.tonic)
        i++;
    for (; e; e -= e > 0 ? 1 : -1)
        do {
            i = (i + (e > 0 ? 1 : NROOTS - 1)) % NROOTS;
            k.tonic = ROOTS[i];
        } while (!key_ok(k));
    return k;
}
void key_about(mkey_t k, char out[24])
{
    int sig = key_sig(k), n = sig < 0 ? -sig : sig;
    char d[2] = {(char)('0' + n), 0};
    out[0] = 0;
    if (n)
        add(out, d);
    add(out, !n ? "NO SHARPS OR FLATS" : sig == 1 ? " SHARP" : sig == -1 ? " FLAT" : sig > 0 ? " SHARPS" : " FLATS");
}

void notes_name(const uint8_t *m, int n, heard_t *h)
{
    reading_t r[3];
    char b[24];
    int i, got = identify(m, n, r, 3);
    h->chord = -1;
    h->inversion = 0;
    h->root = 0;
    h->title[0] = h->name[0] = h->line[0] = 0;
    if (got) {
        h->chord = (int8_t)r[0].chord;
        h->inversion = (int8_t)r[0].inversion;
        h->root = r[0].root;
        chord_label(&CHORDS[r[0].chord], r[0].root, r[0].inversion, h->title);
        add(h->name, CHORDS[r[0].chord].name);
        for (i = 1; i < got; i++) {                 /* the same notes under another name */
            chord_label(&CHORDS[r[i].chord], r[i].root, 0, b);
            add(h->line, i == 1 ? "ALSO " : ", ");
            add(h->line, b);
        }
        return;
    }
    for (i = 0; i < n; i++) {
        note_t two[2] = {0, 0};
        if (n == 2)
            interval_spell(m[0], m[1], two);
        note_name(n == 2 ? two[i] : plain_note(m[i]), b);
        add(h->title, i ? " " : "");
        add(h->title, b);
    }
    add(h->name, !n ? "" : n == 1 ? "ONE NOTE" : n == 2 ? interval_between(m[1] - m[0]) : "NO CHORD I KNOW");
    if (n == 2 && m[1] - m[0] > 12)
        add(h->line, "PLUS AN OCTAVE OR MORE");
}
void keys_range(const uint8_t *m, int n, uint8_t r[2])
{
    int i;
    r[0] = n ? 127 : 60;
    r[1] = n ? 0 : 72;
    for (i = 0; i < n; i++) {
        r[0] = m[i] < r[0] ? m[i] : r[0];
        r[1] = m[i] > r[1] ? m[i] : r[1];
    }
    r[1] = (uint8_t)(r[1] < r[0] + 12 ? r[0] + 12 : r[1]);
}
