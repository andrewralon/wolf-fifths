/* SPDX-License-Identifier: MPL-2.0 */
/* A small synth: ten voices, twelve sounds, a little room around them. The main loop queues notes; everything else
 * runs in the audio interrupt. No recordings: every sound is worked out. */
#define NVOICE 10
#define SINE_N 2048u
#define WAVE_N 1024u
static float sine[SINE_N + 1u] PLAT_POOL;
/* Saved settings keep a sound's number: new ones go at the end, and none is ever renumbered. The order they are shown
 * in is SOUND_ORDER, the best first; the first is the default. */
static const char *const SOUND_NAME[] = {"E.PIANO", "ORGAN", "PAD", "PLUCK", "STRINGS", "BRASS", "FLUTE", "PIANO",
                                         "MUSIC BOX", "VIBRAPHONE", "CLARINET", "BANJO"};
enum { S_EPIANO, S_ORGAN, S_PAD, S_PLUCK, S_STRINGS, S_BRASS, S_FLUTE, S_PIANO, S_BOX, S_VIBES, S_CLARINET, S_BANJO, NSOUND };
static const uint8_t SOUND_ORDER[NSOUND] = {S_PIANO, S_EPIANO, S_VIBES, S_PLUCK, S_ORGAN, S_STRINGS, S_BOX, S_FLUTE, S_CLARINET, S_BRASS, S_PAD, S_BANJO};
static uint8_t sound_next(uint32_t sound, int e)
{
    int i = 0;
    while (i < NSOUND - 1 && SOUND_ORDER[i] != sound)
        i++;
    i = (i + e) % NSOUND;
    return SOUND_ORDER[i < 0 ? i + NSOUND : i];
}

/* One cycle each. The banjo's go by pitch: low strings have many more overtones than high ones. Each comes twice, as
 * the stroke leaves it and as it rings on */
#define ZONES 10u
#define ZONE_LOW 29                      /* the first ends here, the others 7 half steps on */
static float w_bnj[ZONES][2][WAVE_N + 1u] PLAT_POOL;
static float w_gtr[2][WAVE_N + 1u] PLAT_POOL, w_str[2][WAVE_N + 1u] PLAT_POOL, w_cla[WAVE_N + 1u] PLAT_POOL, w_pno[WAVE_N + 1u] PLAT_POOL;

typedef struct {
    int16_t note;                        /* -1: free */
    uint8_t held, sound;
    uint32_t ph, ph2, ph3, ph4, inc, inc2, inc3, inc4, age;
    float amp, env, rise, fall;          /* velocity; the envelope and its speeds */
    float hit, ring, hit_k, ring_k;      /* a struck sound: what is left of the stroke and of the ringing, and per sample */
    float mod, mod_k, noise, noise_lp;   /* brightness, dying away; the hammer's knock or the breath */
    float left, right, tone;             /* where it is; how much of its highest partial is left at this pitch */
    const float *wave, *wave2;
} voice_t;
static voice_t voice[NVOICE];
static uint32_t voice_age, noise_seed;
static float gain_now;
static volatile uint8_t synth_sound;

#define EVQ 64u
static volatile uint16_t evq[EVQ];       /* note | velocity << 8 (0: off); 0xFFFF everything off */
static volatile uint32_t evq_w, evq_r;

static void synth_queue(uint16_t e)      /* main loop */
{
    if (evq_w - evq_r < EVQ) {
        evq[evq_w % EVQ] = e;
        evq_w++;
    }
}
static void synth_on(int32_t note, uint32_t vel) { synth_queue((uint16_t)(note | (int32_t)(vel ? vel : 1u) << 8)); }
static void synth_off(int32_t note) { synth_queue((uint16_t)note); }

#define PER_S (1.0f / 44100.0f)
static float fade(float s) { return 1.0f - PER_S / s; }     /* per sample: down to a third in s seconds */

