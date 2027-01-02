# Changelog

Each version is tagged, and its commit is the source it was built from.

## 1.2.0 (`v1.2.0`)

For the web app and the FM-1 alike. Saved settings and progress carry over. What is complete starts at 0 %. Old levels 1, 2 and 3
are now 1, 3 and 5.

- **Five levels** instead of three, from very easy to very hard: basics, in the key, more chords, modes, advanced. Each asks only
  what is new in it, and nothing before what it is made of.
- **A set is 20 questions**, one level in one key. It was up to 1,658. What you answer right is kept when you leave.
- **Progress shows how much is complete**, in percent, and each level in each key. The topics are on a second page: SAVE on the
  FM-1, a button in the web app.
- **A right answer waits**, as a wrong one does: EDIT or OCT+ goes on, Next in the web app. It went on by itself.
- **OCT- and OCT+ in a quiz**: the question before, and the next. OCT+ also sends the chosen answer, as EDIT does. Both are lit when they do.
- **You hear what you name**: an interval, chord or scale to name plays as it is asked, in Quiz too.
- **Ear is practice**: its sets don't count toward what is complete, and say so at the end.
- **The next key** comes by itself after a set, one you haven't finished, the easy ones first. With QUIZ KEYS on MY KEY it stays yours.
- **Spelling**, new at level 5: augmented 4th or diminished 5th? Augmented 5th or minor 6th?
- **No choice from a higher level.** Level 1 asks major or minor, and shows only those two. Chords at level 2 have three choices, the
  rest four.
- **Closer wrong answers**: chords and scales with as many notes as the right one, where there are enough.
- **One right answer only.** C E G A is C6 and also Am7, and both could be among the choices. So could the two suspended chords.
- **More to howl about**: 44 phrases for a set that is done. There were 8.
- A key has a tonic: the circle's questions called it a root.

## 1.1.0 (`v1.1.0`)

For the web app and the FM-1 alike. Saved settings and progress carry over.

- **Steps.** Each lesson shows its scale's whole and half steps, such as W W H W W W H for major, and how the modes are the same
  steps begun in another place. A new quiz topic, SCALE STEPS, asks which scale has these steps, which steps make this scale,
  and to play steps from a note.
- **The piano in the web app begins where the scale or the chord does**, so that it can be played upwards in order. It was always
  C to C. The key a scale starts from is lit, on the FM-1 too.
- **No more hints.** A wrong note doesn't light the keys to play. The setting HINTS is gone. The answer can still be shown.
- **More tunes**: two or three for each scale, the traditional ones checked against a score.
- **A button for every mode on the FM-1**: FX Explore, SEL Learn, ENV Circle, LFO Identify, GLO Settings and then help, SAVE
  Progress, ARP Ear, SEQ Quiz. Help was on ARP, the key on GLO, and SAVE saved, which it does by itself. The key is now a row in
  Settings. In Explore K2 chooses chords or scales, and in Circle K3 is the parallel key.
- **The FM-1's knobs**: K1 does what SELECT does, but in Settings. ALGORITHM turns the key to its relative minor or major. The
  key itself is on K3, and on SELECT in Circle, and it is at the top right, as D or Dm. In Learn K2 chooses the lesson.
- **Chord progressions**, a second page in Circle: eight for major keys and six for minor ones, in every key. Each chord lights up
  on the circle and on the keys as it plays.
- **On the FM-1 only the buttons that do something on the page are lit**, beside the mode's own. The menu lights every mode's.
- **PLAY stops what is playing**, and so does Hear in the web app, which says Stop meanwhile.
- **Dim lights**, a new setting for the FM-1: how bright its dim buttons and keys are, 1 to 6. They start at 6, brighter than before.
- **A quiz keeps its key**, in both versions: the key is chosen in the other modes. QUIZ KEYS, random or yours, is as it was.
- **Touch**, a new setting: keys from soft to loud, or all the same.
- **The piano of test builds 7 to 10 is back**, and still the first sound. The one since test build 11 is now called BANJO, the last
  in the list.
- Identify shows the logo at full brightness, and always begins on that page.
- A lesson ends with six questions. It was four.

## 1.0.0 (`v1.0.0`)

The first full release. It is test build 13 with a new version number; nothing else has changed.

## Test build 13 (`build-13`)

