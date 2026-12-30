// SPDX-License-Identifier: MPL-2.0
// The C core (core.c) as TypeScript classes: the quiz, and what the study modes show.

type Flag = 0 | 1;
export const ASK = 0, RIGHT = 1, WRONG = 2;                        // View.state
export const STOP = 2, HEAR = 8, SCORED = 16, NEW = 32, VERDICT = 64;   // Quiz.out(): src/core/flow.h FLOW_*

export interface View {                                           // core.c quiz_view
  prompt: string; detail: string;
  live: Flag; ear: Flag; state: number; topic: number; byKeys: Flag;
  right: number; chosen: number; missed: Flag; shown: Flag; canReveal: Flag; hideCount: Flag;
  wanted: number; got: number; badKey: number;                    // pitch classes as bits; a MIDI note or -1
  done: number; score: number; streak: number; best: number; level: number; drill: number;
  answered: number; at: number; inHistory: Flag; canGoBack: Flag;
  choices: string[]; notes: { name: string; got: Flag }[]; midi: number[];
}

export interface Shape {                                          // core.c study_shape, study_identify
  title: string; name: string; line: string;
  root: number; lit: number;                                      // a pitch class (-1 none); pitch classes as bits
  notes: { name: string; degree: string }[]; midi: number[];
}
export interface Circle extends Shape {                           // core.c study_circle
  signature: number; keys: { major: string; minor: string }[]; chords: { degree: string; name: string }[];
}
export interface Totals { topics: { seen: number; percent: number }[]; streak: number; best: number; review: string[] }

interface Exports {
  memory: WebAssembly.Memory;
  _initialize(): void;
  quiz_init(seed: number): void;
  quiz_start(ear: number, now: number): void;
  quiz_tick(now: number, hold: number): void;
  quiz_pick(i: number, now: number): void;
  quiz_note(midi: number, now: number): void;
  quiz_reveal(now: number): void;
  quiz_history(e: number, now: number): void;
  quiz_go_on(now: number): void;
  quiz_set(drill: number, level: number, now: number): void;
  quiz_out(): number;
  quiz_progress(): number;
  quiz_progress_size(): number;
  quiz_progress_check(): number;
  quiz_view(): number;
  quiz_totals(): number;
  quiz_forget(): void;
  study_lists(): number;
  study_shape(root: number, scale: number, i: number, inversion: number): number;
  study_circle(key: number, degree: number): number;
  study_circle_key(key: number, place: number): number;
  study_held(): number;
  study_identify(n: number): number;
  synth_names(): number;
}

const now = () => Math.floor(performance.now()) + 1;

export class Core {
  readonly c: Exports;
  constructor(module: WebAssembly.Module) {
    this.c = new WebAssembly.Instance(module, {}).exports as unknown as Exports;
    this.c._initialize();
  }
  json<T>(at: number): T {
    const bytes = new Uint8Array(this.c.memory.buffer);
    const said = new TextDecoder().decode(bytes.subarray(at, bytes.indexOf(0, at)));
    /* the C keeps to the letters of the FM-1's fonts */
    return JSON.parse(said.replace(/\bvii dim\b/g, "vii°").replace(/\bvii7b5\b/g, "viiø7")) as T;
  }
  sounds(): string[] { return this.json(this.c.synth_names()); }
}

export class Study {
  private readonly c: Exports;
  constructor(private readonly core: Core) { this.c = core.c; }

  lists(): { roots: string[]; chords: string[]; scales: string[] } { return this.core.json(this.c.study_lists()); }
  shape(root: number, scale: boolean, i: number, inversion: number): Shape {
    return this.core.json(this.c.study_shape(root, scale ? 1 : 0, i, inversion));
  }
  circle(key: number, degree: number): Circle { return this.core.json(this.c.study_circle(key, degree)); }
  /** The key at a place on the circle, C at 0 and clockwise, as seen from a key. */
  keyAt(key: number, place: number): number { return this.c.study_circle_key(key, place); }
  /** Names up to 8 notes. */
  identify(midi: number[]): Shape {
    const notes = [...midi].sort((a, b) => a - b).slice(0, 8);
    new Uint8Array(this.c.memory.buffer, this.c.study_held(), 8).set(notes);
    return this.core.json(this.c.study_identify(notes.length));
  }
}

export class Quiz {
  private readonly c: Exports;

  constructor(private readonly core: Core, seed: number) {
    this.c = core.c;
    this.c.quiz_init(seed);
  }

  start(ear: boolean) { this.c.quiz_start(ear ? 1 : 0, now()); }
  tick(hold: boolean) { this.c.quiz_tick(now(), hold ? 1 : 0); }
  pick(i: number) { this.c.quiz_pick(i, now()); }
  note(midi: number) { this.c.quiz_note(midi, now()); }
  reveal() { this.c.quiz_reveal(now()); }
  history(e: -1 | 1) { this.c.quiz_history(e, now()); }
  goOn() { this.c.quiz_go_on(now()); }
  set(drill: number, level: number) { this.c.quiz_set(drill, level, now()); }
  out(): number { return this.c.quiz_out(); }
  view(): View { return this.core.json(this.c.quiz_view()); }
  totals(): Totals { return this.core.json(this.c.quiz_totals()); }
  forget() { this.c.quiz_forget(); }

  get progress(): Uint8Array { return this.progressBytes().slice(); }
  /** Puts saved progress back; false, and a fresh start, when it is not usable. */
  restore(saved: Uint8Array): boolean {
    const to = this.progressBytes();
    if (saved.length !== to.length) return false;
    to.set(saved);
    return this.c.quiz_progress_check() === 1;
  }

  private progressBytes() { return new Uint8Array(this.c.memory.buffer, this.c.quiz_progress(), this.c.quiz_progress_size()); }
}
