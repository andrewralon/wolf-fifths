/* SPDX-License-Identifier: MPL-2.0 */
#include "quiz.h"
#include "study.h"
#include <stddef.h>

uint32_t quiz_rnd(uint32_t *s, uint32_t n)       /* xorshift32 */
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
static const uint8_t IV_ITEMS[] = {IV_m3, IV_M3, IV_P4, IV_P5, IV_P8, IV_m2, IV_M2, IV_d5, IV_m6, IV_M6, IV_m7, IV_M7,
                                   IV_A4, IV_A5, IV_d7};     /* these three only on paper: by ear they are others */
#define IV_ITEM_N ((int)sizeof IV_ITEMS)
#define IV_EAR_N 12
#define IV_TWIN 7                                /* and where those are: d5, m6, M6 */

static int item_n(int t)
{
    switch (t) {
    case T_INTERVAL: return IV_ITEM_N;
    case T_CHORD: return CHORD_N;
    case T_SCALE: case T_STEPS: return SCALE_N;
    case T_DIATONIC: return 15;                  /* the 7 chords of a major key, then 8 of a minor key: not its v */
    default: return 30;                          /* keys by signature, 7 flats .. 7 sharps: major, then minor */
    }
}
static int diatonic(int item) { return item < 7 ? item : item - 7 + (item > 10); }   /* its place in key_chord() */
static int item_level(int t, int i)              /* the level that asks for it; a key's own chords are asked twice, as triads and as 7ths */
{
    switch (t) {
    case T_INTERVAL: return i < 7 ? 1 : i < IV_EAR_N ? 2 : 5;     /* to the 5th, and the octave; the rest; the altered ones */
    case T_CHORD: return CHORDS[i].level;
    case T_SCALE: return SCALES[i].level;
    case T_STEPS: return SCALES[i].level < 3 ? SCALES[i].level + 1 : SCALES[i].level;
    default: return 2;                           /* a key's chords, its signature, its neighbours */
    }
}
#define SEVENTHS 4                               /* the level of a key's 7th chords */
int topic_items(int t) { return item_n(t); }
int topic_asked(int t, int level, int ear)
{
    int i, n = 0;
    for (i = 0; i < item_n(t); i++)
        n += item_level(t, i) == level && !(ear && t == T_INTERVAL && i >= IV_EAR_N);
    return (n || (t == T_DIATONIC && level == SEVENTHS)) && !(ear && t > T_SCALE);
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
    for (t = 0; t < LEVEL_N; t++)
        for (i = 0; i < KEY_N; i++)
            if (p->places[t][i][2] >> (PLACES - 16))
                return 0;
    return 1;
}
/* a key's place in the progress: by pitch, major and then minor. F# and Gb are one key */
int progress_key_at(mkey_t k) { return note_pc(k.tonic) + (k.minor ? 12 : 0); }
mkey_t progress_key(int i)                       /* and back: 5 flats .. 6 sharps, in minor 6 flats .. 5 sharps (V in D# minor has a double sharp) */
{
    int f;
    mkey_t k = key_make(0, i >= 12);
    for (f = i >= 12 ? -6 : -5; f <= (i >= 12 ? 5 : 6); f++)
        if (progress_key_at(key_make(f, i >= 12)) == i)
            k = key_make(f, i >= 12);
    return k;
}
uint32_t progress_places(const progress_t *p, int level, mkey_t k)
{
    const uint8_t *b = p->places[level - 1][progress_key_at(k)];
    return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16;
}
static void progress_fill(progress_t *p, int level, mkey_t k, uint32_t more)
{
    uint8_t *b = p->places[level - 1][progress_key_at(k)];
    b[0] |= (uint8_t)more;
    b[1] |= (uint8_t)(more >> 8);
    b[2] |= (uint8_t)(more >> 16);
}
static int ones(uint32_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
int progress_set(const progress_t *p, int level, int key) { return ones(progress_places(p, level, progress_key(key))); }
static int percent(int n, int all) { int v = (n * 100 + all - 1) / all; return v > 99 && n < all ? 99 : v; }    /* any is 1 at least, and only all is 100 */
int progress_percent(const progress_t *p, int level)
{
    int l, k, n = 0;
    for (l = 1; l <= LEVEL_N; l++)
        for (k = 0; k < KEY_N && (!level || l == level); k++)
            n += progress_set(p, l, k);
    return percent(n, KEY_N * PLACES * (level ? 1 : LEVEL_N));
}
int progress_key_percent(const progress_t *p, int key)
{
    int l, n = 0;
    for (l = 1; l <= LEVEL_N; l++)
        n += progress_set(p, l, key);
    return percent(n, PLACES * LEVEL_N);
}

int progress_load(progress_t *p, const void *saved, int bytes)
{
    /* build 1 to 10: the same, with 24 items a topic; then up to 1.0.0 with 30. Both had six topics. The topics and the
     * items have kept their numbers */
    enum { WAS = 6 };
    struct old { uint32_t version; uint8_t box[WAS][24], miss[WAS][24]; uint16_t seen[WAS], hit[WAS], streak, best; };
    struct old2 { uint32_t version; uint8_t box[WAS][30], miss[WAS][30]; uint16_t seen[WAS], hit[WAS], streak, best; };
    typedef char old_size[sizeof(struct old) == PROGRESS_OLD && sizeof(struct old2) == PROGRESS_1_0 ? 1 : -1];
    const uint8_t *from = saved;
    uint8_t *to = (uint8_t *)p;
    int i, t;
    (void)sizeof(old_size);
    if (bytes == (int)sizeof *p) {
        for (i = 0; i < bytes; i++)
            to[i] = from[i];
    } else if (bytes == PROGRESS_1_1) {          /* the same up to the places, which are new */
        typedef char same_start[offsetof(progress_t, places) == PROGRESS_1_1 ? 1 : -1];
        (void)sizeof(same_start);
        progress_reset(p);
        for (i = 0; i < bytes; i++)
            to[i] = from[i];
    } else if (bytes == PROGRESS_OLD) {
        struct old o;
        for (i = 0; i < bytes; i++)
            ((uint8_t *)&o)[i] = from[i];
        progress_reset(p);
        for (t = 0; t < WAS; t++) {
            for (i = 0; i < 24; i++) {
                p->box[t][i] = o.box[t][i];
                p->miss[t][i] = o.miss[t][i];
            }
            p->seen[t] = o.seen[t];
            p->hit[t] = o.hit[t];
        }
        p->streak = o.streak;
        p->best = o.best;
        p->version = o.version == 1u ? QUIZ_VERSION : 0;
    } else if (bytes == PROGRESS_1_0) {
        struct old2 o;
        for (i = 0; i < bytes; i++)
            ((uint8_t *)&o)[i] = from[i];
        progress_reset(p);
        for (t = 0; t < WAS; t++) {
            for (i = 0; i < 30; i++) {
                p->box[t][i] = o.box[t][i];
                p->miss[t][i] = o.miss[t][i];
            }
            p->seen[t] = o.seen[t];
            p->hit[t] = o.hit[t];
        }
        p->streak = o.streak;
        p->best = o.best;
        p->version = o.version == 2u ? QUIZ_VERSION : 0;
    } else {
        p->version = 0;
    }
    if (progress_valid(p))
        return 1;
    progress_reset(p);
    return 0;
}

/* ---- making a question ---- */
#define V_STEPS 2                                /* T_STEPS: whose are they; which are its; then, played from a root */
#define V_ROOTS 18                               /* roots Cb (-7) .. A# (10): variant = root + 7, and V_ROOTS more when named */
static int acc_ok(note_t n) { int a = note_acc(n); return a >= -1 && a <= 1; }
variants_t quiz_variants(const ask_t *a, int t, int item)
{
    variants_t v = 0;
    int r, lo, hi, minor, f;
    if (a->item >= 0 && item != a->item)
        return 0;
    if (a->ear && (t > T_SCALE || (t == T_INTERVAL && item >= IV_EAR_N)))
        return 0;
    if (t == T_KEYSIG || t == T_CIRCLE) {        /* about the key itself */
        f = item % 15 - 7;
        if (item_level(t, item) != a->level || (a->in_key && (f != key_sig(a->key) || (item >= 15) != a->key.minor)))
            return 0;
        if (t == T_KEYSIG)
            return f ? 3u : 2u;                  /* its sharps or flats, played; its name */
        return item >= 15 ? 4u : (f < 7 ? 1u : 0) | (f > -7 ? 2u : 0) | 4u;     /* a 5th up, down; its relative */
    }
    if (t == T_DIATONIC) {
        note_t root;
        int seventh = a->level == SEVENTHS;
        minor = item >= 7;
        if (!a->in_key || minor != a->key.minor || (!seventh && item_level(t, item) != a->level))
            return 0;
        key_chord(a->key, diatonic(item), seventh, &root);
        return (variants_t)1 << (a->key.tonic + 7 + (seventh ? V_ROOTS : 0));
    }
    if (a->item < 0 && item_level(t, item) != a->level)
        return 0;
    /* in no key (by ear, or in a lesson): roots up to four flats or sharps. Never a double accidental */
    lo = -4;
    hi = 6;
    for (r = -7; r <= 10; r++) {
        if (a->in_key) {                         /* a scale from the tonic; chords and intervals from the key's notes */
            f = r - key_sig(a->key);
            if (t == T_SCALE || t == T_STEPS ? r != a->key.tonic : f < -1 || f > 5)
                continue;
        } else if (r < lo || r > hi) {
            continue;
        }
        if (t == T_INTERVAL ? !acc_ok((note_t)(r + INTERVALS[IV_ITEMS[item]].fifths))
                            : shape_max_acc(t == T_CHORD ? &CHORDS[item] : &SCALES[item], (note_t)r) > 1)
            continue;
        if (t == T_STEPS) {
            v |= 3u | (variants_t)1 << (r + 7 + V_STEPS);
            continue;
        }
        v |= (variants_t)(a->ear ? 0u : 1u) << (r + 7) | (variants_t)1 << (r + 7 + V_ROOTS);
    }
    return v;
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

/* how far a wrong answer is from the right one: in levels beyond this one, and in notes, or counting them would do */
static int far_off(int t, int c, int right, int level)
{
    const shape_t *s = t == T_CHORD ? CHORDS : SCALES;
    int more = item_level(t, c) - level, n = t == T_CHORD || t == T_SCALE || t == T_STEPS ? s[c].n - s[right].n : 0;
    return (more > 0 ? more : 0) + (n < 0 ? -n : n);
}
/* the same notes from another root: C6 is Am7 as well, so they can't both be there */
static int also(int c, int right)
{
    uint32_t a = shape_mask(&CHORDS[c], 0), b = shape_mask(&CHORDS[right], 0);
    int r;
    for (r = 1; r < 12; r++)
        if (c != right && ((a << r | a >> (12 - r)) & 0xFFFu) == b)
            return 1;
    return 0;
}
static void nm_steps(int i, char *d, const char *e) { char t[40]; scale_steps(&SCALES[i], t); cat(d, e, t); }
/* four choices, the right one among them, no two reading the same */
static void add_choices(question_t *q, void (*name)(int, char *, const char *), int right, int first, int n, int level,
                        uint32_t *rng)          /* from n items, `first` on */
{
    int i, j, tries, steps = name == nm_steps;
    q->answer = A_CHOICE;
    q->right = (uint8_t)quiz_rnd(rng, 4);
    q->choice[q->right][0] = 0;
    name(right, q->choice[q->right], q->choice[q->right] + sizeof q->choice[0] - 1);
    for (i = 0; i < 4; i++) {
        if (i == q->right)
            continue;
        for (tries = 0;; tries++) {
            int c = first + (int)quiz_rnd(rng, (uint32_t)n), dup = 0;
            if (q->topic == T_INTERVAL && right >= IV_EAR_N && !tries)
                c = right - IV_EAR_N + IV_TWIN;  /* an altered one: what sounds the same is always there */
            /* the nearest; if there are too few, the next */
            if (steps ? tries < 40 && SCALES[c].n != SCALES[right].n : far_off(q->topic, c, right, level) > tries / 40)
                continue;                        /* (steps: as many of them, or counting would do) */
            if (q->topic == T_CHORD && also(c, right))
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
static void nm_key(int i, char *d, const char *e)    /* by signature: major, then minor */
{
    char t[16];
    key_name(key_make(i % 15 - 7, i >= 15), t);
    cat(d, e, t);
}

/* ---- which question ---- */
static int bits(variants_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static int waiting(const asked_t *k, int t, int item, int variant)     /* its place among the missed, -1 */
{
    int i;
    for (i = 0; i < (int)k->again_n; i++)
        if (k->again[i].topic == t && k->again[i].item == item && k->again[i].variant == variant)
            return i;
    return -1;
}
int quiz_left(const ask_t *a, const asked_t *k, uint32_t topics, int *all)
{
    int t, i, left = 0, n = 0;
    for (t = 0; t < T_N; t++)
        for (i = 0; i < item_n(t) && (topics >> t & 1u); i++) {
            variants_t v = quiz_variants(a, t, i);
            n += bits(v);
            left += bits(v & ~k->done[t][i]);
        }
    if (all)
        *all = n;
    return left;
}
void quiz_done(asked_t *k, const question_t *q, int ok)
{
    int i = waiting(k, q->topic, q->item, q->variant);
    if (i >= 0)                                      /* it leaves the queue; missed again, it goes to the end */
        for (k->again_n--; i < (int)k->again_n; i++)
            k->again[i] = k->again[i + 1];
    if (ok) {
        k->done[q->topic][q->item] |= (variants_t)1 << q->variant;
    } else if (k->again_n < AGAIN_N) {               /* (with more than that missed, it comes back by chance) */
        i = (int)k->again_n++;
        k->again[i].topic = q->topic;
        k->again[i].item = q->item;
        k->again[i].variant = q->variant;
        k->again[i].due = k->turn + AGAIN_AFTER;
    }
}
/* The places of a set. First one for everything the level asks for in this key, then a second for what has another
 * question, and so on up to PLACES. A rare spelling (Cb major) has fewer */
void quiz_places(places_t *s, int level, mkey_t key)
{
    ask_t a = {0};
    int round, t, i, was;
    a.level = (uint8_t)level;
    a.in_key = 1;
    a.key = key;
    a.item = -1;
    s->n = 0;
    for (round = 0; s->n < PLACES; round++) {
        was = s->n;
        for (t = 0; t < T_N; t++)
            for (i = 0; i < item_n(t) && s->n < PLACES; i++)
                if (bits(quiz_variants(&a, t, i)) > round) {
                    s->topic[s->n] = (uint8_t)t;
                    s->item[s->n++] = (uint8_t)i;
                }
        if (s->n == was)
            break;
    }
}
uint32_t quiz_places_of(const places_t *s, uint32_t topics)
{
    uint32_t v = 0;
    int i;
    for (i = 0; i < s->n; i++)
        v |= (topics >> s->topic[i] & 1u) << i;
    return v;
}
uint32_t quiz_place(const places_t *s, uint32_t filled, const question_t *q)
{
    int i;
    for (i = 0; i < s->n; i++)
        if (s->topic[i] == q->topic && s->item[i] == q->item && !(filled >> i & 1u))
            return (uint32_t)1 << i;
    return 0;
}
void quiz_keep(progress_t *p, int level, mkey_t key, const places_t *s, uint32_t filled)
{
    uint32_t all = ((uint32_t)1 << s->n) - 1u;
    progress_fill(p, level, key, (filled & all) == all ? ((uint32_t)1 << PLACES) - 1u : filled & all);
}

/* what may be asked now about an item: not done, not waiting to come back, and with a place still open for it */
static variants_t open_now(const ask_t *a, const asked_t *k, const places_t *s, uint32_t filled, int t, int i)
{
    variants_t w = quiz_variants(a, t, i) & ~k->done[t][i];
    int n, room = 0;
    for (n = 0; s && n < s->n; n++)
        room += s->topic[n] == t && s->item[n] == i && !(filled >> n & 1u);
    for (n = 0; n < (int)k->again_n; n++)
        if (k->again[n].topic == t && k->again[n].item == i) {
            w &= ~((variants_t)1 << k->again[n].variant);
            room--;                              /* (its place is taken) */
        }
    return s && room <= 0 ? 0 : w;
}
int quiz_next(question_t *q, const progress_t *p, const ask_t *a, asked_t *k, const places_t *s, uint32_t filled, uint32_t *rng)
{
    uint32_t r, total;
    int t, i, n, pass, topics_n = 0, v;
    uint8_t open[T_N] = {0};
    k->turn++;
    /* a missed one whose turn has come; or, when nothing else is left, the next of them */
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < (int)k->again_n; i++) {
            t = k->again[i].topic;
            if ((pass || k->turn >= k->again[i].due) && (a->topics >> t & 1u)
                && (quiz_variants(a, t, k->again[i].item) >> k->again[i].variant & 1u)) {
                k->again[i].due = k->turn + AGAIN_AFTER;     /* (skipped, it waits again) */
                return quiz_make(q, a, t, k->again[i].item, k->again[i].variant, rng);
            }
        }
        if (pass)
            break;
        for (t = 0; t < T_N; t++)
            for (i = 0; i < item_n(t) && (a->topics >> t & 1u) && !open[t]; i++)
                open[t] = open_now(a, k, s, filled, t, i) != 0;
        for (t = topics_n = 0; t < T_N; t++)
            topics_n += open[t];
        if (topics_n)
            break;
    }
    if (!topics_n)
        return 0;
    n = (int)quiz_rnd(rng, (uint32_t)topics_n);
    for (t = 0; !open[t] || n--; t++)
        ;
    /* an item's weight halves with its box: 16 for a missed or new one, 1 for a known one */
    for (pass = 0, total = r = 0;; pass++) {
        for (i = 0; i < item_n(t); i++) {
            variants_t w = open_now(a, k, s, filled, t, i);
            uint32_t weight;
            if (!w)
                continue;
            weight = 16u >> p->box[t][i];
            if (!pass) {
                total += weight;
            } else if (r < weight) {
                if (t == T_STEPS && (w & 3u) && quiz_rnd(rng, 2))
                    w &= 3u;                     /* as often about the steps as played from a root */
                for (n = (int)quiz_rnd(rng, (uint32_t)bits(w)), v = 0; !(w >> v & 1u) || n--; v++)
                    ;
                return quiz_make(q, a, t, i, v, rng);
            } else {
                r -= weight;
            }
        }
        if (!pass)
            r = quiz_rnd(rng, total);
    }
}

static void in_order(question_t *q, const shape_t *s)     /* a scale: upwards, and home to the octave */
{
    int i;
    q->mask = shape_mask(s, q->root);
    q->ordered = 1;
    q->seq_n = (uint8_t)(s->n + 1);
    for (i = 0; i < s->n; i++)
        q->seq[i] = (uint8_t)note_pc(shape_note(s, q->root, i));
    q->seq[s->n] = q->seq[0];
}
int quiz_make(question_t *q, const ask_t *a, int t, int item, int variant, uint32_t *rng)
{
    int f, i, level = a->level, ear = a->ear;
    char nm[16];
    note_t x;
    mkey_t k;
    const shape_t *s2 = 0;
    uint8_t *b = (uint8_t *)q;
    for (i = 0; i < (int)sizeof *q; i++)
        b[i] = 0;
    level = item_level(t, item) > level ? item_level(t, item) : level;     /* (a lesson: told from its equals) */
    q->topic = (uint8_t)t;
    q->item = (uint8_t)item;
    q->variant = (uint8_t)variant;
    q->form = ear ? Q_EAR : variant >= V_ROOTS ? Q_NAME : Q_BUILD;
    q->root = (note_t)(variant % V_ROOTS - 7);

    if (t == T_INTERVAL) {
        const interval_t *iv = &INTERVALS[IV_ITEMS[q->item]];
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
            add_choices(q, ear ? nm_heard : nm_interval, q->item, 0, ear ? IV_EAR_N : IV_ITEM_N, level, rng);
        }
    } else if (t == T_CHORD || t == T_SCALE) {
        const shape_t *s = t == T_CHORD ? &CHORDS[q->item] : &SCALES[q->item];
        sound_shape(q, s);
        note_name(q->root, nm);
        if (q->form == Q_BUILD) {
            PUT(q->prompt[0], nm);
            PUT(q->prompt[0], t == T_CHORD ? "" : " ");
            PUT(q->prompt[0], t == T_CHORD ? s->symbol : s->name);
            PUT(q->prompt[1], t == T_CHORD ? s->name : "PLAY IT UPWARDS");
            q->mask = shape_mask(s, q->root);
            if (t == T_SCALE)
                in_order(q, s);
        } else {
            PUT(q->prompt[0], t == T_CHORD ? "WHICH CHORD?" : "WHICH SCALE?");
            if (!ear)
                note_list(q->prompt[1], q->prompt[1] + sizeof q->prompt[1] - 1, s, q->root);
            add_choices(q, t == T_CHORD ? nm_chord : nm_scale, q->item, 0, item_n(t), level, rng);
        }
        if (t == T_SCALE)                        /* it sounds with its octave */
            q->midi[q->midi_n++] = (uint8_t)(q->midi[0] + 12);
    } else if (t == T_KEYSIG) {
        f = item % 15 - 7;
        k = key_make(f, item >= 15);
        q->root = k.tonic;
        q->form = variant ? Q_NAME : Q_BUILD;
        sound_shape(q, &CHORDS[k.minor]);
        if (q->form == Q_BUILD) {
            key_name(k, nm);
            PUT(q->prompt[0], nm);
            PUT(q->prompt[1], f > 0 ? "PLAY ITS SHARPS" : "PLAY ITS FLATS");
            for (i = 0; key_sig_note(f, i, &x); i++)
                q->mask |= (uint16_t)(1u << note_pc(x));
        } else {
            if (f) {
                char d[2] = {(char)('0' + (f < 0 ? -f : f)), 0};
                PUT(q->prompt[0], d);
                PUT(q->prompt[0], f > 0 ? " SHARP" : " FLAT");
                PUT(q->prompt[0], f == 1 || f == -1 ? "" : "S");
            } else {
                PUT(q->prompt[0], "NO SHARPS OR FLATS");
            }
            PUT(q->prompt[1], k.minor ? "WHICH MINOR KEY?" : "WHICH MAJOR KEY?");
            add_choices(q, nm_key, item, k.minor ? 15 : 0, 15, level, rng);
        }
    } else if (t == T_CIRCLE) {
        k = key_make(item % 15 - 7, item >= 15);
        f = k.tonic;
        q->root = k.tonic;
        sound_shape(q, &CHORDS[k.minor]);
        q->form = variant < 2 ? Q_BUILD : Q_NAME;
        if (q->form == Q_BUILD) {                /* a fifth up or down the circle, on the keys */
            note_name(q->root, nm);
            PUT(q->prompt[0], variant ? "A 5TH BELOW " : "A 5TH ABOVE ");
            PUT(q->prompt[0], nm);
            PUT(q->prompt[1], "PLAY THE NEXT KEY'S TONIC");
            q->mask = (uint16_t)(1u << note_pc((note_t)(f + (variant ? -1 : 1))));
        } else {
            key_name(k, nm);
            PUT(q->prompt[0], nm);
            PUT(q->prompt[1], k.minor ? "ITS RELATIVE MAJOR?" : "ITS RELATIVE MINOR?");
            add_choices(q, nm_key, (item + 15) % 30, k.minor ? 0 : 15, 15, level, rng);
        }
    } else if (t == T_STEPS) {                   /* a scale by its steps: W W H W W W H */
        const shape_t *s = &SCALES[item];
        char steps[40];
        scale_steps(s, steps);
        q->root = (note_t)(variant >= V_STEPS ? variant - V_STEPS - 7 : a->in_key ? a->key.tonic : 0);
        q->form = variant >= V_STEPS ? Q_BUILD : Q_NAME;
        sound_shape(q, s);
        q->midi[q->midi_n++] = (uint8_t)(q->midi[0] + 12);
        PUT(q->prompt[0], variant == 1 ? s->name : steps);
        if (q->form == Q_BUILD) {
            note_name(q->root, nm);
            PUT(q->prompt[1], "PLAY THESE STEPS FROM ");
            PUT(q->prompt[1], nm);
            in_order(q, s);
        } else {
            PUT(q->prompt[1], variant ? "WHICH STEPS MAKE IT?" : "THE STEPS OF WHICH SCALE?");
            add_choices(q, variant ? nm_steps : nm_scale, item, 0, SCALE_N, level, rng);
        }
    } else {                                     /* T_DIATONIC: a chord of a key, by its numeral */
        int seventh = variant >= V_ROOTS;
        k.tonic = q->root;
        k.minor = item >= 7;
        q->form = Q_BUILD;
        s2 = &CHORDS[key_chord(k, diatonic(item), seventh, &q->root)];
        sound_shape(q, s2);
        key_roman(k, diatonic(item), seventh, nm);
        PUT(q->prompt[0], nm);
        PUT(q->prompt[0], " IN ");
        key_name(k, nm);
        PUT(q->prompt[0], nm);
        PUT(q->prompt[1], "PLAY THE CHORD");
        q->mask = shape_mask(s2, q->root);
    }
    if (q->form == Q_BUILD) {                    /* the notes wanted, spelled, for the screen */
        int scale = t == T_SCALE || t == T_STEPS;
        const shape_t *s = scale ? &SCALES[q->item] : &CHORDS[t == T_CHORD ? q->item : 0];
        if (t == T_INTERVAL) {
            q->want[q->want_n++] = (note_t)(q->root + INTERVALS[IV_ITEMS[q->item]].fifths);
        } else if (t == T_KEYSIG) {
            while (key_sig_note(item % 15 - 7, q->want_n, &x))
                q->want[q->want_n++] = x;
        } else if (t == T_CIRCLE) {
            q->want[q->want_n++] = (note_t)(q->root + (variant ? -1 : 1));
        } else {
            s = t == T_DIATONIC ? s2 : s;
            for (i = 0; i < s->n; i++)
                q->want[q->want_n++] = shape_note(s, q->root, i);
            if (scale)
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
    } else if (q->topic == T_STEPS) {
        char nm[8];
        note_name(q->root, nm);
        cat(out, e, nm);
        cat(out, e, " ");
        cat(out, e, SCALES[q->item].name);
    } else {
        note_list(out, e, q->topic == T_CHORD ? &CHORDS[q->item] : &SCALES[q->item], q->root);
    }
}

void item_name(int t, int i, char *o)
{
    const char *e = o + ITEM_NAME - 1;
    *o = 0;
    if (t == T_INTERVAL) nm_interval(i, o, e);
    else if (t == T_CHORD) nm_chord(i, o, e);
    else if (t == T_SCALE) nm_scale(i, o, e);
    else if (t == T_STEPS) { nm_scale(i, o, e); cat(o, e, " STEPS"); }
    else if (t == T_DIATONIC) { char r[12]; key_roman(key_make(0, i >= 7), diatonic(i), 0, r); cat(o, e, r); cat(o, e, i < 7 ? " IN MAJOR" : " IN MINOR"); }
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
