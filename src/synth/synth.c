/* SPDX-License-Identifier: MPL-2.0 */
/* A small synth: ten voices, eleven sounds. The main loop queues notes; everything else runs in the audio interrupt. */
#define NVOICE 10
#define SINE_N 2048u
static float sine[SINE_N] PLAT_POOL;
static const char *const SOUND_NAME[] = {"E.PIANO", "ORGAN", "PAD", "PLUCK", "STRINGS", "BRASS", "FLUTE", "PIANO",
                                         "MUSIC BOX", "VIBRAPHONE", "CLARINET"};
enum { S_EPIANO, S_ORGAN, S_PAD, S_PLUCK, S_STRINGS, S_BRASS, S_FLUTE, S_PIANO, S_BOX, S_VIBES, S_CLARINET, NSOUND };
/* one cycle each, eight harmonics: strings, piano, clarinet */
static float wave_str[SINE_N] PLAT_POOL, wave_pno[SINE_N] PLAT_POOL, wave_cla[SINE_N] PLAT_POOL;
/* per sample: the envelope's rise and fall, what is left of the modulation; per block: of the level (1: sustained) */
static const struct { float rise, fall, mod, amp; } SOUND[NSOUND] = {
    {0.006f, 0.0006f, 0.99996f, 0.9965f}, {0.006f, 0.0006f, 1.0f, 1.0f},   {0.0003f, 0.0006f, 1.0f, 1.0f},
    {0.006f, 0.0006f, 0.99985f, 0.990f},  {0.0007f, 0.0004f, 1.0f, 1.0f},  {0.0012f, 0.0010f, 1.0f, 1.0f},
    {0.0015f, 0.0010f, 1.0f, 1.0f},       {0.020f, 0.0007f, 0.99990f, 0.9965f}, {0.030f, 0.0004f, 0.99980f, 0.9950f},
    {0.012f, 0.0003f, 0.99975f, 0.9980f}, {0.0016f, 0.0012f, 1.0f, 1.0f},
};

typedef struct {
    int16_t note;                        /* -1: free */
    uint8_t held, sound;
    uint32_t ph, ph2, inc, inc2, age;
    float amp, env, mod;                 /* velocity; the envelope; the modulation's own decay */
} voice_t;
static voice_t voice[NVOICE];
static uint32_t voice_age;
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