static void voice_on(int32_t note, uint32_t vel)     /* audio interrupt */
{
    voice_t *v = 0;
    uint32_t i, z;
    float f, hard = (float)vel / 127.0f, pan, up = (float)(note - 60) / 12.0f;     /* octaves above middle C */
    for (i = 0; i < NVOICE; i++)                     /* the same note again, else a free voice, else the oldest */
        if (voice[i].note == note)
            v = &voice[i];
    for (i = 0; i < NVOICE && !v; i++)
        if (voice[i].note < 0)
            v = &voice[i];
    if (!v) {
        v = &voice[0];
        for (i = 1; i < NVOICE; i++)
            if ((v->held && !voice[i].held) || (v->held == voice[i].held && voice[i].age < v->age))
                v = &voice[i];
    }
    f = 440.0f * fm_exp2f((float)(note - 69) / 12.0f);
    if (v->note < 0) {
        v->ph = v->ph2 = v->ph3 = v->ph4 = 0;
        v->env = 0.0f;
    }
    v->note = (int16_t)note;
    v->held = 1;
    v->sound = synth_sound;
    v->age = ++voice_age;
    v->inc = v->inc2 = (uint32_t)(f * 97391.549f);   /* 2^32 / 44100 */
    v->inc3 = 0;
    v->amp = 0.045f + 0.13f * hard * hard + 0.035f * hard;
    v->rise = 0.006f;
    v->fall = 0.0006f;
    v->hit = v->ring = v->mod = v->tone = 1.0f;
    v->hit_k = v->ring_k = v->mod_k = 1.0f;
    v->noise = v->noise_lp = 0.0f;
    pan = fm_clampf(up * 0.09f, -0.2f, 0.2f);
    switch (v->sound) {
    case S_PIANO:                                    /* two strings, a slow beat apart; the hammer's brightness goes first */
        v->wave = w_pno;
        v->inc2 = v->inc + 39000u;
        v->ring_k = fade(1.655f);
        v->mod = 0.35f + 0.7f * hard;
        v->mod_k = fade(0.227f);
        v->amp *= 1.20f;
        v->rise = 0.020f;
        v->fall = 0.0007f;
        break;
    case S_BANJO:                                    /* low notes ring far longer; each falls fast, then slowly */
        z = note <= ZONE_LOW ? 0u : (uint32_t)(note - ZONE_LOW + 6) / 7u;
        z = z < ZONES ? z : ZONES - 1u;
        v->wave = w_bnj[z][0];
        v->wave2 = w_bnj[z][1];
        v->inc2 = v->inc + 28000u + v->inc / 2600u;  /* a second string, a slow beat above */
        v->hit = 0.62f + 0.12f * up;
        v->ring = 0.52f;
        v->hit_k = fade(0.42f * fm_exp2f(-0.55f * up));
        v->ring_k = fade(2.8f * fm_exp2f(-0.75f * up));
        v->mod = 0.10f + 1.05f * hard * hard;        /* a hard stroke is a bright one */
        v->mod_k = fade(0.30f * fm_exp2f(-0.6f * up));
        v->noise = (0.10f + 0.30f * hard) * fm_exp2f(0.15f * up);
        v->amp *= 1.75f + 0.20f * fm_clampf(up, -1.0f, 2.6f);
        v->rise = 0.045f;
        v->fall = 0.00035f;
        break;
    case S_PLUCK:
        v->wave = w_gtr[0];
        v->wave2 = w_gtr[1];
        v->hit = 0.55f;
        v->ring = 0.65f;
        v->hit_k = fade(0.16f * fm_exp2f(-0.5f * up));
        v->ring_k = fade(1.5f * fm_exp2f(-0.6f * up));
        v->mod = 0.35f + 0.9f * hard;
        v->mod_k = fade(0.12f * fm_exp2f(-0.5f * up));
        v->noise = 0.12f * hard;
        v->amp *= 1.9f + 0.4f * fm_clampf(up, -1.0f, 2.6f);
        v->rise = 0.05f;
        break;
    case S_EPIANO:
        v->hit = 0.45f;
        v->ring = 0.62f;
        v->hit_k = fade(0.5f * fm_exp2f(-0.4f * up));
        v->ring_k = fade(2.6f * fm_exp2f(-0.5f * up));
        v->mod = 0.06f + 0.24f * hard * hard;        /* it barks when struck hard */
        v->mod_k = fade(0.55f);
        v->tone = 0.16f * hard;                      /* the tine */
        v->inc2 = v->inc * 14u;
        if (f * 14.0f > 15000.0f)
            v->tone = 0.0f, v->inc2 = v->inc;
        v->inc3 = 440000u;                           /* 4.5 Hz, from side to side */
        v->amp *= 1.12f + 0.12f * fm_clampf(up, 0.0f, 2.6f);
        v->rise = 0.02f;
        break;
    case S_VIBES:
        v->ring_k = fade(2.4f * fm_exp2f(-0.35f * up));
        v->mod = 0.16f + 0.24f * hard;
        v->mod_k = fade(0.20f);
        v->tone = f * 10.0f < 16000.0f ? 0.10f * hard : 0.0f;
        v->inc3 = 515000u;                           /* the fans: 5.3 Hz */
        v->amp *= 1.15f + 0.15f * fm_clampf(up, 0.0f, 2.6f);
        v->rise = 0.03f;
        v->fall = 0.0003f;
        break;
    case S_BOX:                                      /* a little steel bar: its overtones aren't harmonics */
        v->ring_k = fade(1.1f * fm_exp2f(-0.35f * up));
        v->inc2 = f * 6.27f < 17000.0f ? (uint32_t)(f * 6.27f * 97391.549f) : 0u;
        v->tone = v->inc2 ? 0.40f : 0.0f;
        v->mod_k = fade(0.16f);
        v->noise = 0.10f;
        v->amp *= 1.20f + 0.25f * fm_clampf(up, 0.0f, 2.6f);
        v->rise = 0.05f;
        break;
    case S_STRINGS:                                  /* three players, a little apart; the vibrato comes later */
        v->wave = w_str[note > 72];
        v->inc4 = v->inc;
        v->inc2 = v->inc + v->inc / 420u;
        v->inc -= v->inc / 420u;
        v->inc3 = 535000u;
        v->mod = 0.0f;
        v->rise = 0.0005f;
        v->fall = 0.00022f;
        v->amp *= 1.35f;
        break;
    case S_PAD:
        v->wave = w_str[1];
        v->inc2 = v->inc + v->inc / 260u;
        v->inc3 = 90000u;
        v->rise = 0.00016f;
        v->fall = 0.00016f;
        v->amp *= 1.20f;
        break;
    case S_ORGAN:
        v->inc3 = 640000u;                           /* the turning horn */
        v->rise = 0.012f;
        v->fall = 0.0015f;
        v->amp = 0.155f;                             /* an organ doesn't feel how hard you play */
        break;
    case S_BRASS:
        v->inc3 = 500000u;
        v->mod = 0.0f;
        v->rise = 0.0011f;
        v->fall = 0.0010f;
        v->amp *= 1.15f;
        break;
    case S_FLUTE:
        v->inc3 = 487000u;                           /* the vibrato: 5 Hz */
        v->mod = 0.0f;
        v->noise = 1.0f;
        v->rise = 0.0014f;
        v->fall = 0.0010f;
        v->amp *= 1.05f;
        break;
    default:                                         /* clarinet */
        v->wave = w_cla;
        v->inc3 = 440000u;
        v->mod = 0.0f;
        v->rise = 0.0016f;
        v->fall = 0.0012f;
        v->amp *= 1.15f;
        break;
    }
    v->left = 1.0f - pan;
    v->right = 1.0f + pan;
}
static void voice_off(int32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (voice[i].note == note)
            voice[i].held = 0;
}

