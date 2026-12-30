/* SPDX-License-Identifier: MPL-2.0 */
#include "quiz.h"
#include "study.h"

static uint32_t rnd(uint32_t *s, uint32_t n)     /* xorshift32; 0..n-1 */
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x % n;
}

static char *cat(char *d, const char *end, const char *s)
{
    while (*d)
        d++;
    while (*s && d < end)
        *d++ = *s++;
    *d = 0;
    return d;
}
#define PUT(buf, s) cat((buf), (buf) + sizeof(buf) - 1, (s))

/* ---- what each topic practises ---- */
static const uint8_t IV_ITEMS[] = {IV_m3, IV_M3, IV_P4, IV_P5, IV_P8, IV_m2, IV_M2, IV_d5, IV_m6, IV_M6, IV_m7, IV_M7};
#define IV_ITEM_N ((int)sizeof IV_ITEMS)

static int item_n(int t)
{
    switch (t) {
    case T_INTERVAL: return IV_ITEM_N;
    case T_CHORD: return CHORD_N;
    case T_SCALE: return SCALE_N;
    case T_DIATONIC: return 7;
    default: return 15;                          /* keys, 0 = Cb .. 7 = C .. 14 = C# */
    }
}
static int item_level(int t, int i)
{
    int f;
    switch (t) {
    case T_INTERVAL: return i < 5 ? 1 : 2;
    case T_CHORD: return CHORDS[i].level;
    case T_SCALE: return SCALES[i].level;
    case T_DIATONIC: return 1;
    default:
        f = i < 7 ? 7 - i : i - 7;
        return f <= 2 ? 1 : f <= 4 ? 2 : 3;
    }
}
int topic_item(int t, int level, int k)
{
    int i;
    for (i = 0; i < item_n(t); i++)
        if (item_level(t, i) <= level && k-- == 0)
            return i;
    return -1;
}
int topic_items(int t, int level)
{
    int i, n = 0;
    for (i = 0; i < item_n(t); i++)
        n += item_level(t, i) <= level;
    return n;
}

/* ---- progress ---- */
void progress_reset(progress_t *p)
{
    uint8_t *b = (uint8_t *)p;
    uint32_t i;
    for (i = 0; i < sizeof *p; i++)
        b[i] = 0;
    p->version = QUIZ_VERSION;
}
int progress_valid(const progress_t *p)
{
    int t, i;
    if (p->version != QUIZ_VERSION || p->streak > p->best)
        return 0;
    for (t = 0; t < T_N; t++) {
        if (p->hit[t] > p->seen[t])
            return 0;
        for (i = 0; i < ITEMS_MAX; i++)
            if (p->box[t][i] > 4)
                return 0;
    }
    return 1;
}

/* ---- making a question ---- */
static note_t pick_root(const shape_t *s, int level, uint32_t *rng)
{
    /* level 1: white-key roots; 2: up to four flats or sharps; 3: any of the 15. Never a double accidental if the
     * shape has a plainer root (a diminished 7th often has none on the flat side) */
    int lo = level == 1 ? -1 : level == 2 ? -4 : -7, hi = level == 1 ? 5 : level == 2 ? 6 : 7;
    int tries;
    note_t r = 0;
    for (tries = 0; tries < 32; tries++) {
        r = (note_t)(lo + (int)rnd(rng, (uint32_t)(hi - lo + 1)));
        if (!s || shape_max_acc(s, r) < 2)
            return r;
    }
    return 2;                                    /* D: every shape here stays within single accidentals on it */
}

static void sound_shape(question_t *q, const shape_t *s)
{
    int i, b = root_midi(q->root);
    q->midi_n = s->n;
    for (i = 0; i < s->n; i++)
        q->midi[i] = (uint8_t)(b + INTERVALS[s->iv[i]].semi);
}

static void note_list(char *d, const char *end, const shape_t *s, note_t root)
{
    int i;
    char t[8];
    for (i = 0; i < s->n; i++) {
        if (i)
            cat(d, end, " ");
        note_name(shape_note(s, root, i), t);
        cat(d, end, t);
    }
}

