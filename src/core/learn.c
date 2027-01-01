/* SPDX-License-Identifier: MPL-2.0 */
/* The tunes are traditional or by composers long dead (Beethoven, Bach, Luther), checked note by note against published
 * notation, except the ones called "a phrase": those are ours. Songs named in the tips are only named. A line fits the FM-1's screen (tests: expect learn_w). */
#include "learn.h"

const char *const LESSON_PAGE[LP_N] = {"WHAT IT IS", "THE SCALE", "ITS STEPS", "A TUNE", "REMEMBER IT", "TRY IT"};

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
static const beat_t ODE[] = {{4, 2}, {4, 2}, {5, 2}, {7, 2}, {7, 2}, {5, 2}, {4, 2}, {2, 2}, {0, 2}, {0, 2}, {2, 2}, {4, 2}, {4, 3}, {2, 1}, {2, 4},
                             {4, 2}, {4, 2}, {5, 2}, {7, 2}, {7, 2}, {5, 2}, {4, 2}, {2, 2}, {0, 2}, {0, 2}, {2, 2}, {4, 2}, {2, 3}, {0, 1}, {0, 4}};
static const beat_t AULD[] = {{-5, 2}, {0, 3}, {0, 1}, {0, 2}, {4, 2}, {2, 3}, {0, 1}, {2, 2}, {4, 1}, {2, 1}, {0, 3}, {0, 1}, {4, 2}, {7, 2}, {9, 6},
                              {9, 2}, {7, 3}, {4, 1}, {4, 2}, {0, 2}, {2, 3}, {0, 1}, {2, 2}, {4, 1}, {2, 1}, {0, 3}, {-3, 1}, {-3, 2}, {-5, 2}, {0, 6}};
static const beat_t EMMANUEL[] = {{0, 1}, {3, 1}, {7, 1}, {7, 1}, {7, 1}, {5, 1}, {8, 1}, {7, 1}, {5, 1}, {3, 3}, {5, 1}, {7, 1}, {3, 1}, {0, 1}, {3, 1},
                                  {5, 1}, {2, 1}, {0, 1}, {-2, 1}, {0, 3}};
static const beat_t FAIR[] = {{0, 4}, {0, 2}, {7, 4}, {7, 2}, {2, 3}, {3, 1}, {2, 2}, {0, 6}, {0, 2}, {7, 2}, {10, 2}, {12, 4}, {10, 2}, {7, 2}, {9, 2},
                              {5, 2}, {7, 6}, {7, 4}, {12, 2}, {12, 4}, {12, 2}, {10, 4}, {7, 2}, {7, 2}, {5, 2}, {3, 2}, {2, 2}, {-2, 10},
                              {0, 4}, {7, 2}, {5, 4}, {3, 2}, {2, 2}, {0, 2}, {-2, 2}, {0, 6}};
static const beat_t KITCHEN[] = {{12, 4}, {10, 4}, {7, 1}, {9, 1}, {7, 1}, {5, 1}, {4, 2}, {4, 1}, {5, 1}, {7, 2}, {7, 1}, {9, 1}, {10, 1}, {12, 1},
                                 {14, 1}, {12, 1}, {10, 2}, {7, 2}, {7, 4}, {12, 2}, {12, 1}, {9, 1}, {10, 1}, {12, 1}, {10, 1}, {9, 1},
                                 {7, 1}, {9, 1}, {7, 1}, {5, 1}, {4, 2}, {4, 1}, {2, 1}, {0, 1}, {2, 1}, {4, 1}, {5, 1}, {7, 1}, {9, 1}, {7, 1}, {5, 1},
                                 {4, 2}, {0, 2}, {0, 4}};
static const beat_t MOSES[] = {{-5, 2}, {3, 2}, {3, 2}, {2, 2}, {2, 2}, {3, 2}, {3, 2}, {0, 4}, {-5, 2}, {-5, 2}, {-1, 1}, {-1, 3}, {0, 4}, {REST, 2},
                               {-5, 2}, {3, 2}, {3, 2}, {2, 2}, {2, 2}, {3, 2}, {3, 2}, {0, 4}, {-5, 2}, {-5, 2}, {-1, 1}, {-1, 3}, {0, 8}};
