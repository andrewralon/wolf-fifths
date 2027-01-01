// SPDX-License-Identifier: MPL-2.0
// The C core (core.c) as TypeScript classes: what is the same on every platform, the settings, the quiz, and what the
// study modes show. Words, lists and colours come from the core: don't write them again here.

export type Flag = 0 | 1;
export const ASK = 0, RIGHT = 1, WRONG = 2;                        // View.state
export const STOP = 2, HEAR = 8, SCORED = 16, NEW = 32, VERDICT = 64, WON = 128;   // Quiz.out(): src/core/flow.h FLOW_*

/** The keys to have on the screen, as MIDI notes. */
export interface Range { low: number; high: number }
/** Notes to play: [MIDI note, when, how long], in milliseconds. */
export type Notes = [number, number, number][];

export interface Info {                                           // core.c app_info
  modes: { name: string; about: string; color: string }[];
  colors: Record<string, string>;
  topics: string[]; allTopics: string; levels: string[]; complete: string;
  hold: string; review: string; noReview: string; streak: string; best: string;
  keys: { name: string; signature: number; minor: Flag }[];
  chords: string[]; scales: string[]; lessons: string[];
  sounds: { name: string; id: number }[];
  fanfare: { play: Notes };
}
export interface Settings {                                       // core.c settings_view
  rows: { name: string; value: string; isSwitch: Flag; onPage: Flag; forMidi: Flag; fm1Only: Flag }[];
  level: number; sound: number; inKey: Flag; learned: number;     // learned: lessons as bits
  key: string; signature: number; minor: Flag; about: string; relative: string; parallel: string;
}
export interface View extends Range {                                    // core.c quiz_view
  prompt: string; detail: string; said: string; again: string;
  won: number; wonWhat?: string; wonScore?: string; wonLeft?: string; wonRight?: string; goOn?: string;
  live: Flag; ear: Flag; state: number; topic: number; byKeys: Flag;
  right: number; chosen: number; missed: Flag; shown: Flag; canReveal: Flag; hideCount: Flag;
  startKey: number;                                               // a scale is played from here: a MIDI note or -1
  wanted: number; got: number; badKey: number;                    // pitch classes as bits; a MIDI note or -1
  places: number; allPlaces: number;                              // how far the set is
  inKey: Flag; signature: number; minor: Flag;                    // whether it is in one key, and which
  topics: number;                                                 // those the level has questions about, as bits
  done: number; score: number; streak: number; best: number; level: number; drill: number; lesson: number;
  answered: number; at: number; inHistory: Flag; canGoBack: Flag;
  choices: string[]; notes: { name: string; got: Flag }[]; midi: number[]; play: Notes;
}
export interface Shape extends Range {                                   // core.c study_shape, study_identify
  title: string; name: string; line: string;
  root: number; lit: number;                                      // a pitch class (-1 none); pitch classes as bits
  notes: { name: string; degree: string }[]; midi: number[]; play: Notes;
}
export interface Circle extends Shape {                           // core.c study_circle
  signature: number; minor: Flag; degree: number;
  keys: { major: string; minor: string }[]; chords: { degree: string; name: string }[];
}
export interface Progression extends Omit<Shape, "midi"> {        // core.c study_progression; the shape is the chord at its step
  line2: string; at: number; step: number; names: string[]; chords: { degree: string; name: string }[];
  place: number; inner: Flag; one: Notes;                         // where the chord is on the circle, or -1; how it sounds alone
}
export interface Lesson extends Shape {                           // core.c study_lesson
  lines: string[]; learned: Flag; pages: number;                  // what the page has besides its lines:
  showNotes: Flag; showSteps: Flag; isTune: Flag;
}
export interface Totals {                                         // core.c quiz_totals
  percent: number; keys: { name: string; minor: Flag; percent: number }[];
  levels: { percent: number; sets: { done: number; color: string }[] }[];     // a set for each key
  topics: { seen: number; percent: number; color: string }[]; streak: number; best: number; review: string[];
}

interface Exports {
  memory: WebAssembly.Memory;
  _initialize(): void;
  app_init(seed: number): void;
  app_info(): number;
  saved_in(): number;
  saved_max(): number;
  progress_restore(bytes: number): number;
  progress_at(): number;
  progress_size(): number;
  settings_restore(bytes: number): number;
  settings_at(): number;
  settings_size(): number;
  settings_view(): number;
  set_turn(row: number, e: number, now: number): number;
  set_level(level: number, now: number): void;
  set_sound(sound: number): void;
  key_velocity(velocity: number): number;
  key_choose(signature: number, minor: number, now: number): void;
  key_other(parallel: number, now: number): void;
  key_go(e: number, now: number): void;
  quiz_start(ear: number, lesson: number, now: number): void;
  quiz_tick(now: number, hold: number): void;
  quiz_pick(i: number, now: number): void;
  quiz_note(midi: number, now: number): void;
  quiz_reveal(now: number): void;
  quiz_history(e: number, now: number): void;
  quiz_go_on(now: number): void;
  quiz_drill(drill: number, now: number): void;
  quiz_out(): number;
  quiz_view(): number;
  quiz_totals(): number;
  quiz_forget(): void;
  circle_choose(place: number, minor: number, now: number): void;
  study_shape(scale: number, i: number, inversion: number): number;
  study_circle(degree: number): number;
  study_progression(i: number, step: number): number;
  study_lesson(i: number, page: number): number;
  study_held(): number;
  study_identify(n: number): number;
}