/* four choices, the right one among them, no two reading the same */
static void add_choices(question_t *q, void (*name)(int, char *, const char *), int right, int n, int level, uint32_t *rng)
{
    int i, j, tries;
    q->answer = A_CHOICE;
    q->right = (uint8_t)rnd(rng, 4);
    q->choice[q->right][0] = 0;
    name(right, q->choice[q->right], q->choice[q->right] + sizeof q->choice[0] - 1);
    for (i = 0; i < 4; i++) {
        if (i == q->right)
            continue;
        for (tries = 0;; tries++) {
            int c = (int)rnd(rng, (uint32_t)n), dup = 0;
            /* first from what the level knows; if that has too few, from everything */
            if (tries < 40 && item_level(q->topic, c) > level)
                continue;
            q->choice[i][0] = 0;
            name(c, q->choice[i], q->choice[i] + sizeof q->choice[0] - 1);
            for (j = 0; j < 4; j++) {
                const char *a = q->choice[i], *b = q->choice[j];
                if (j == i || (j > i && j != q->right))
                    continue;
                while (*a && *a == *b)
                    a++, b++;
                dup |= *a == *b;
            }
            if (!dup)
                break;
        }
    }
}
static void nm_interval(int i, char *d, const char *e) { cat(d, e, INTERVALS[IV_ITEMS[i]].name); }
static void nm_heard(int i, char *d, const char *e)     /* by ear it could as well be an augmented 4th */
{
    cat(d, e, IV_ITEMS[i] == IV_d5 ? "TRITONE" : INTERVALS[IV_ITEMS[i]].name);
}
static void nm_chord(int i, char *d, const char *e) { cat(d, e, CHORDS[i].name); }
static void nm_scale(int i, char *d, const char *e) { cat(d, e, SCALES[i].name); }
static void nm_key(int i, char *d, const char *e)
{
    char t[8];
    note_name((note_t)(i - 7), t);
    cat(d, e, t);
    cat(d, e, " MAJOR");
}
static void nm_minor(int i, char *d, const char *e)
{
    char t[8];
    note_name(key_relative_minor(i - 7), t);
    cat(d, e, t);
    cat(d, e, " MINOR");
}

static int pick_item(int t, const progress_t *p, int level, uint32_t *rng)
{
    /* each item's weight halves with its box: 16 for a missed or new one, 1 for a known one */
    uint32_t total = 0, r;
    int n = topic_items(t, level), k;
    for (k = 0; k < n; k++)
        total += 16u >> p->box[t][topic_item(t, level, k)];
    r = rnd(rng, total);
    for (k = 0; k < n; k++) {
        int i = topic_item(t, level, k);
        uint32_t w = 16u >> p->box[t][i];
        if (r < w)
            return i;
        r -= w;
    }
    return topic_item(t, level, 0);
}