static void synth_events(void)
{
    while (evq_r != evq_w) {
        uint32_t e = evq[evq_r % EVQ], i;
        evq_r++;
        if (e == 0xFFFFu)
            for (i = 0; i < NVOICE; i++)
                voice[i].held = 0;
        else if (e >> 8)
            voice_on((int32_t)(e & 0x7Fu), e >> 8);
        else
            voice_off((int32_t)e);
    }
}

#define SIN(p) sine[(p) >> 21]
static inline float osc(const float *w, uint32_t p)  /* between two points of a wave */
{
    const float *a = w + (p >> 22);
    return a[0] + (a[1] - a[0]) * (float)(p & 0x3FFFFFu) * (1.0f / 4194304.0f);
}
static inline float hiss(void)                       /* -1 .. 1 */
{
    noise_seed = noise_seed * 1664525u + 1013904223u;
    return (float)(int32_t)noise_seed * (1.0f / 2147483648.0f);
}
static inline uint32_t shift(float cycles) { return (uint32_t)(int32_t)(cycles * 4294967000.0f); }    /* below half a cycle */

static float mix_l[APP_BLOCK], mix_r[APP_BLOCK];

/* the room: four echoes that feed back, each duller than the one before, spread by two all-pass filters a side */
#define ROOM_WET 0.11f
static const uint16_t COMB_N[4] = {1116, 1277, 1422, 1557}, PASS_N[2][2] = {{225, 556}, {248, 579}};
static float comb[4][1557] PLAT_POOL, pass[2][2][579] PLAT_POOL;
static float comb_lp[4];
static uint16_t comb_at[4], pass_at[2][2];
static void room(uint32_t n)
{
    uint32_t i, k, side;
    for (i = 0; i < n; i++) {
        float in = (mix_l[i] + mix_r[i]) * 0.5f + 1e-15f, c[4], out[2];     /* (never a denormal: they are slow) */
        for (k = 0; k < 4u; k++) {
            float *p = &comb[k][comb_at[k]];
            c[k] = *p;
            comb_lp[k] = *p * 0.62f + comb_lp[k] * 0.38f;
            *p = in + comb_lp[k] * 0.76f;
            if (++comb_at[k] == COMB_N[k])
                comb_at[k] = 0;
        }
        out[0] = c[0] + c[1] - c[2] + c[3];
        out[1] = c[0] - c[1] + c[2] + c[3];
        for (side = 0; side < 2u; side++)
            for (k = 0; k < 2u; k++) {
                float *p = &pass[side][k][pass_at[side][k]], d = *p;
                *p = out[side] + d * 0.5f;
                out[side] = d - *p * 0.5f;
                if (++pass_at[side][k] == PASS_N[side][k])
                    pass_at[side][k] = 0;
            }
        mix_l[i] += out[0] * ROOM_WET;
        mix_r[i] += out[1] * ROOM_WET;
    }
}