- **Clearer chord names at level 3**: `Imaj7` and `IVmaj7`, and in minor keys `IIImaj7` and `VImaj7`. They were `I7`, `IV7`,
  `III7` and `VI7`, which many players read as other chords. The answers are the same.

Nothing else has changed since build 12.

## Test build 12 (`build-12`)

- **A new logo**: claw marks that count to five, the fifth in gold. It is on the FM-1's startup screen, a finished quiz
  set and Identify, and in the web app, its icons and the website.

Nothing else has changed since build 11.

## Test build 11 (`build-11`)

For the FM-1 and the web app alike. Saved settings and progress from earlier builds carry over.

- **Minor keys.** Circle shows them and their chords. The quiz asks for minor key signatures and chords in minor keys
  from level 2 on.
- **One key for every mode**, always shown at the top right, and saved. Quiz questions can stay in it.
- **Learn**, a new mode: a lesson for each of the 14 scales, with a tune and a few questions.
- **A quiz set ends.** What was answered right isn't asked again, what was missed comes back, and a finished set is celebrated.
- **New sounds.** All of them are better, the piano most of all. It comes first and is the default. A sound you had chosen stays.
- **A logo**: a wolf's paw whose toes are piano keys.
- Settings save themselves.

On the FM-1:

- **The buttons are new.** HOME opens a menu of all modes. EDIT (enter), GLO (key), HOME (menu and back), SAVE, ARP (help) and
  SEQ (quiz) do the same everywhere.
- The bottom row names the main action first, and always the way out and the help.

In the web app:

- The modes are a row of tabs, and there is a Settings page with the same settings as the FM-1.
- Volume and mute. The keys light up as an example plays.

The website has a new front page, with pictures.

## Test build 10 (`build-10`)

The theory was checked against [Open Music Theory](https://viva.pressbooks.pub/openmusictheory/). The chords, scales,
intervals and key signatures were right. Corrected around them:

- The chord on a major key's 7th note is written as diminished: `vii dim`, and `vii7b5` for its seventh chord.
- By ear, six half steps are called a TRITONE. The ear can't tell a diminished 5th from an augmented 4th.
- Identify spells two notes as the interval it names: C and Db for a minor 2nd, not C and C#.
- A scale to play says PLAY IT IN ORDER, not UPWARDS: any octave is accepted.

## Test build 9 (`build-9`)

- Quiz and Ear share one help page, QUIZ & EAR: their controls are the same.
- The course of a quiz is now apart from the FM-1's screen and buttons, ready for other platforms. It plays as before.

## Test build 8 (`build-8`)

- FIFTHS is now called Wolf Fifths. The controls, the sounds and the questions are the same.
- Computers show the new name for the FM-1's MIDI and audio.
- The package is now `wolf-fifths.fwsc`. Its identity and the places of the saved data have not changed.
- The browser version starts with empty saved data, because its storage goes by the name.

## Test build 7 (`build-7`)

- A missed four-choice question marks the right answer with a green checkmark instead of a green fill. The wrong pick
  is still red.
- K2 history shows no messages on the top line. Turning right past the newest answered question goes back to the quiz.
- REC shows an answer only on questions played on the keys, and only after a wrong note.
- GLO opens the circle of fifths again and LFO opens help. In Quiz and Ear, GLO opens help.
- Help pages reordered, with SEL and SELECT added.
- Piano, vibraphone and clarinet added, harpsichord removed: eleven sounds.

## Test build 6 (`build-6`)

- Five new sounds: strings, brass, flute, harpsichord and music box.
- A test for every sound's tuning, level and release.

## Test build 5 (`build-5`)

- Four-choice questions are back to green and red only, without words.

## Test build 4 (`build-4`)

- In Quiz and Ear, FX, SEL, ENV and LFO answer 1 to 4, and EDIT is ENTER.
- K1 chooses, K2 is history (the last 32 questions), K3 is topic, K4 is level.
- A help page for each mode, on GLO. The circle of fifths moves to LFO.

## Test build 3 (`build-3`)

- A wrong answer says NOPE instead of NOT QUITE.

## Test build 2 (`build-2`)

- Four-choice answers say CORRECT, NOT QUITE or THE ANSWER.
- K1 turned back returns to the exact earlier question.

## Test build 1 (`build-1`)

- First version: Explore, Circle, Quiz, Ear, Identify, Progress and Settings, with four sounds.
