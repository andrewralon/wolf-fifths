// SPDX-License-Identifier: MPL-2.0
// What the parts of the page share.
import type { Flag, Range } from "./core.js";
import type { Sound } from "./sound.js";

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
/** The core's words are in capitals: "MAJOR 7" is "Major 7" in a menu, "MAJOR (IONIAN)" "Major (Ionian)". */
export const calm = (s: string) => s.toLowerCase().replace(/^.|\(./g, (c) => c.toUpperCase());

export type Look = "" | "root" | "tone" | "good" | "bad";

/** A mode, or two alike, while it is on the page. */
export interface Panel {
  /** On entering: draw everything. again: the mode was on the page already. */
  show(mode: string, again?: boolean): void;
  leave?(): void;
  /** How a key looks when it isn't held. */
  look(note: number): Look;
  /** The keys to have on the screen. */
  range?(): Range;
  /** Its own key, where that isn't the player's. */
  key?(): { inKey: Flag; signature: number; minor: Flag };
  /** An example sounds: a note begins, or ends; -1, it was cut short. */
  sounding?(note: number, on: boolean): void;
  /** A question is open: what sounds must not light up. */
  secret?(): boolean;
  /** The key of the music, or another setting, was changed. */
  changed?(): void;
  /** The player pressed, or let go; from a MIDI keyboard or not. */
  press?(note: number, midi: boolean): void;
  release?(note: number, midi: boolean): void;
  /** The Hear button, or Space; while an example plays they stop it, and then it is stopped(). */
  hear(): void;
  stopped?(): void;
  /** The arrows. */
  step(e: -1 | 1): void;
  /** The coloured button, or Enter. */
  main?(): void;
  /** Often. */
  tick?(holding: boolean): void;
}
export interface Page {
  sound: Sound;
  /** Show the key again: a quiz has its own. */
  key(): void;
  /** Draw the piano again. */
  keys(): void;
  save(): void;
  /** Save, and show it where it shows: after a change of the settings or the key. */
  changed(): void;
  /** Show the parts of the page that belong to a view: a mode, or "try" for a lesson's questions. */
  view(name: string): void;
}
