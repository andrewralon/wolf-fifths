/* SPDX-License-Identifier: MPL-2.0 */
/* (Included after the synth, whose sounds it lists.) */
#include "settings.h"

void settings_defaults(settings_t *s)
{
    s->magic = SET_MAGIC;
    s->level = 1;
    s->sound = SOUND_ORDER[0];
    s->touch = 1;
    s->topics = (1u << T_N) - 1u;
    s->tonic = 0;
    s->minor = s->in_key = 0;
    s->since = 2;
    s->learned = 0;
    s->lights = LIGHTS_N;
    s->spare[0] = s->spare[1] = s->spare[2] = 0;
}
int settings_load(settings_t *s, const void *saved, int bytes)
{
    int i;
    settings_defaults(s);
    if (bytes == SETTINGS_OLD || bytes == SETTINGS_1_0 || bytes == (int)sizeof *s) {      /* the old ones are the first bytes */
        for (i = 0; i < bytes; i++)
            ((uint8_t *)s)[i] = ((const uint8_t *)saved)[i];
        if (bytes == SETTINGS_OLD || !s->since)                  /* the new topic is on */
            s->topics |= 1u << T_STEPS, s->touch = 1;
        if (bytes == SETTINGS_OLD || s->since < 2)               /* three levels: now they are 1, 3 and 5 */
            s->level = (uint8_t)(s->level ? 2 * s->level - 1 : 0);
        s->since = 2;
        if (s->magic == SET_MAGIC && s->level >= 1 && s->level <= LEVEL_N && s->sound < NSOUND && s->touch < 2 && s->topics
            && !(s->topics >> T_N) && s->in_key < 2 && s->lights >= 1 && s->lights <= LIGHTS_N && key_ok(settings_key(s)))
            return 1;
        settings_defaults(s);
    }
    return 0;
}

const char *setting_name(int row)
{
    static const char *const NAME[SR_TOPICS] = {"LEVEL", "SOUND", "TOUCH", "DIM LIGHTS", "KEY", "QUIZ KEYS"};
    return row < SR_TOPICS ? NAME[row] : TOPIC_NAME[row - SR_TOPICS];
}
const char *setting_value(const settings_t *s, int row)
{
    static const char *const NUMBER[LIGHTS_N + 1] = {"", "1", "2", "3", "4", "5", "6"};
    static char k[16];
    if (row == SR_KEY) {
        key_name(settings_key(s), k);
        return k;
    }
    if (row == SR_TOUCH)
        return s->touch ? "SOFT TO LOUD" : "ALL THE SAME";
    if (row == SR_LIGHTS)
        return NUMBER[s->lights];
    return row == SR_LEVEL ? NUMBER[s->level] : row == SR_SOUND ? SOUND_NAME[s->sound] : row == SR_KEYS ? s->in_key ? "MY KEY" : "RANDOM"
           : (s->topics >> (row - SR_TOPICS) & 1) ? "ON" : "OFF";
}
int setting_turn(settings_t *s, int row, int e)
{
    if (row == SR_LEVEL) {
        s->level = (uint8_t)(s->level + e < 1 ? 1 : s->level + e > LEVEL_N ? LEVEL_N : s->level + e);
    } else if (row == SR_LIGHTS) {
        s->lights = (uint8_t)(s->lights + e < 1 ? 1 : s->lights + e > LIGHTS_N ? LIGHTS_N : s->lights + e);
    } else if (row == SR_SOUND) {
        s->sound = sound_next(s->sound, e);
    } else if (row == SR_KEYS) {
        s->in_key ^= 1u;
    } else if (row == SR_TOUCH) {
        s->touch ^= 1u;
    } else if (row == SR_KEY) {
        settings_set_key(s, key_up(settings_key(s), e));
    } else {
        uint8_t t = (uint8_t)(s->topics ^ 1u << (row - SR_TOPICS));
        if (!t)
            return 0;
        s->topics = t;
    }
    return 1;
}
int setting_next(settings_t *s, int row)
{
    if (row == SR_KEY) {
        settings_set_key(s, key_parallel(settings_key(s)));
        return 1;
    }
    return setting_turn(s, row, row == SR_LEVEL && s->level == LEVEL_N ? 1 - LEVEL_N : row == SR_LIGHTS && s->lights == LIGHTS_N ? 1 - LIGHTS_N : 1);
}
int setting_asks(int row) 
{
    return row == SR_KEYS ? ASKS_NEXT : row == SR_KEY || row == SR_SOUND || row == SR_TOUCH || row == SR_LIGHTS 
           ? ASKS_NOT : ASKS_NEW;
}
int setting_switch(int row) { return row != SR_LEVEL && row != SR_SOUND && row != SR_LIGHTS && row != SR_KEY; }
mkey_t settings_key(const settings_t *s) { mkey_t k; k.tonic = s->tonic; k.minor = s->minor; return k; }
int settings_vel(const settings_t *s, int vel) { return s->touch ? vel : EVEN_VEL; }
void settings_set_key(settings_t *s, mkey_t k) { k = key_near(k); s->tonic = k.tonic; s->minor = k.minor; }
void settings_quiz(const settings_t *s, flow_t *f)
{
    f->level = s->level;
    f->topics = s->topics;
    f->in_key = s->in_key;
    f->key = settings_key(s);
}
