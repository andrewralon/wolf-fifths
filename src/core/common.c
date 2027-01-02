/* SPDX-License-Identifier: MPL-2.0 */
#include "common.h"

const mode_info_t MODES[M_N] = {
    {"EXPLORE", "Chords and scales", 0x50BEFFu},
    {"LEARN", "Scales, steps and tunes", 0xFFE066u},
    {"CIRCLE", "Keys and their chords", 0xFFB040u},
    {"QUIZ", "Play it, or choose", 0x78DC82u},
    {"EAR", "Name what you hear", 0xC88CFFu},
    {"IDENTIFY", "Name what you play", 0xFF8296u},
    {"PROGRESS", "Every level, every key", 0x6EDCD2u},
    {"SETTINGS", "Level, sound and topics", 0xAAAAB4u},
};
const char *const TOPIC_NAME[T_N] = {"INTERVALS", "CHORDS", "SCALES", "KEY SIGNATURES", "CIRCLE", "CHORDS IN KEYS", "SCALE STEPS"};

const char SAID_RIGHT[] = "CORRECT", SAID_SHOWN[] = "THAT IS THE ANSWER", SAID_SLIP[] = "FOUND IT, WITH A SLIP",
           SAID_MISS[] = "NOT THAT ONE. KEEP GOING", SAID_PLAY[] = "ANY OCTAVE", SAID_UP[] = "UP FROM THE LIT KEY",
           SAID_AGAIN[] = "IT WILL COME BACK SOON", SAID_LISTEN[] = "LISTEN", SAID_NONE[] = "NO TOPIC OF THIS LEVEL IS ON";
const char SAID_HOLD[] = "HOLD SOME NOTES", SAID_LEARNED[] = "LEARNED", SAID_REVIEW[] = "REVIEW", SAID_NO_REVIEW[] = "NOTHING TO REVIEW YET",
           SAID_STREAK[] = "STREAK", SAID_BEST[] = "BEST", SAID_ALL[] = "ALL TOPICS", SAID_NEXT_LESSON[] = "NEXT LESSON", SAID_NEXT_KEY[] = "NEXT KEY",
           SAID_OVER[] = "START OVER", SAID_COMPLETE[] = "COMPLETE";
const char *const LEVEL_NAME[LEVEL_N] = {"BASICS", "IN THE KEY", "MORE CHORDS", "MODES", "ADVANCED"};
uint32_t score_rgb(uint32_t percent) { return percent >= 80u ? C_GOOD : percent >= 50u ? C_ROOT : C_BAD; }
uint32_t fill_rgb(uint32_t n, uint32_t all)
{
    uint32_t c = 0, i;
    if (!n || !all)
        return C_PANEL;
    n = n >= all ? 100u : 25u + 45u * n / all;      /* (a finished one stands out) */
    for (i = 0; i < 24u; i += 8u)
        c |= ((C_PANEL >> i & 255u) * (100u - n) + (C_GOOD >> i & 255u) * n) / 100u << i;
    return c;
}

const pun_t PUNS[PUN_N] = {
    {"HOWL-ELUJAH", {0, 0}}, {"PAWS FOR APPLAUSE", {0, 0}}, {"WOLFGANG WOULD BE PROUD", {0, 0}}, {"BACH AT THE MOON", {0, 0}},
    {"CLAW DEBUSSY", {0, 0}}, {"HOWL OF FAME", {0, 0}}, {"NO TREBLE AT ALL", {0, 0}}, {"FANG-TASTIC", {0, 0}},
    {"I'M YOUR BIGGEST FANG", {0, 0}}, {"FUR-TISSIMO", {0, 0}}, {"CUE THE FANG-FARE", {0, 0}}, {"LEADER OF THE PACHELBEL", {0, 0}},
    {"FUR ELISE", {"SEE WHAT I", "DID THERE?!"}}, {"THE BIG BAD WOLF", {0, 0}}, {"SHARP AS A FANG", {0, 0}},
    {"HUNGRY LIKE THE WOLF", {0, 0}}, {"TAKE A BOW-WOW", {0, 0}}, {"PAW-FECT PITCH", {0, 0}}, {"CLAIR DE LOUP", {0, 0}},
    {"MAGNUM O-PAWS", {0, 0}}, {"PETER AND THE WOOF", {0, 0}}, {"WHAT BIG EARS YOU HAVE", {0, 0}}, {"LITTLE RED RIDING HOOK", {0, 0}},
    {"FANGS FOR THE MELODIES", {0, 0}}, {"FANG-FARE", {0, 0}}, {"ONCE UPON A TUNE", {0, 0}}, {"THE BOY WHO CRIED WOLFGANG", {0, 0}},
    {"NO MUTTS, NO GLORY", {0, 0}}, {"THE FANGTOM OF THE OPERA", {0, 0}}, {"PAWSOME", {0, 0}},
    {"THE WELL-TEMPERED CLAWVIER", {0, 0}}, {"GRAND PAWS", {0, 0}}, {"THE FUR REAL BOOK", {0, 0}}, {"FURTUNATE SON", {0, 0}},
    {"CLAWSSICALLY TRAINED", {0, 0}}, {"FURMATA", {0, 0}}, {"A TAIL OF TWO KEYS", {0, 0}}, {"UNFURGETTABLE", {0, 0}},
    {"FURMIDABLE FIFTHS", {0, 0}}, {"IMPAWSIBLY GOOD EARS", {0, 0}}, {"MOVE OVER, PAWVAROTTI", {0, 0}},
    {"MISSION: IMPAWSIBLE", {0, 0}}, {"SUPAWSTAR", {0, 0}}, {"NO FANG, NO GAIN", {0, 0}},
};
const uint8_t FANFARE[FANFARE_N] = {55, 60, 64, 67, 72, 76, 79};