static void synth_render(int32_t *lr, uint32_t n, uint32_t master)
{
    uint32_t i, k;
    float gain = (float)master / 4096.0f * 8000000.0f;
    for (i = 0; i < n; i++)
        mix_l[i] = mix_r[i] = 0.0f;
    for (k = 0; k < NVOICE; k++) {
        voice_t *v = &voice[k];
        float env = v->env, to, rate;
        if (v->note < 0)
            continue;
        /* the envelope glides to its target: 1 while held, 0 released */
        to = v->held ? 1.0f : 0.0f;
        rate = v->held ? v->rise : v->fall;
        for (i = 0; i < n; i++) {
            float s, l = v->left, r = v->right;
            env += (to - env) * rate;
            v->ph += v->inc;
            v->ph2 += v->inc2;
            v->ph3 += v->inc3;
            v->hit *= v->hit_k;
            v->ring *= v->ring_k;
            v->mod *= v->mod_k;
            switch (v->sound) {
            case S_PIANO:
                s = (0.50f * SIN(v->ph) + 0.18f * SIN(v->ph2)
                     + (0.12f + 0.5f * v->mod) * (1.4f * osc(v->wave, v->ph) + 0.5f * osc(v->wave, v->ph2))) * v->ring;
                break;
            case S_BANJO:
            case S_PLUCK:                            /* the ringing string, the brightness of the stroke, the knock */
                s = (0.62f * osc(v->wave2, v->ph) + 0.38f * osc(v->wave2, v->ph2) + v->mod * osc(v->wave, v->ph)) * (v->hit + v->ring);
                if (v->noise > 0.001f) {
                    v->noise *= 0.9975f;
                    v->noise_lp += (hiss() * v->noise - v->noise_lp) * 0.16f;
                    s += v->noise_lp;
                }
                break;
            case S_EPIANO: {
                float side = 0.16f * SIN(v->ph3);
                s = (SIN(v->ph + shift(SIN(v->ph) * v->mod)) + v->tone * v->mod * 3.0f * SIN(v->ph2)) * (v->hit + v->ring);
                l += side;
                r -= side;
                break;
            }
            case S_VIBES: {
                float fan = 0.84f + 0.16f * SIN(v->ph3);
                s = (SIN(v->ph) + v->mod * SIN(v->ph * 4u) + v->tone * v->mod * SIN(v->ph * 10u)) * v->ring * fan;
                break;
            }
            case S_BOX:
                s = (SIN(v->ph) + 0.12f * SIN(v->ph * 2u) + v->tone * v->mod * SIN(v->ph2)) * v->ring;
                if (v->noise > 0.001f) {
                    v->noise *= 0.992f;
                    s += hiss() * v->noise;
                }
                break;
            case S_STRINGS: {
                uint32_t p = shift(SIN(v->ph3) * v->mod * 0.012f);
                v->mod += (1.0f - v->mod) * 0.00004f;
                s = 0.42f * (osc(v->wave, v->ph + p) + osc(v->wave, v->ph2 - p) + osc(v->wave, (v->ph4 += v->inc4) + p));
                break;
            }
            case S_PAD: {
                float turn = 0.25f * SIN(v->ph3);
                float a = osc(v->wave, v->ph), b = osc(v->wave, v->ph2);
                s = 0.45f * (a + b) + 0.35f * SIN(v->ph);
                l += turn * a;
                r -= turn * a;
                break;
            }
            case S_ORGAN: {
                float horn = SIN(v->ph3);
                uint32_t p = v->ph + shift(horn * 0.006f);
                s = 0.62f * SIN(p) + 0.30f * SIN(p * 2u) + 0.18f * SIN(p * 3u) + 0.08f * SIN(p * 4u);
                l += 0.10f * horn;
                r -= 0.10f * horn;
                break;
            }
            case S_BRASS:                            /* brighter as it swells */
                v->mod += (1.0f - v->mod) * 0.00006f;
                s = 0.88f * SIN(v->ph + shift(SIN(v->ph + shift(SIN(v->ph3) * v->mod * 0.004f)) * env * env * 0.25f));
                break;
            case S_FLUTE: {
                uint32_t p = v->ph + shift(SIN(v->ph3) * v->mod * 0.030f);
                v->mod += (1.0f - v->mod) * 0.00005f;
                v->noise_lp += (hiss() - v->noise_lp) * 0.22f;
                s = (0.80f + 0.05f * SIN(v->ph3) * v->mod) * SIN(p) + 0.13f * SIN(p * 2u) + 0.04f * SIN(p * 3u) + v->noise_lp * 0.045f;
                break;
            }
            default:
                v->mod += (1.0f - v->mod) * 0.00005f;
                v->noise_lp += (hiss() - v->noise_lp) * 0.20f;
                s = osc(v->wave, v->ph + shift(SIN(v->ph3) * v->mod * 0.006f)) * (0.55f + 0.45f * env) + v->noise_lp * 0.02f;
                break;
            }
            s *= env * v->amp;
            mix_l[i] += s * l;
            mix_r[i] += s * r;
        }
        if ((!v->held && env < 0.0005f) || v->hit * (v->hit_k < 1.0f) + v->ring < 0.002f) {
            v->note = -1;
            env = 0.0f;
        }
        v->env = env;
    }
    room(n);
    for (i = 0; i < n; i++) {
        float l = fm_clampf(mix_l[i], -1.5f, 1.5f), r = fm_clampf(mix_r[i], -1.5f, 1.5f);
        gain_now += (gain - gain_now) * 0.004f;
        l = l - l * l * l * 0.148148f;               /* bends into 1.0 at 1.5: many notes at once do not clip */
        r = r - r * r * r * 0.148148f;
        lr[2 * i] = (int32_t)(l * gain_now);
        lr[2 * i + 1] = (int32_t)(r * gain_now);
    }
}