static const beat_t BOURREE[] = {{0, 1}, {2, 1}, {3, 2}, {2, 1}, {0, 1}, {-1, 2}, {0, 1}, {2, 1}, {-5, 2}, {-3, 1}, {-1, 1}, {0, 2}, {-2, 1}, {-4, 1},
                                 {-5, 2}, {-7, 1}, {-9, 1}, {-10, 2}, {-9, 1}, {-7, 1}, {-5, 1}, {-7, 1}, {-9, 1}, {-10, 1}, {-12, 4}};
static const beat_t TIEFER[] = {{7, 4}, {0, 2}, {7, 2}, {8, 2}, {7, 1}, {5, 1}, {3, 2}, {5, 2}, {7, 4}, {7, 4}, {8, 2}, {10, 2}, {8, 1}, {7, 1}, {5, 2},
                                {3, 2}, {1, 2}, {0, 4}};
static const beat_t BLUES_2[] = {{12, 2}, {10, 1}, {12, 2}, {10, 1}, {7, 2}, {5, 1}, {6, 2}, {5, 1}, {3, 2}, {0, 1}, {-2, 2}, {0, 1}, {3, 2}, {0, 4}};
static const beat_t LYDIAN_2[] = {{7, 3}, {6, 1}, {4, 2}, {6, 2}, {7, 2}, {2, 4}, {4, 3}, {6, 1}, {9, 2}, {11, 2}, {7, 2}, {6, 2}, {4, 2}, {2, 2}, {0, 6}};
static const beat_t LOCRIAN_2[] = {{0, 2}, {3, 2}, {6, 2}, {8, 2}, {6, 4}, {5, 2}, {3, 2}, {10, 4}, {8, 2}, {6, 2}, {3, 2}, {1, 2}, {0, 6}};
static const beat_t WHOLE_2[] = {{0, 2}, {4, 2}, {2, 2}, {6, 2}, {4, 2}, {8, 2}, {6, 4}, {10, 2}, {6, 2}, {8, 2}, {4, 2}, {2, 2}, {0, 6}};
static const beat_t DIM_2[] = {{12, 1}, {11, 1}, {9, 2}, {9, 1}, {8, 1}, {6, 2}, {6, 1}, {5, 1}, {3, 2}, {3, 1}, {2, 1}, {0, 2}, {3, 2}, {6, 2}, {9, 2}, {12, 6}};
static const beat_t FRERE[] = {{0, 2}, {2, 2}, {4, 2}, {0, 2}, {0, 2}, {2, 2}, {4, 2}, {0, 2}, {4, 2}, {5, 2}, {7, 4}, {4, 2}, {5, 2}, {7, 4},
                               {7, 1}, {9, 1}, {7, 1}, {5, 1}, {4, 2}, {0, 2}, {7, 1}, {9, 1}, {7, 1}, {5, 1}, {4, 2}, {0, 2},
                               {0, 2}, {-5, 2}, {0, 4}, {0, 2}, {-5, 2}, {0, 4}};
static const beat_t SWING[] = {{4, 4}, {0, 8}, {4, 4}, {0, 8}, {0, 2}, {-3, 3}, {-5, 3}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {4, 2}, {4, 2}, {7, 4}, {7, 16},
                               {9, 2}, {7, 2}, {4, 8}, {7, 4}, {0, 8}, {0, 2}, {-3, 3}, {-5, 3}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {4, 2}, {4, 2}, {2, 4}, {0, 12}};
static const beat_t WAYFARING[] = {{0, 2}, {0, 2}, {7, 2}, {7, 10}, {3, 2}, {5, 2}, {3, 3}, {0, 2}, {0, 5}, {REST, 3}, {0, 1}, {0, 2}, {7, 2}, {REST, 2},
                                   {5, 8}, {0, 2}, {3, 1}, {5, 1}, {7, 2}, {7, 8}, {REST, 2}, {0, 2}, {0, 1}, {7, 2}, {5, 11}, {3, 3}, {0, 2}, {-2, 2}, {0, 6}};
#define T(b) b, (uint8_t)(sizeof b / sizeof b[0])

