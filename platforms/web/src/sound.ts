// SPDX-License-Identifier: MPL-2.0
// Sound from the page's side. Browsers allow it only after a tap: call start() from one.
import type { View } from "./core.js";

const SCALE = 2, INTERVAL = 0;                                    // View.topic

export class Sound {
  private context?: AudioContext;
  private node?: AudioWorkletNode;
  private sound = 0;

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
    this.node.connect(context.destination);
    this.choose(this.sound);
    await resumed;
  }

  choose(sound: number) { this.sound = sound; this.node?.port.postMessage({ type: "sound", sound }); }
  on(note: number) { this.node?.port.postMessage({ type: "on", note }); }
  off(note: number) { this.node?.port.postMessage({ type: "off", note }); }
  stop() { this.node?.port.postMessage({ type: "play", notes: [] }); }

  /** The question's notes, one after another, then together unless it is a scale: the FM-1's timing. */
  hear(v: View) {
    const step = v.topic === SCALE ? 280 : v.topic === INTERVAL ? 520 : 200;
    const notes = v.midi.map((note, i) => ({ note, at: i * step, length: step - 20 }));
    if (v.topic !== SCALE)
      notes.push(...v.midi.map((note) => ({ note, at: v.midi.length * step + 120, length: 1300 })));
    this.node?.port.postMessage({ type: "play", notes });
  }
}
