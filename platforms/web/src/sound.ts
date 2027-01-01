// SPDX-License-Identifier: MPL-2.0
// Sound from the page's side. Browsers allow it only after a tap: call start() from one.

import type { Notes } from "./core.js";

export class Sound {
  /** Told of each note of an example as it starts and ends, and with -1 when it is cut short. */
  onplay: (note: number, on: boolean) => void = () => {};
  /** Told when an example begins or has ended. */
  onbusy: (busy: boolean) => void = () => {};
  private timer?: ReturnType<typeof setTimeout>;
  private context?: AudioContext;
  private node?: AudioWorkletNode;
  private sound = 0;
  private level = 1;

  constructor(private readonly wasm: ArrayBuffer) {}

  async start(): Promise<void> {
    if (this.context) {
      if (this.context.state !== "running") await this.context.resume();
      return;
    }
    // iPhones: play even when the ring switch is on silent, as music apps do
    const session = (navigator as { audioSession?: { type: string } }).audioSession;
    if (session) session.type = "playback";
    const context = this.context = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });
    const resumed = context.resume();                             // (within the tap, before anything is awaited)
    await context.audioWorklet.addModule("worklet.js");
    this.node = new AudioWorkletNode(context, "synth",
      { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: this.wasm } });
    this.node.port.onmessage = ({ data }: MessageEvent<{ note: number; on: boolean }>) => this.onplay(data.note, data.on);
    this.node.connect(context.destination);
    this.volume(this.level);
    this.choose(this.sound);
    await resumed;
  }

  choose(sound: number) { this.sound = sound; this.node?.port.postMessage({ type: "sound", sound }); }
  on(note: number, velocity: number) { this.node?.port.postMessage({ type: "on", note, velocity }); }
  off(note: number) { this.node?.port.postMessage({ type: "off", note }); }
  stop() { this.play([]); }
  /** An example is playing, and Hear stops it. */
  get busy() { return this.timer !== undefined; }

  /** Notes with their times, instead of any that are still playing. stops: Hear can stop them. */
  play(notes: Notes, stops = true) {
    if (!this.node) return;
    this.node.port.postMessage({ type: "play", notes: notes.map(([note, at, length]) => ({ note, at, length })) });
    clearTimeout(this.timer);
    this.timer = notes.length && stops ? setTimeout(() => { this.timer = undefined; this.onbusy(false); }, Math.max(...notes.map(([, at, length]) => at + length))) : undefined;
    this.onbusy(this.busy);
  }

  /** 0 to 1, as the ear hears it. */
  volume(v: number) { this.level = v; this.node?.port.postMessage({ type: "volume", gain: v * v }); }
}
