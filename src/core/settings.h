/* SPDX-License-Identifier: MPL-2.0 */
/* The settings: one list for every version of the app. A platform draws the rows and saves the bytes. */
#pragma once
#include "common.h"
#include "flow.h"

#define SET_MAGIC 0x46495431u                       /* "FIT1" */
typedef struct {                                    /* saved. New fields go at the end; settings_load() fills them in */
    uint32_t magic;
    uint8_t level, sound, touch, topics;            /* (touch: until 1.0.0 that byte was HINTS) */
    int8_t tonic;                                   /* the key: everywhere but in a quiz on random keys */
    uint8_t minor, in_key, since;                   /* since: 0 up to 1.0.0, which had no SCALE STEPS; 1 in 1.1.0, which had 3 levels; 2 */
    uint32_t learned;                               /* bit: a lesson finished */
    uint8_t lights, spare[3];                       /* how bright the dim lights are, 1 .. LIGHTS_N; new in 1.1.0 */
} settings_t;
#define SETTINGS_OLD 8                              /* bytes, up to build 10 */
#define SETTINGS_1_0 16                             /* and up to 1.0.0 */
#define LIGHTS_N 6

enum { SR_LEVEL, SR_SOUND, SR_TOUCH, SR_LIGHTS, SR_KEY, SR_KEYS, SR_TOPICS, SETTING_N = SR_TOPICS + T_N };     /* the rows */
void settings_defaults(settings_t *s);
int settings_load(settings_t *s, const void *saved, int bytes);     /* of this build or an older one; 0: defaults */
const char *setting_name(int row);
const char *setting_value(const settings_t *s, int row);        /* (until the next call) */
int setting_turn(settings_t *s, int row, int e);    /* 0: refused, one topic stays on */
int setting_next(settings_t *s, int row);           /* one button for all its values: past the last, the first. The key: major or minor */
int setting_asks(int row);                          /* after a change, for flow_changed(): ASKS_*. KEY: a quiz keeps its key, no platform changes it in one */
int setting_switch(int row);                        /* only on or off, or one of two */
mkey_t settings_key(const settings_t *s);
#define EVEN_VEL 96                                 /* how hard every note is, without TOUCH, and in the examples */
int settings_vel(const settings_t *s, int vel);     /* how hard a key that was hit this hard sounds */
void settings_set_key(settings_t *s, mkey_t k);
void settings_quiz(const settings_t *s, flow_t *f); /* after every change of them */
