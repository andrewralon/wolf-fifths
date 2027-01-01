// SPDX-License-Identifier: MPL-2.0
// The synth in the audio thread: the FM-1's sounds (core.c), and the notes of an example at their times.
// It has no imports: some browsers don't load them in a worklet.

declare const sampleRate: number;
declare function registerProcessor(name: string, processor: unknown): void;
declare class AudioWorkletProcessor { readonly port: MessagePort; }

interface Synth {
  memory: WebAssembly.Memory;
  _initialize(): void;
  synth_setup(): void;
  synth_block(): number;
  synth_run(): void;
  synth_note_on(note: number, velocity: number): void;
  synth_note_off(note: number): void;
  synth_choose(sound: number): void;
}
type Message =
  | { type: "on"; note: number; velocity: number }
  | { type: "off"; note: number }
  | { type: "sound"; sound: number }
  | { type: "volume"; gain: number }
  | { type: "play"; notes: { note: number; at: number; length: number }[] };   // milliseconds

const FRAMES = 256;

class SynthProcessor extends AudioWorkletProcessor {
  private readonly c: Synth;
  private used = FRAMES;                                          // of the block rendered last
  private frame = 0;
  private gain = -1;                                              // -1: not told yet; it slides to `volume`, a jump would click
  private volume = 1;
  private events: { frame: number; note: number; on: boolean }[] = [];
  private readonly playing = new Set<number>();                   // the example's notes, not the player's

  constructor(options: { processorOptions: { wasm: ArrayBuffer } }) {
    super();
    const module = new WebAssembly.Module(options.processorOptions.wasm);
    this.c = new WebAssembly.Instance(module, {}).exports as unknown as Synth;
    this.c._initialize();
    this.c.synth_setup();
    this.port.onmessage = (e: MessageEvent<Message>) => this.take(e.data);
  }

  private take(m: Message) {
    if (m.type === "sound") this.c.synth_choose(m.sound);
    else if (m.type === "volume") {
      this.volume = m.gain;
      if (this.gain < 0) this.gain = m.gain;
    }
    else if (m.type !== "play") {
      if (m.type === "on") this.c.synth_note_on(m.note, m.velocity);
      else this.c.synth_note_off(m.note);
    } else {                                                      // a new example, or none, ends the one before
      for (const note of this.playing) this.c.synth_note_off(note);
      if (this.playing.size) this.port.postMessage({ note: -1, on: false });
      this.playing.clear();
      const at = (ms: number) => this.frame + Math.round(ms * sampleRate / 1000);
      this.events = m.notes.flatMap(({ note, at: start, length }) => [
        { frame: at(start), note, on: true }, { frame: at(start + length), note, on: false }]);
      this.events.sort((a, b) => a.frame - b.frame || Number(a.on) - Number(b.on));
    }
  }

  process(_inputs: Float32Array[][], outputs: Float32Array[][]): boolean {
    const [left, right] = outputs[0] ?? [];
    if (!left) return true;
    if (this.gain < 0) return true;                               // silent until it knows how loud
    for (let i = 0; i < left.length; i++) {
      if (this.used === FRAMES) this.render();
      const lr = new Int32Array(this.c.memory.buffer, this.c.synth_block() + 8 * this.used++, 2);
      this.gain += (this.volume - this.gain) * .002;               // most of the way in 11 ms
      left[i] = lr[0]! / 8388608 * this.gain;
      if (right) right[i] = lr[1]! / 8388608 * this.gain;
    }
    return true;
  }

  private render() {
    while (this.events[0] && this.events[0].frame <= this.frame) {
      const { note, on } = this.events.shift()!;
      if (on) { this.c.synth_note_on(note, 96); this.playing.add(note); }
      else { this.c.synth_note_off(note); this.playing.delete(note); }
      this.port.postMessage({ note, on });
    }
    this.c.synth_run();
    this.frame += FRAMES;
    this.used = 0;
  }
}
registerProcessor("synth", SynthProcessor);