static void voice_on(int32_t note, uint32_t vel)     /* audio interrupt */
{
    voice_t *v = 0;
    uint32_t i;
    float f;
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
    if (v->note < 0)
        v->ph = v->ph2 = 0, v->env = 0.0f;
    v->note = (int16_t)note;
    v->held = 1;
    v->sound = synth_sound;
    v->age = ++voice_age;
    v->inc = (uint32_t)(f * 97391.549f);             /* 2^32 / 44100 */
    v->inc2 = v->sound == S_PAD ? v->inc + v->inc / 300u : v->sound == S_PLUCK ? v->inc * 2u : v->inc;
    if (v->sound == S_STRINGS) {                     /* two, as far above the pitch as below it */
        v->inc2 = v->inc + v->inc / 700u;
        v->inc -= v->inc / 700u;
    } else if (v->sound == S_FLUTE) {
        v->inc2 = 487000u;                           /* the vibrato: 5 Hz */
    } else if (v->sound == S_VIBES) {
        v->inc2 = 535000u;                           /* the tremolo: 5.5 Hz */
    } else if (v->sound == S_PIANO) {                /* two strings, a slow beat apart */
        v->inc2 = v->inc + 39000u;
    }
    v->amp = 0.10f + 0.10f * (float)vel / 127.0f;
    v->mod = v->sound == S_PLUCK ? 0.30f : v->sound == S_PIANO ? 0.35f + (float)vel / 180.0f : v->sound == S_BOX ? 0.6f : v->sound == S_VIBES ? 0.3f : 0.18f * (0.4f + (float)vel / 180.0f);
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
static float mixbuf[APP_BLOCK];
static void synth_render(int32_t *lr, uint32_t n, uint32_t master)
{
    uint32_t i, k;
    float gain = (float)master / 4096.0f * 8000000.0f;
    for (i = 0; i < n; i++)
        mixbuf[i] = 0.0f;
    for (k = 0; k < NVOICE; k++) {
        voice_t *v = &voice[k];
        float env = v->env, mod = v->mod, to, rate, md;
        if (v->note < 0)
            continue;
        /* the envelope glides to its target: 1 while held (or a slow decay to 0), 0 released */
        to = v->held ? 1.0f : 0.0f;
        rate = v->held ? SOUND[v->sound].rise : SOUND[v->sound].fall;
        md = SOUND[v->sound].mod;
        for (i = 0; i < n; i++) {
            float s;
            env += (to - env) * rate;
            v->ph += v->inc;
            v->ph2 += v->inc2;
            if (v->sound == S_ORGAN) {
                s = 0.6f * SIN(v->ph) + 0.3f * SIN(v->ph * 2u) + 0.15f * SIN(v->ph * 3u);
            } else if (v->sound == S_PAD) {
                s = 0.5f * (SIN(v->ph) + SIN(v->ph2)) + 0.12f * SIN(v->ph * 3u);
            } else if (v->sound == S_STRINGS) {
                s = 0.55f * (wave_str[v->ph >> 21] + wave_str[v->ph2 >> 21]);
            } else if (v->sound == S_BRASS) {        /* brighter as it swells */
                s = 0.85f * SIN(v->ph + (uint32_t)(int32_t)(SIN(v->ph) * env * env * 1.2e9f));
            } else if (v->sound == S_FLUTE) {
                uint32_t p = v->ph + (uint32_t)(int32_t)(SIN(v->ph2) * 1.6e8f);
                s = 0.78f * SIN(p) + 0.12f * SIN(p * 2u);
            } else if (v->sound == S_PIANO) {        /* the hammer's brightness goes first */
                mod *= md;
                s = 0.50f * SIN(v->ph) + 0.18f * SIN(v->ph2)
                    + (0.12f + 0.5f * mod) * (1.4f * wave_pno[v->ph >> 21] + 0.5f * wave_pno[v->ph2 >> 21]);
            } else if (v->sound == S_VIBES) {
                mod *= md;
                s = (SIN(v->ph) + mod * SIN(v->ph * 4u)) * (0.85f + 0.2f * SIN(v->ph2));
            } else if (v->sound == S_CLARINET) {
                s = wave_cla[v->ph >> 21];
            } else if (v->sound == S_BOX) {
                mod *= md;
                s = SIN(v->ph) + mod * SIN(v->ph * 4u);
            } else {
                mod *= md;
                s = SIN(v->ph + (uint32_t)(int32_t)(SIN(v->ph2) * mod * 2147483000.0f));
            }
            mixbuf[i] += s * env * v->amp;
        }
        v->amp *= SOUND[v->sound].amp;               /* struck ones die away while held, too */
        if ((!v->held && env < 0.0005f) || v->amp < 0.0005f) {
            v->note = -1;
            env = 0.0f;
        }
        v->env = env;
        v->mod = mod;
    }
    for (i = 0; i < n; i++) {
        float x = fm_clampf(mixbuf[i], -1.5f, 1.5f);
        gain_now += (gain - gain_now) * 0.004f;
        x = x - x * x * x * 0.148148f;               /* bends into 1.0 at 1.5: many notes at once do not clip */
        lr[2 * i] = lr[2 * i + 1] = (int32_t)(x * gain_now);
    }
}

static void synth_init(void)
{
    static const float PNO[8] = {0.30f, 0.45f, 0.28f, 0.22f, 0.14f, 0.10f, 0.05f, 0.04f};
    static const float CLA[8] = {0.75f, 0.02f, 0.34f, 0.03f, 0.17f, 0.04f, 0.09f, 0.03f};
    uint32_t i, h;
    for (i = 0; i < SINE_N; i++)
        sine[i] = fm_sinf(6.2831853f * (float)i / (float)SINE_N);
    for (i = 0; i < SINE_N; i++) {
        wave_str[i] = wave_pno[i] = wave_cla[i] = 0.0f;
        for (h = 1; h <= 8u; h++) {
            wave_str[i] += 0.62f / (float)h * sine[i * h % SINE_N];
            wave_pno[i] += PNO[h - 1u] * sine[i * h % SINE_N];
            wave_cla[i] += CLA[h - 1u] * sine[i * h % SINE_N];
        }
    }
    for (i = 0; i < NVOICE; i++)
        voice[i].note = -1;
}
