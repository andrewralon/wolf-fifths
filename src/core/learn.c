/* SPDX-License-Identifier: MPL-2.0 */
/* The tunes are traditional, checked note by note against published notation, except the ones called "a phrase": those
 * are ours. Songs named in the tips are only named. A line fits the FM-1's screen (tests: expect learn_w). */
#include "learn.h"

const char *const LESSON_PAGE[LP_N] = {"WHAT IT IS", "THE SCALE", "A TUNE", "REMEMBER IT", "TRY IT"};

/* D C# B A G F# E D | A B C# D, in 1/16 */
static const beat_t JOY[] = {{12, 4}, {11, 3}, {9, 1}, {7, 6}, {5, 2}, {4, 4}, {2, 4}, {0, 6}, {7, 2}, {9, 6}, {9, 2}, {11, 6}, {11, 2}, {12, 10}};
static const beat_t AMAZING[] = {{-5, 2}, {0, 4}, {4, 1}, {0, 1}, {4, 4}, {2, 2}, {0, 4}, {-3, 2}, {-5, 4}, {-5, 2}, {0, 4}, {4, 1}, {0, 1},
                                 {4, 4}, {2, 2}, {7, 10}};
static const beat_t GOD_REST[] = {{0, 2}, {0, 2}, {7, 2}, {7, 2}, {5, 2}, {3, 2}, {2, 2}, {0, 2}, {-2, 2}, {0, 2}, {2, 2}, {3, 2}, {5, 2}, {7, 6}};
static const beat_t COUNTY[] = {{-5, 1}, {-2, 1}, {0, 2}, {0, 1}, {0, 1}, {-2, 1}, {0, 1}, {3, 2}, {3, 1}, {5, 1}, {3, 1}, {5, 1}, {7, 1}, {5, 1},
                                {3, 1}, {0, 2}, {-5, 1}, {-2, 1}, {0, 1}, {-2, 1}, {-2, 1}, {-5, 1}, {-2, 1}, {0, 2}, {0, 1}, {0, 1}, {-2, 1}, {0, 1},
                                {3, 1}, {0, 1}, {3, 1}, {5, 2}, {5, 1}, {7, 1}, {5, 1}, {3, 1}, {0, 2}, {-2, 1}, {0, 4}};
static const beat_t SAILOR[] = {{7, 2}, {7, 1}, {7, 1}, {7, 2}, {7, 1}, {7, 1}, {7, 2}, {0, 2}, {3, 2}, {7, 2}, {5, 2}, {5, 1}, {5, 1}, {5, 2}, {5, 1},
                                {5, 1}, {5, 2}, {-2, 2}, {2, 2}, {5, 2}, {7, 2}, {7, 1}, {7, 1}, {7, 2}, {7, 1}, {7, 1}, {7, 2}, {9, 2}, {10, 2}, {12, 2},
                                {10, 2}, {7, 2}, {5, 2}, {2, 2}, {0, 4}, {0, 4}};
static const beat_t CLARK[] = {{7, 2}, {9, 2}, {10, 2}, {9, 2}, {7, 2}, {5, 2}, {4, 2}, {0, 2}, {7, 2}, {9, 2}, {10, 2}, {9, 2}, {7, 8},
                               {7, 2}, {9, 2}, {10, 2}, {9, 2}, {7, 2}, {5, 2}, {4, 4}, {0, 1}, {2, 1}, {4, 1}, {0, 1}, {2, 2}, {-2, 2}, {0, 6}};
static const beat_t COVENTRY[] = {{0, 2}, {0, 2}, {-1, 2}, {0, 4}, {3, 2}, {2, 4}, {0, 2}, {-1, 6}, {0, 2}, {2, 2}, {3, 2}, {5, 2}, {2, 4}, {0, 6}};
static const beat_t SLEEVES[] = {{0, 2}, {3, 4}, {5, 2}, {7, 3}, {9, 1}, {7, 2}, {5, 4}, {2, 2}, {-2, 3}, {0, 1}, {2, 2}, {3, 3}, {2, 1}, {0, 2},
                                 {-1, 3}, {-3, 1}, {-1, 2}, {0, 8}};