const lesson_t LESSONS[] = {
    {"MAJOR (IONIAN)",
     {"The plain do-re-mi, and the scale", "every other one is measured by.", "Whole steps, with a half step", "after the 3rd and after the 7th."},
     {"W: a whole step, two keys up.", "H: a half step, the very next key.", "Learn this one by heart: with it you", "can play major from any note."},
     {"The white keys from C to C.", "Joy to the World opens straight", "down it, from 8 to 1.", "The 7th leans up into the 8th."},
     {{"JOY TO THE WORLD", T(JOY), 130}, {"ODE TO JOY", T(ODE), 190}, {"FRERE JACQUES", T(FRERE), 230}}},
    {"MINOR (AEOLIAN)",
     {"Natural minor: darker than major.", "Its 3rd, 6th and 7th are a half", "step lower than in major."},
     {"The major steps, begun on the 6th:", "from A, the white keys of C major.", "The half steps come after the", "2nd and after the 5th."},
     {"The white keys from A to A.", "The same notes as the major scale", "3 half steps up: its relative.", "A minor and C major are a pair."},
     {{"GOD REST YE MERRY", T(GOD_REST), 200}, {"O COME, O COME, EMMANUEL", T(EMMANUEL), 420}}},
    {"MAJOR PENTATONIC",
     {"Major without its 4th and 7th:", "five notes, and no half steps.", "Nothing in it clashes."},
     {"W+H is three half steps.", "The gaps are where major has", "its 4th and its 7th."},
     {"The black keys from F#.", "Amazing Grace and Auld Lang Syne", "use only these five notes.", "Someone to Watch Over Me climbs", "it where the chorus begins."},
     {{"AMAZING GRACE", T(AMAZING), 210}, {"AULD LANG SYNE", T(AULD), 210}, {"SWING LOW, SWEET CHARIOT", T(SWING), 120}}},
    {"MINOR PENTATONIC",
     {"Natural minor without its 2nd", "and 6th. The home of rock and", "blues solos."},
     {"W+H is three half steps.", "The major pentatonic's steps,", "begun on its last note."},
     {"The black keys from D#.", "A guitar's open strings are", "E minor pentatonic.", "Same notes as the major one,", "3 half steps up."},
     {{"STAR OF THE COUNTY DOWN", T(COUNTY), 190}, {"WAYFARING STRANGER", T(WAYFARING), 200}}},
    {"DORIAN",
     {"Minor, but with a raised 6th.", "Brighter than natural minor:", "still sad, but it can dance."},
     {"The major steps, begun on the 2nd:", "the first W moves to the end.", "The same read backwards."},
     {"The white keys from D to D.", "Also in Scarborough Fair, and", "So What by Miles Davis.", "Listen for the major 6th over", "a minor 3rd."},
     {{"DRUNKEN SAILOR", T(SAILOR), 130}, {"SCARBOROUGH FAIR", T(FAIR), 190}}},
    {"MIXOLYDIAN",
     {"Major, but with a lowered 7th.", "It sounds relaxed: the 7th no", "longer pulls up to the 8th."},
     {"The major steps, begun on the 5th.", "As major up to the 6th. Then the", "H comes first: H W, not W H."},
     {"The white keys from G to G.", "Norwegian Wood by the Beatles.", "Fiddle tunes, bagpipes and rock", "love it."},
     {{"OLD JOE CLARK", T(CLARK), 120}, {"THE KITCHEN GIRL", T(KITCHEN), 170}}},
    {"HARMONIC MINOR",
     {"Natural minor with a raised 7th.", "The raised 7th pulls home, and", "makes the chord on the 5th major."},
     {"Natural minor to the 6th. Then", "the 7th goes up a half step, and", "leaves a gap of three: W+H."},
     {"The scale has a wide gap: 3 half", "steps between its 6th and 7th.", "It is why the V chord of A minor", "is E, not Em."},
     {{"COVENTRY CAROL", T(COVENTRY), 170}, {"GO DOWN MOSES", T(MOSES), 230}}},
    {"BLUES",
     {"Minor pentatonic with one more", "note between its 4th and 5th:", "the blue note."},
     {"Two half steps in a row, around", "the blue note. And twice a gap of", "three half steps: W+H."},
     {"The blue note is a tritone from", "home. Slide through it, don't", "stay on it.", "Everything else is the minor", "pentatonic you know."},
     {{"A PHRASE IN BLUES", T(BLUES_P), 170}, {"ANOTHER PHRASE IN BLUES", T(BLUES_2), 170}}},
    {"PHRYGIAN",
     {"Natural minor with a lowered 2nd.", "Dark and tense: home has a note", "right above it."},
     {"The major steps, begun on the 3rd.", "It starts H W. Natural minor", "starts W H: the rest is the same."},
     {"The white keys from E to E.", "Listen for the half step at the", "very start.", "Wherever I May Roam by Metallica."},
     {{"A PHRASE IN PHRYGIAN", T(PHRYGIAN_P), 170}, {"AUS TIEFER NOT, LUTHER", T(TIEFER), 260}}},
    {"LYDIAN",
     {"Major with a raised 4th.", "Bright and floating: the raised", "4th leans up to the 5th."},
     {"The major steps, begun on the 4th.", "Three whole steps first. Major", "has two."},
     {"The white keys from F to F.", "It starts with three whole steps.", "Many Polish mazurkas, and Blue", "Jay Way by the Beatles."},
     {{"A PHRASE IN LYDIAN", T(LYDIAN_P), 170}, {"ANOTHER PHRASE IN LYDIAN", T(LYDIAN_2), 190}}},
    {"LOCRIAN",
     {"Natural minor with a lowered 2nd", "and a lowered 5th. Its own chord", "is diminished, so it never rests."},
     {"The major steps, begun on the 7th.", "H first, and H again after the", "4th: so its 5th is low."},
     {"The white keys from B to B.", "Rare. The bass of Army of Me by", "Bjork is the famous one."},
     {{"A PHRASE IN LOCRIAN", T(LOCRIAN_P), 170}, {"ANOTHER PHRASE IN LOCRIAN", T(LOCRIAN_2), 190}}},
    {"MELODIC MINOR",
     {"Minor with a raised 6th and 7th:", "smoother on the way up than", "harmonic minor. Going down, many", "tunes use natural minor instead."},
     {"Minor below: W H W W.", "Major above: W W H.", "Only its 3rd is not major's."},
     {"Major with a lowered 3rd.", "Greensleeves does both: the low", "7th in the middle, the raised", "6th and 7th to end."},
     {{"GREENSLEEVES, THE END", T(SLEEVES), 170}, {"BOURREE IN E MINOR, BACH", T(BOURREE), 210}}},
    {"WHOLE TONE",
     {"Six notes, all a whole step", "apart. With no half step, no", "note sounds like home."},
     {"Every step is the same, so any", "of its notes can be the first."},
     {"There are only two of them:", "this one, and the other keys.", "The sound of a dream in films.", "Debussy used it a lot."},
     {{"A PHRASE IN WHOLE TONES", T(WHOLE_P), 170}, {"ANOTHER IN WHOLE TONES", T(WHOLE_2), 190}}},
    {"DIMINISHED (W-H)",
     {"Eight notes: a whole step, a half", "step, and over again."},
     {"W and H in turn, four times.", "Begun on an H it is the other", "kind, which goes with 7th chords."},
     {"There are only three of them.", "Any phrase can move up 3 half", "steps and stay in the scale.", "Jazz, Rimsky-Korsakov and", "Stravinsky."},
     {{"A PHRASE IN DIMINISHED", T(DIM_P), 170}, {"ANOTHER IN DIMINISHED", T(DIM_2), 190}}},
};
const int LESSON_N = (int)(sizeof LESSONS / sizeof LESSONS[0]);

