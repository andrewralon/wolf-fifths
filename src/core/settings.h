/* SPDX-License-Identifier: MPL-2.0 */
/* The settings: one list for every version of the app. A platform draws the rows and saves the bytes. */
#pragma once
#include "common.h"
#include "flow.h"

#define SET_MAGIC 0x46495431u                       /* "FIT1" */
typedef struct {                                    /* saved. New fields go at the end; settings_load() fills them in */
    uint32_t magic;
    uint8_t level, sound, hints, topics;
    int8_t tonic;                                   /* the key: everywhere but in a quiz on random keys */
    uint8_t minor, in_key, spare;
    uint32_t learned;                               /* bit: a lesson finished */
} settings_t;
#define SETTINGS_OLD 8                              /* bytes, up to build 10 */

enum { SR_LEVEL, SR_SOUND, SR_KEYS, SR_HINTS, SR_TOPICS, SETTING_N = SR_TOPICS + T_N };     /* the rows */
void settings_defaults(settings_t *s);
int settings_load(settings_t *s, const void *saved, int bytes);     /* of this build or an older one; 0: defaults */
const char *setting_name(int row);
const char *setting_value(const settings_t *s, int row);
int setting_turn(settings_t *s, int row, int e);    /* 0: refused, one topic stays on */
int setting_next(settings_t *s, int row);             /* one button for all its values: past the last, the first */
int setting_switch(int row);                        /* only on or off, or one of two */
mkey_t settings_key(const settings_t *s);
void settings_set_key(settings_t *s, mkey_t k);
void settings_quiz(const settings_t *s, flow_t *f); /* after every change of them */