const now = () => Math.floor(performance.now()) + 1;

export class Core {
  readonly c: Exports;
  readonly info: Info;
  constructor(module: WebAssembly.Module, seed: number) {
    this.c = new WebAssembly.Instance(module, {}).exports as unknown as Exports;
    this.c._initialize();
    this.c.app_init(seed);
    this.info = this.json(this.c.app_info());
  }
  json<T>(at: number): T {
    const bytes = new Uint8Array(this.c.memory.buffer);
    const said = new TextDecoder().decode(bytes.subarray(at, bytes.indexOf(0, at)));
    /* the C keeps to the letters of the FM-1's fonts */
    return JSON.parse(said.replace(/\b(ii|vii) dim(7?)\b/g, "$1°$2").replace(/\b(ii|vii)7b5\b/g, "$1ø7")) as T;
  }

  get settings(): Settings { return this.json(this.c.settings_view()); }
  /** A row of the settings on by e, or with 0 to the next value and round; false when it can't be. */
  turn(row: number, e: number): boolean { return !!this.c.set_turn(row, e, now()); }
  level(level: number) { this.c.set_level(level, now()); }
  sound(id: number) { this.c.set_sound(id); }
  /** How hard a note sounds, 1 to 127, for a key hit this hard: the setting TOUCH. */
  velocity(hit: number): number { return this.c.key_velocity(hit); }
  key(signature: number, minor: boolean) { this.c.key_choose(signature, minor ? 1 : 0, now()); }
  relativeKey() { this.c.key_other(0, now()); }
  parallelKey() { this.c.key_other(1, now()); }
  /** The key a 5th up, or down. */
  nextKey(e: -1 | 1) { this.c.key_go(e, now()); }

  /* what is saved: bytes, the same as on the FM-1 */
  get savedSettings(): Uint8Array { return this.bytes(this.c.settings_at(), this.c.settings_size()).slice(); }
  get savedProgress(): Uint8Array { return this.bytes(this.c.progress_at(), this.c.progress_size()).slice(); }
  /** Puts saved bytes back, an older version's too; false, and a fresh start, when they are not usable. */
  restoreSettings(saved: Uint8Array): boolean { return !!this.c.settings_restore(this.give(saved)); }
  restoreProgress(saved: Uint8Array): boolean { return !!this.c.progress_restore(this.give(saved)); }
  private bytes(at: number, n: number) { return new Uint8Array(this.c.memory.buffer, at, n); }
  private give(saved: Uint8Array): number {
    if (saved.length > this.c.saved_max()) return 0;
    this.bytes(this.c.saved_in(), saved.length).set(saved);
    return saved.length;
  }
}

export class Study {
  private readonly c: Exports;
  constructor(private readonly core: Core) { this.c = core.c; }

  /** A chord or a scale on the key's own note. */
  shape(scale: boolean, i: number, inversion: number): Shape { return this.core.json(this.c.study_shape(scale ? 1 : 0, i, inversion)); }
  circle(degree: number): Circle { return this.core.json(this.c.study_circle(degree)); }
  /** To the key at a place on the circle: C at 0, and clockwise. */
  choose(place: number, minor: boolean) { this.c.circle_choose(place, minor ? 1 : 0, now()); }
  progression(i: number, step: number): Progression { return this.core.json(this.c.study_progression(i, step)); }
  lesson(i: number, page: number): Lesson { return this.core.json(this.c.study_lesson(i, page)); }
  /** Names up to 8 notes. */
  identify(midi: number[]): Shape {
    const notes = [...midi].sort((a, b) => a - b).slice(0, 8);
    new Uint8Array(this.c.memory.buffer, this.c.study_held(), 8).set(notes);
    return this.core.json(this.c.study_identify(notes.length));
  }
}

export class Quiz {
  private readonly c: Exports;
  constructor(readonly core: Core) { this.c = core.c; }

  /** lesson: a few questions about its scale. */
  start(ear: boolean, lesson = -1) { this.c.quiz_start(ear ? 1 : 0, lesson, now()); }
  tick(hold: boolean) { this.c.quiz_tick(now(), hold ? 1 : 0); }
  pick(i: number) { this.c.quiz_pick(i, now()); }
  note(midi: number) { this.c.quiz_note(midi, now()); }
  reveal() { this.c.quiz_reveal(now()); }
  history(e: -1 | 1) { this.c.quiz_history(e, now()); }
  /** The next question; after a celebration, on or from the beginning. */
  goOn() { this.c.quiz_go_on(now()); }
  /** A topic, or -1 for all that are on. */
  drill(topic: number) { this.c.quiz_drill(topic, now()); }
  out(): number { return this.c.quiz_out(); }
  view(): View { return this.core.json(this.c.quiz_view()); }
  totals(): Totals { return this.core.json(this.c.quiz_totals()); }
  forget() { this.c.quiz_forget(); }
}