static const beat_t BLUES_P[] = {{0, 2}, {3, 1}, {5, 2}, {6, 1}, {7, 2}, {REST, 1}, {10, 2}, {7, 1}, {6, 2}, {5, 1}, {3, 2}, {0, 4}};
static const beat_t PHRYGIAN_P[] = {{0, 4}, {1, 2}, {0, 2}, {3, 2}, {1, 2}, {0, 4}, {7, 4}, {8, 2}, {7, 2}, {5, 2}, {3, 2}, {1, 4}, {0, 6}};
static const beat_t LYDIAN_P[] = {{0, 2}, {4, 2}, {6, 3}, {7, 5}, {9, 2}, {7, 2}, {6, 2}, {4, 2}, {2, 4}, {6, 2}, {7, 2}, {11, 2}, {12, 6}};
static const beat_t LOCRIAN_P[] = {{0, 3}, {0, 1}, {1, 2}, {0, 2}, {6, 4}, {5, 2}, {3, 2}, {1, 2}, {3, 2}, {1, 2}, {0, 6}};
static const beat_t WHOLE_P[] = {{12, 1}, {10, 1}, {8, 1}, {6, 1}, {4, 4}, {0, 2}, {2, 2}, {4, 2}, {6, 2}, {8, 2}, {10, 2}, {12, 6}};
static const beat_t DIM_P[] = {{0, 1}, {2, 1}, {3, 2}, {3, 1}, {5, 1}, {6, 2}, {6, 1}, {8, 1}, {9, 2}, {9, 1}, {11, 1}, {12, 2}, {9, 2}, {6, 2}, {3, 2}, {0, 6}};
#define T(b) b, (uint8_t)(sizeof b / sizeof b[0])