int quiz_next(question_t *q, const progress_t *p, uint32_t topics, int level, int ear, uint32_t *rng)
{
    int t, k, n = 0, f, i;
    char nm[8];
    note_t x;
    uint8_t *b = (uint8_t *)q;
    if (ear)
        topics &= 1u << T_INTERVAL | 1u << T_CHORD | 1u << T_SCALE;
    for (t = 0; t < T_N; t++)
        n += topics >> t & 1u;
    if (!n)
        return 0;
    for (i = 0; i < (int)sizeof *q; i++)
        b[i] = 0;
    k = (int)rnd(rng, (uint32_t)n);
    for (t = 0; !(topics >> t & 1u) || k--; t++)
        ;
    q->topic = (uint8_t)t;
    q->item = (uint8_t)pick_item(t, p, level, rng);
    q->form = ear ? Q_EAR : rnd(rng, 2) ? Q_BUILD : Q_NAME;

    if (t == T_INTERVAL) {
        const interval_t *iv = &INTERVALS[IV_ITEMS[q->item]];
        do
            q->root = pick_root(0, level, rng);
        while (note_acc((note_t)(q->root + iv->fifths)) > 1 || note_acc((note_t)(q->root + iv->fifths)) < -1);
        q->midi_n = 2;
        q->midi[0] = (uint8_t)root_midi(q->root);
        q->midi[1] = (uint8_t)(q->midi[0] + iv->semi);
        note_name(q->root, nm);
        if (q->form == Q_BUILD) {
            PUT(q->prompt[0], iv->name);
            PUT(q->prompt[1], "ABOVE ");
            PUT(q->prompt[1], nm);
            q->mask = (uint16_t)(1u << note_pc((note_t)(q->root + iv->fifths)));
        } else {
            PUT(q->prompt[0], "WHICH INTERVAL?");
            if (!ear) {
                PUT(q->prompt[1], nm);
                PUT(q->prompt[1], " UP TO ");
                note_name((note_t)(q->root + iv->fifths), nm);
                PUT(q->prompt[1], nm);
            }
            add_choices(q, ear ? nm_heard : nm_interval, q->item, IV_ITEM_N, level, rng);
        }
    } else if (t == T_CHORD || t == T_SCALE) {
        const shape_t *s = t == T_CHORD ? &CHORDS[q->item] : &SCALES[q->item];
        q->root = pick_root(s, level, rng);
        sound_shape(q, s);
        note_name(q->root, nm);
        if (q->form == Q_BUILD) {
            PUT(q->prompt[0], nm);
            PUT(q->prompt[0], t == T_CHORD ? "" : " ");
            PUT(q->prompt[0], t == T_CHORD ? s->symbol : s->name);
            PUT(q->prompt[1], t == T_CHORD ? s->name : "PLAY IT IN ORDER");
            q->mask = shape_mask(s, q->root);
            if (t == T_SCALE) {                  /* in order, and home to the octave */
                q->ordered = 1;
                q->seq_n = (uint8_t)(s->n + 1);
                for (i = 0; i < s->n; i++)
                    q->seq[i] = (uint8_t)note_pc(shape_note(s, q->root, i));
                q->seq[s->n] = q->seq[0];
            }
        } else {
            PUT(q->prompt[0], t == T_CHORD ? "WHICH CHORD?" : "WHICH SCALE?");
            if (!ear)
                note_list(q->prompt[1], q->prompt[1] + sizeof q->prompt[1] - 1, s, q->root);
            add_choices(q, t == T_CHORD ? nm_chord : nm_scale, q->item, item_n(t), level, rng);
        }
        if (t == T_SCALE)                        /* it sounds with its octave */
            q->midi[q->midi_n++] = (uint8_t)(q->midi[0] + 12);
    } else if (t == T_KEYSIG) {
        f = q->item - 7;
        q->root = (note_t)f;
        sound_shape(q, &CHORDS[0]);
        if (q->form == Q_BUILD && f) {
            note_name(q->root, nm);
            PUT(q->prompt[0], nm);
            PUT(q->prompt[0], " MAJOR");
            PUT(q->prompt[1], f > 0 ? "PLAY ITS SHARPS" : "PLAY ITS FLATS");
            for (i = 0; key_sig_note(f, i, &x); i++)
                q->mask |= (uint16_t)(1u << note_pc(x));
        } else {
            q->form = Q_NAME;
            if (f) {
                char d[2] = {(char)('0' + (f < 0 ? -f : f)), 0};
                PUT(q->prompt[0], d);
                PUT(q->prompt[0], f > 0 ? " SHARP" : " FLAT");
                PUT(q->prompt[0], f == 1 || f == -1 ? "" : "S");
            } else {
                PUT(q->prompt[0], "NO SHARPS OR FLATS");
            }
            PUT(q->prompt[1], "WHICH MAJOR KEY?");
            add_choices(q, nm_key, q->item, 15, level, rng);
        }
    } else if (t == T_CIRCLE) {
        f = q->item - 7;
        q->root = (note_t)f;
        sound_shape(q, &CHORDS[0]);
        note_name(q->root, nm);
        if (q->form == Q_BUILD) {                /* a fifth up or down the circle, on the keys */
            int up = f == 7 ? 0 : f == -7 ? 1 : (int)rnd(rng, 2);
            PUT(q->prompt[0], up ? "A 5TH ABOVE " : "A 5TH BELOW ");
            PUT(q->prompt[0], nm);
            PUT(q->prompt[1], "PLAY THE NEXT KEY'S ROOT");
            q->mask = (uint16_t)(1u << note_pc((note_t)(f + (up ? 1 : -1))));
        } else {
            PUT(q->prompt[0], nm);
            PUT(q->prompt[0], " MAJOR");
            PUT(q->prompt[1], "ITS RELATIVE MINOR?");
            add_choices(q, nm_minor, q->item, 15, level, rng);
        }
    } else {                                     /* T_DIATONIC: the chord on a degree of a key */
        int c, tonic = (level == 1 ? -2 : level == 2 ? -4 : -6);
        tonic += (int)rnd(rng, (uint32_t)(1 - 2 * tonic));
        q->form = Q_BUILD;
        q->sub = (uint8_t)(tonic + 7);
        c = level < 3 ? key_triad(tonic, q->item, &q->root) : key_seventh(tonic, q->item, &q->root);
        sound_shape(q, &CHORDS[c]);
        note_name((note_t)tonic, nm);
        PUT(q->prompt[0], ROMAN[q->item]);
        PUT(q->prompt[0], roman_dim(q->item, level == 3));
        if (level == 3 && q->item != 6)
            PUT(q->prompt[0], "7");
        PUT(q->prompt[0], " IN ");
        PUT(q->prompt[0], nm);
        PUT(q->prompt[0], " MAJOR");
        PUT(q->prompt[1], "PLAY THE CHORD");
        q->mask = shape_mask(&CHORDS[c], q->root);
    }
    if (q->form == Q_BUILD) {                    /* the notes wanted, spelled, for the screen */
        const shape_t *s = t == T_SCALE ? &SCALES[q->item] : &CHORDS[t == T_CHORD ? q->item : 0];
        if (t == T_INTERVAL) {
            q->want[q->want_n++] = (note_t)(q->root + INTERVALS[IV_ITEMS[q->item]].fifths);
        } else if (t == T_KEYSIG) {
            while (key_sig_note(q->item - 7, q->want_n, &x))
                q->want[q->want_n++] = x;
        } else if (t == T_CIRCLE) {
            f = q->item - 7;
            q->want[q->want_n++] = (note_t)(f + (q->mask == 1u << note_pc((note_t)(f + 1)) ? 1 : -1));
        } else {
            if (t == T_DIATONIC) {
                note_t r;
                int c = level < 3 ? key_triad(q->sub - 7, q->item, &r) : key_seventh(q->sub - 7, q->item, &r);
                s = &CHORDS[c];
            }
            for (i = 0; i < s->n; i++)
                q->want[q->want_n++] = shape_note(s, q->root, i);
            if (t == T_SCALE)
                q->want[q->want_n++] = q->root;
        }
    }
    return 1;
}