/* add a harmonic to a wave */
static void harmonic(float *w, uint32_t h, float amp)
{
    uint32_t i;
    for (i = 0; i <= WAVE_N; i++)
        w[i] += amp * sine[i * h * (SINE_N / WAVE_N) % SINE_N];
}
static void synth_init(void)
{
    static const float CLA[9] = {0.72f, 0.02f, 0.36f, 0.03f, 0.20f, 0.05f, 0.11f, 0.04f, 0.05f};
    static const float PNO[8] = {0.30f, 0.45f, 0.28f, 0.22f, 0.14f, 0.10f, 0.05f, 0.04f};
    uint32_t i, h, z;
    for (i = 0; i <= SINE_N; i++)
        sine[i] = fm_sinf(6.2831853f * (float)i / (float)SINE_N);
    for (i = 0; i < sizeof w_bnj / sizeof(float); i++)
        ((float *)w_bnj)[i] = 0.0f;
    for (i = 0; i <= WAVE_N; i++)
        w_gtr[0][i] = w_gtr[1][i] = w_str[0][i] = w_str[1][i] = w_cla[i] = w_pno[i] = 0.0f;
    for (z = 0; z < ZONES; z++) {                    /* struck at an eighth of the string: every 8th overtone is missing */
        float f = 440.0f * fm_exp2f((float)((int32_t)(ZONE_LOW + 7u * z) - 69) / 12.0f);
        for (h = 1; h <= 40u && f * (float)h < 15000.0f; h++) {
            float at = fm_fabsf(fm_sinf(0.3926991f * (float)h)) / 0.3826834f, hz = f * (float)h;
            harmonic(w_bnj[z][1], h, 0.62f * at / ((float)h * fm_sqrtf((float)h)) * fm_expf(-(hz - f) / 1500.0f));
            if (h > 1u)
                harmonic(w_bnj[z][0], h, 0.40f * at / (float)h * fm_expf(-hz / 4200.0f));
        }
    }
    for (h = 1; h <= 12u; h++) {                     /* plucked at a fifth of it */
        float at = fm_fabsf(fm_sinf(0.6283185f * (float)h)) / 0.5877853f;
        harmonic(w_gtr[1], h, 0.66f * at / (float)(h * h));
        if (h > 1u)
            harmonic(w_gtr[0], h, 0.42f * at / (float)h);
    }
    for (h = 1; h <= 16u; h++)
        harmonic(w_str[0], h, 0.60f / (float)h * fm_expf(-0.09f * (float)h));
    for (h = 1; h <= 7u; h++)
        harmonic(w_str[1], h, 0.64f / (float)h * fm_expf(-0.22f * (float)h));
    for (h = 1; h <= 9u; h++)
        harmonic(w_cla, h, CLA[h - 1u]);
    for (h = 1; h <= 8u; h++)
        harmonic(w_pno, h, PNO[h - 1u]);
    for (i = 0; i < sizeof comb / sizeof(float); i++)
        ((float *)comb)[i] = 0.0f;
    for (i = 0; i < sizeof pass / sizeof(float); i++)
        ((float *)pass)[i] = 0.0f;
    for (i = 0; i < 4u; i++)
        comb_lp[i] = 0.0f, comb_at[i] = 0;
    pass_at[0][0] = pass_at[0][1] = pass_at[1][0] = pass_at[1][1] = 0;
    noise_seed = 1;
    for (i = 0; i < NVOICE; i++)
        voice[i].note = -1;
}
