// SPDX-License-Identifier: MPL-2.0
// The quiz: the C core (core.c) as a TypeScript class.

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
  synth_names(): number;
}

const now = () => Math.floor(performance.now()) + 1;

export class Quiz {
  private readonly c: Exports;

  constructor(module: WebAssembly.Module, seed: number) {
    this.c = new WebAssembly.Instance(module, {}).exports as unknown as Exports;
    this.c._initialize();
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
  view(): View { return JSON.parse(this.text(this.c.quiz_view())) as View; }
  sounds(): string[] { return JSON.parse(this.text(this.c.synth_names())) as string[]; }

  get progress(): Uint8Array { return this.progressBytes().slice(); }
  /** Puts saved progress back; false, and a fresh start, when it is not usable. */
  restore(saved: Uint8Array): boolean {
    const to = this.progressBytes();
    if (saved.length !== to.length) return false;
    to.set(saved);
    return this.c.quiz_progress_check() === 1;
  }

  private progressBytes() { return new Uint8Array(this.c.memory.buffer, this.c.quiz_progress(), this.c.quiz_progress_size()); }
  private text(at: number): string {
    const bytes = new Uint8Array(this.c.memory.buffer);
    return new TextDecoder().decode(bytes.subarray(at, bytes.indexOf(0, at)));
  }
}
