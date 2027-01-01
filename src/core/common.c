/* SPDX-License-Identifier: MPL-2.0 */
#include "common.h"

const mode_info_t MODES[M_N] = {
    {"EXPLORE", "Chords and scales", 0x50BEFFu},
    {"LEARN", "Scales, steps and tunes", 0xFFE066u},
    {"CIRCLE", "Keys and their chords", 0xFFB040u},
    {"QUIZ", "Play it, or choose", 0x78DC82u},
    {"EAR", "Name what you hear", 0xC88CFFu},
    {"IDENTIFY", "Name what you play", 0xFF8296u},
    {"PROGRESS", "What to review", 0x6EDCD2u},
    {"SETTINGS", "Level, sound and topics", 0xAAAAB4u},
};
const char *const TOPIC_NAME[T_N] = {"INTERVALS", "CHORDS", "SCALES", "KEY SIGNATURES", "CIRCLE", "CHORDS IN KEYS", "SCALE STEPS"};

const char SAID_RIGHT[] = "CORRECT", SAID_SHOWN[] = "THAT IS THE ANSWER", SAID_SLIP[] = "FOUND IT, WITH A SLIP",
           SAID_MISS[] = "NOT THAT ONE. KEEP GOING", SAID_PLAY[] = "ANY OCTAVE", SAID_UP[] = "UP FROM THE LIT KEY",
           SAID_AGAIN[] = "IT WILL COME BACK SOON", SAID_LISTEN[] = "LISTEN", SAID_NONE[] = "NO EAR TOPICS ARE ON";
const char SAID_HOLD[] = "HOLD SOME NOTES", SAID_LEARNED[] = "LEARNED", SAID_REVIEW[] = "REVIEW", SAID_NO_REVIEW[] = "NOTHING TO REVIEW YET",
           SAID_STREAK[] = "STREAK", SAID_BEST[] = "BEST", SAID_ALL[] = "ALL TOPICS";
uint32_t score_rgb(uint32_t percent) { return percent >= 80u ? C_GOOD : percent >= 50u ? C_ROOT : C_BAD; }

const char *const PUNS[PUN_N] = {"HOWL-ELUJAH!", "PAWS FOR APPLAUSE", "WOLFGANG WOULD BE PROUD", "BACH AT THE MOON",
                                 "CLAW DEBUSSY!", "HOWL OF FAME", "NO TREBLE AT ALL", "FANG-TASTIC!"};
const uint8_t FANFARE[FANFARE_N] = {55, 60, 64, 67, 72, 76, 79};