void quiz_heard(const question_t *q, char out[40])
{
    const char *e = out + 39;
    *out = 0;
    if (q->topic == T_INTERVAL) {
        char nm[8];
        note_name(q->root, nm);
        cat(out, e, nm);
        cat(out, e, " UP TO ");
        note_name((note_t)(q->root + INTERVALS[IV_ITEMS[q->item]].fifths), nm);
        cat(out, e, nm);
    } else {
        note_list(out, e, q->topic == T_CHORD ? &CHORDS[q->item] : &SCALES[q->item], q->root);
    }
}

void item_name(int t, int i, char *o)
{
    const char *e = o + 19;
    *o = 0;
    if (t == T_INTERVAL) nm_interval(i, o, e);
    else if (t == T_CHORD) nm_chord(i, o, e);
    else if (t == T_SCALE) nm_scale(i, o, e);
    else if (t == T_DIATONIC) { cat(o, e, ROMAN[i]); cat(o, e, roman_dim(i, 0)); cat(o, e, " CHORD"); }
    else { nm_key(i, o, e); cat(o, e, t == T_KEYSIG ? " SIG" : " CIRCLE"); }
}

int weakest(const progress_t *p, int rank, int *topic, int *item)
{
    int v, t, i;
    for (v = 255; v > 0; v--)
        for (t = 0; t < T_N; t++)
            for (i = 0; i < item_n(t); i++)
                if (p->miss[t][i] == v && rank-- == 0) {
                    *topic = t;
                    *item = i;
                    return 1;
                }
    return 0;
}

void quiz_score(const question_t *q, progress_t *p, int ok)
{
    uint8_t *box = &p->box[q->topic][q->item];
    if (p->seen[q->topic] == 0xFFFFu) {          /* full: halve both, the percentage stays */
        p->seen[q->topic] >>= 1;
        p->hit[q->topic] >>= 1;
    }
    p->seen[q->topic]++;
    if (ok) {
        p->hit[q->topic]++;
        if (p->miss[q->topic][q->item])
            p->miss[q->topic][q->item]--;
        *box = (uint8_t)(*box < 4 ? *box + 1 : 4);
        p->streak = (uint16_t)(p->streak < 0xFFFFu ? p->streak + 1 : p->streak);
        p->best = p->streak > p->best ? p->streak : p->best;
    } else {
        *box = 0;
        p->streak = 0;
        if (p->miss[q->topic][q->item] < 250)
            p->miss[q->topic][q->item] += 2;
    }
}

int answer_note(answer_t *a, const question_t *q, int midi)
{
    int pc = midi % 12;
    if (q->ordered) {
        if (pc != q->seq[a->at]) {
            a->wrong++;
            return ANS_WRONG;
        }
        return ++a->at == q->seq_n ? ANS_DONE : ANS_MORE;
    }
    if (!(q->mask >> pc & 1u)) {
        a->wrong++;
        return ANS_WRONG;
    }
    a->got |= (uint16_t)(1u << pc);
    return a->got == q->mask ? ANS_DONE : ANS_MORE;
}