int tune_notes(const tune_t *l, note_t tonic, sound_t out[PLAY_MAX])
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

int lesson_pages(const lesson_t *l)
{
    int n = 0;
    while (n < TUNES && l->tune[n].name)
        n++;
    return LP_N - 1 + n;
}
int lesson_page(const lesson_t *l, int page, const tune_t **tune)
{
    int after = lesson_pages(l) - LP_N;             /* the tunes but the first */
    if (page < LP_TUNE)
        return page < 0 ? LP_WHAT : page;
    if (page <= LP_TUNE + after) {
        if (tune)
            *tune = &l->tune[page - LP_TUNE];
        return LP_TUNE;
    }
    return page - after < LP_N ? page - after : LP_TRY;
}
const char *lesson_title(const lesson_t *l, int page)
{
    const tune_t *t = 0;
    int kind = lesson_page(l, page, &t);
    return t ? t->name : LESSON_PAGE[kind];
}
const char *const *lesson_lines(const lesson_t *l, int kind)
{
    static const char *const TRY[LESSON_LINES] = {"Play it, count its steps, and", "tell it from the others.", "Six questions about this scale."},
                             *const NONE[LESSON_LINES] = {0};
    return kind == LP_WHAT ? l->what : kind == LP_STEPS ? l->steps : kind == LP_TIPS ? l->tips : kind == LP_TRY ? TRY : NONE;
}