const lesson_t LESSONS[] = {
    {"MAJOR (IONIAN)", "JOY TO THE WORLD",
     {"The plain do-re-mi, and the scale", "every other one is measured by.", "Whole steps, with a half step", "after the 3rd and after the 7th."},
     {"The white keys from C to C.", "Joy to the World opens straight", "down it, from 8 to 1.", "The 7th leans up into the 8th."}, T(JOY), 130},
    {"MINOR (AEOLIAN)", "GOD REST YE MERRY",
     {"Natural minor: darker than major.", "Its 3rd, 6th and 7th are a half", "step lower than in major."},
     {"The white keys from A to A.", "The same notes as the major scale", "3 half steps up: its relative.", "A minor and C major are a pair."}, T(GOD_REST), 200},
    {"MAJOR PENTATONIC", "AMAZING GRACE",
     {"Major without its 4th and 7th:", "five notes, and no half steps.", "Nothing in it clashes."},
     {"The black keys from F#.", "Amazing Grace and Auld Lang Syne", "use only these five notes.", "Someone to Watch Over Me climbs", "it where the chorus begins."}, T(AMAZING), 210},
    {"MINOR PENTATONIC", "STAR OF THE COUNTY DOWN",
     {"Natural minor without its 2nd", "and 6th. The home of rock and", "blues solos."},
     {"The black keys from D#.", "A guitar's open strings are", "E minor pentatonic.", "Same notes as the major one,", "3 half steps up."}, T(COUNTY), 190},
    {"DORIAN", "DRUNKEN SAILOR",
     {"Minor, but with a raised 6th.", "Brighter than natural minor:", "still sad, but it can dance."},
     {"The white keys from D to D.", "Also in Scarborough Fair, and", "So What by Miles Davis.", "Listen for the major 6th over", "a minor 3rd."}, T(SAILOR), 130},
    {"MIXOLYDIAN", "OLD JOE CLARK",
     {"Major, but with a lowered 7th.", "It sounds relaxed: the 7th no", "longer pulls up to the 8th."},
     {"The white keys from G to G.", "Norwegian Wood by the Beatles.", "Fiddle tunes, bagpipes and rock", "love it."}, T(CLARK), 120},
    {"HARMONIC MINOR", "COVENTRY CAROL",
     {"Natural minor with a raised 7th.", "The raised 7th pulls home, and", "makes the chord on the 5th major."},
     {"The scale has a wide gap: 3 half", "steps between its 6th and 7th.", "It is why the V chord of A minor", "is E, not Em."}, T(COVENTRY), 170},
    {"BLUES", "A PHRASE IN BLUES",
     {"Minor pentatonic with one more", "note between its 4th and 5th:", "the blue note."},
     {"The blue note is a tritone from", "home. Slide through it, don't", "stay on it.", "Everything else is the minor", "pentatonic you know."}, T(BLUES_P), 170},
    {"PHRYGIAN", "A PHRASE IN PHRYGIAN",
     {"Natural minor with a lowered 2nd.", "Dark and tense: home has a note", "right above it."},
     {"The white keys from E to E.", "Listen for the half step at the", "very start.", "Wherever I May Roam by Metallica."}, T(PHRYGIAN_P), 170},
    {"LYDIAN", "A PHRASE IN LYDIAN",
     {"Major with a raised 4th.", "Bright and floating: the raised", "4th leans up to the 5th."},
     {"The white keys from F to F.", "It starts with three whole steps.", "Many Polish mazurkas, and Blue", "Jay Way by the Beatles."}, T(LYDIAN_P), 170},
    {"LOCRIAN", "A PHRASE IN LOCRIAN",
     {"Natural minor with a lowered 2nd", "and a lowered 5th. Its own chord", "is diminished, so it never rests."},
     {"The white keys from B to B.", "Rare. The bass of Army of Me by", "Bjork is the famous one."}, T(LOCRIAN_P), 170},
    {"MELODIC MINOR", "GREENSLEEVES, THE END",
     {"Minor with a raised 6th and 7th:", "smoother on the way up than", "harmonic minor. Going down, many", "tunes use natural minor instead."},
     {"Major with a lowered 3rd.", "Greensleeves does both: the low", "7th in the middle, the raised", "6th and 7th to end."}, T(SLEEVES), 170},
    {"WHOLE TONE", "A PHRASE IN WHOLE TONES",
     {"Six notes, all a whole step", "apart. With no half step, no", "note sounds like home."},
     {"There are only two of them:", "this one, and the other keys.", "The sound of a dream in films.", "Debussy used it a lot."}, T(WHOLE_P), 170},
    {"DIMINISHED (W-H)", "A PHRASE IN DIMINISHED",
     {"Eight notes: a whole step, a half", "step, and over again."},
     {"There are only three of them.", "Any phrase can move up 3 half", "steps and stay in the scale.", "Jazz, Rimsky-Korsakov and", "Stravinsky."}, T(DIM_P), 170},
};
const int LESSON_N = (int)(sizeof LESSONS / sizeof LESSONS[0]);

int tune_notes(const lesson_t *l, note_t tonic, sound_t out[PLAY_MAX])
{
    int i, n = 0, t = 0, lo = 0, hi = 0, base;
    for (i = 0; i < l->n; i++)
        if (l->beats[i].semi != REST) {
            lo = l->beats[i].semi < lo ? l->beats[i].semi : lo;
            hi = l->beats[i].semi > hi ? l->beats[i].semi : hi;
        }
    base = 48 + note_pc(tonic);
    while (base + lo < 53)
        base += 12;
    for (i = 0; i < l->n && n < PLAY_MAX; i++) {
        int ms = l->beats[i].len * l->unit;
        if (l->beats[i].semi != REST) {
            out[n].note = (uint8_t)(base + l->beats[i].semi);
            out[n].at = (uint16_t)t;
            out[n++].len = (uint16_t)(ms - (ms > 80 ? 30 : 10));
        }
        t += ms;
    }
    return n;
}

const char *const *lesson_lines(const lesson_t *l, int page)
{
    static const char *const TRY[LESSON_LINES] = {"Play it, then spot it.", "Four questions about this scale."}, *const NONE[LESSON_LINES] = {0};
    return page == LP_WHAT ? l->what : page == LP_TIPS ? l->tips : page == LP_TRY ? TRY : NONE;
}
