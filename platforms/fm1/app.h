/* SPDX-License-Identifier: MPL-2.0 */
/* Wolf Fifths: a music theory trainer for the FM-1, on fm1-base. This is the app's half of the contract with the platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "WOLF FIFTHS"
#define APP_VERSION "1.1.0"                         /* shown in SETTINGS */
#define APP_SPLASH_RGB RGB(255, 176, 64)
#define APP_SPLASH                       /* the logo, instead of the name alone */
#define APP_OVERLOAD                     /* let a note go rather than stutter */
#define APP_BLOCK 256u
#define APP_DIM_LEVELS                   /* the dim lights, as bright as the setting says */
#define APP_TOUCH                        /* velocity from the keys */

/* the store: a pair of 4 KiB sectors each. The panel calibration stays where fm1-base's firmwares keep it */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_PROGRESS, OBJ_NOBJ };
#define APP_STORE_MAP {0xDA000u, 0xDC000u, 0xD8000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_splash(void);
void app_overload(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
