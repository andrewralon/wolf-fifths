// SPDX-License-Identifier: MPL-2.0
// What the parts of the page share.
import type { Sound } from "./sound.js";

export const TOPICS = ["Intervals", "Chords", "Scales", "Key signatures", "Circle of fifths", "Chords in keys"];

export const $ = <T extends HTMLElement = HTMLElement>(id: string) => document.getElementById(id) as T;
export const text = (el: Element, s: string) => { if (el.textContent !== s) el.textContent = s; };
export const make = (tag: string, cls: string, s = "") => {
  const el = document.createElement(tag);
  el.className = cls;
  el.textContent = s;
  return el;
};
/** For a screen reader. */
export const say = (s: string) => text($("said"), s);
/** The core's words are in capitals: "MAJOR 7" is "Major 7" in a menu. */
export const calm = (s: string) => s[0] + s.slice(1).toLowerCase();

export type Look = "" | "root" | "tone" | "good" | "bad" | "hint";

/** A mode, or two alike, while it is on the page. */
export interface Panel {
  /** On entering: draw everything. */
  show(mode: string): void;
  leave?(): void;
  /** How a key looks when it isn't held. */
  look(note: number): Look;
  /** The player pressed, or let go; from a MIDI keyboard or not. */
  press?(note: number, midi: boolean): void;
  release?(note: number, midi: boolean): void;
  /** The Hear button, or Space. */
  hear(): void;
  /** The arrows. */
  step(e: -1 | 1): void;
  /** The coloured button, or Enter. */
  main?(): void;
  /** Often. */
  tick?(holding: boolean): void;
}
export interface Page { sound: Sound; keys(): void; save(): void }   // keys: draw the piano again
