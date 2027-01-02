// SPDX-License-Identifier: MPL-2.0
// The page: the menu, the modes, the key, the volume, the piano, and what is saved. The music, the quiz, and every list
// and colour are in the C core.
import { Core, Quiz, Study } from "./core.js";
import { connectMidi, hasMidi, midiAllowed } from "./midi.js";
import { $, calm, make, type Page, type Panel, text } from "./page.js";
import { quizPanel } from "./quiz.js";
import { Sound } from "./sound.js";
import { circlePanel, explorePanel, identifyPanel, learnPanel, progressPanel, settingsPanel } from "./study.js";

const STORE = "wolf-fifths-app";

/* ---- saved in this browser: the core's own bytes, and what only a page has ---- */
interface Saved {
  progress?: string; settings?: string; topic?: number; volume?: number; muted?: boolean;
  level?: number; sound?: number;                                 // before there were settings
}
function load(): Saved {
  try { return (JSON.parse(localStorage.getItem(STORE) ?? "{}") ?? {}) as Saved; } catch { return {}; }
}
const packed = (b: Uint8Array) => btoa(String.fromCharCode(...b));
const unpacked = (s: string) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
function restore(core: Core, quiz: Quiz, saved: Saved) {
  try { if (saved.progress) core.restoreProgress(unpacked(saved.progress)); } catch { /* not ours: start fresh */ }
  try { if (saved.settings) core.restoreSettings(unpacked(saved.settings)); } catch { /* the same */ }
  if (!saved.settings && saved.level) core.level(2 * Number(saved.level) - 1);      // there were three
  if (!saved.settings && saved.sound !== undefined) core.sound(Number(saved.sound));
  quiz.drill(Number(saved.topic ?? -1));
}

function run(wasm: ArrayBuffer) {
  const core = new Core(new WebAssembly.Module(wasm), crypto.getRandomValues(new Uint32Array(1))[0]!);
  const { info } = core, quiz = new Quiz(core), study = new Study(core);
  const saved = load();
  restore(core, quiz, saved);
  for (const [name, color] of Object.entries(info.colors)) document.documentElement.style.setProperty(`--${name}`, color);
  let volume = Math.min(100, Math.max(0, Number(saved.volume ?? 80) || 0)), muted = saved.muted === true;

  const page: Page = {
    sound: new Sound(wasm),
    key: drawKey,
    keys: drawKeys,
    save() {
      const data: Saved = { progress: packed(core.savedProgress), settings: packed(core.savedSettings), topic: quiz.view().drill, volume, muted };
      try { localStorage.setItem(STORE, JSON.stringify(data)); } catch { /* a private window */ }
    },
    changed() {
      drawKey();
      panel?.changed?.();
      drawKeys();
      page.save();
    },
    view(name) {
      document.body.dataset["view"] = name;
      $<HTMLSelectElement>("key").disabled = ["quiz", "ear", "try"].includes(name);      // a quiz keeps its key
      for (const el of document.querySelectorAll<HTMLElement>("[data-in]")) el.hidden = !el.dataset["in"]!.split(" ").includes(name);
    },
  };
  const sound = page.sound;
  sound.choose(core.settings.sound);
  const held = new Map<number | string, number>();                // a pointer, a computer key or a MIDI note: its note
  let panel: Panel | undefined;                                   // none yet: the menu

  /* ---- the piano ---- */
  /* It begins where the scale or the chord does, so that it can be played upwards: an octave on a phone, two where there
   * is room, and always up to the highest note. */
  const LOWEST = 48, HIGHEST = 108, MIDDLE_C = 60;
  const isBlack = (note: number) => [1, 3, 6, 8, 10].includes(note % 12);
  const keys = new Map<number, HTMLElement>(), twoOctaves = window.matchMedia("(min-width: 600px)");
  for (let note = LOWEST; note <= HIGHEST; note++) {
    const key = make("div", `key ${isBlack(note) ? "black" : "white"}`, note % 12 ? "" : "C");
    key.dataset["note"] = String(note);
    keys.set(note, key);
    $("piano").append(key);
  }
  let low = 0, high = 0, whites: number[] = [];                   // what is on the screen; its white keys from the left
  function fitPiano() {
    const r = panel?.range?.() ?? { low: MIDDLE_C, high: MIDDLE_C + 12 };
    const from = r.low - Number(isBlack(r.low)), end = Math.max(r.high, twoOctaves.matches ? from + 24 : 0), to = end + Number(isBlack(end));
    if (from === low && to === high) return;
    low = from; high = to; whites = [];
    for (const [note, key] of keys) {
      key.hidden = note < low || note > high;
      if (key.hidden) continue;
      if (isBlack(note)) key.style.left = `calc((${whites.length} - .31) * 100% / var(--whites))`;      // on the line between two white ones
      else whites.push(note);
    }
    $("piano").style.setProperty("--whites", String(whites.length));
  }
  twoOctaves.addEventListener("change", () => drawKeys());
  /* the example that is playing lights the piano too: its own key, or where the note is on this piano */
  const playing = new Set<number>();
  const shown = (note: number) => { while (note < low) note += 12; while (note > high) note -= 12; return note; };
  sound.onplay = (note, on) => {
    if (note < 0) playing.clear();
    else if (on) playing.add(note);
    else playing.delete(note);
    panel?.sounding?.(note, on);
    drawKeys();
  };
  function drawKeys() {
    fitPiano();
    const down = new Set(held.values()), lit = new Set(panel?.secret?.() ? [] : [...playing.keys()].map(shown));
    for (const [note, key] of keys) {
      key.dataset["look"] = panel?.look(note) ?? "";
      key.classList.toggle("down", down.has(note));
      key.classList.toggle("playing", lit.has(note));
    }
  }
  const isMidi = (id: number | string) => typeof id === "string" && id.startsWith("midi");
  function press(id: number | string, note: number, velocity = 96) {
    if (!panel || held.get(id) === note) return;
    release(id);
    held.set(id, note);
    sound.on(note, core.velocity(velocity));
    panel.press?.(note, isMidi(id));
    drawKeys();
  }
  function release(id: number | string) {
    const note = held.get(id);
    if (note === undefined) return;
    held.delete(id);
    if (![...held.values()].includes(note)) sound.off(note);
    panel?.release?.(note, isMidi(id));
    drawKeys();
  }
  $("piano").addEventListener("pointerdown", (e) => {
    const el = document.elementFromPoint(e.clientX, e.clientY);
    if (el instanceof HTMLElement && el.dataset["note"]) press(e.pointerId, Number(el.dataset["note"]));
  });
  for (const type of ["pointerup", "pointercancel"] as const)
    window.addEventListener(type, (e) => release(e.pointerId));
  /* Safari on an iPhone can zoom on two quick taps in spite of touch-action */
  for (const type of ["touchstart", "touchend"] as const)
    $("piano").addEventListener(type, (e) => { if (e.cancelable) e.preventDefault(); }, { passive: false });
  $("piano").addEventListener("contextmenu", (e) => e.preventDefault());

  /* a MIDI keyboard: asked for once, by a tap; after that it connects by itself */
  const midi = () => {
    connectMidi((note, velocity) => press(`midi ${note}`, note, velocity), (note) => release(`midi ${note}`),
      (n) => text($("midi"), n ? "MIDI keyboard connected" : "Plug in a MIDI keyboard"))
      .catch(() => text($("midi"), "MIDI is not allowed here"));
  };
  $("midi").hidden = !hasMidi();
  $("midi").addEventListener("click", midi);
  void midiAllowed().then((yes) => { if (yes && hasMidi()) midi(); });

  /* ---- the key: one for every mode ---- */
  const key = $<HTMLSelectElement>("key");
  for (const minor of [0, 1]) {
    const group = document.createElement("optgroup");
    group.label = minor ? "Minor" : "Major";
    for (const k of info.keys) if (k.minor === minor) group.append(new Option(calm(k.name), `${k.signature} ${minor}`));
    key.append(group);
  }
  function drawKey() {
    const s = core.settings, sound = $<HTMLSelectElement>("sound");
    const asked = panel?.key?.();                                 // a quiz has its own
    key.value = asked?.inKey ? `${asked.signature} ${asked.minor}` : `${s.signature} ${s.minor}`;
    key.title = asked ? "" : s.about;
    key.classList.toggle("unused", !!asked && !asked.inKey);        // in no key, by ear in random ones: nothing to show
    sound.value = String(s.sound);
    page.sound.choose(s.sound);
  }
  key.addEventListener("change", () => {
    const [signature, minor] = key.value.split(" ").map(Number);
    core.key(signature!, minor === 1);
    page.changed();
  });

  /* ---- the volume ---- */
  const slider = $<HTMLInputElement>("volume"), mute = $("mute");
  function drawVolume() {
    const off = muted || !volume;
    slider.value = String(muted ? 0 : volume);
    mute.setAttribute("aria-pressed", String(off));
    mute.setAttribute("aria-label", off ? "Sound off" : "Sound on");
    sound.volume(muted ? 0 : volume / 100);
  }
  slider.addEventListener("input", () => { volume = Number(slider.value); muted = false; drawVolume(); });
  slider.addEventListener("change", page.save);
  mute.addEventListener("click", () => {
    if (!volume) volume = 80, muted = false;                      // all the way down: up again
    else muted = !muted;
    drawVolume();
    page.save();
  });

  /* ---- the modes ---- */
  const quizzes = quizPanel(quiz, page);
  const panels = [explorePanel(core, study, page), learnPanel(core, study, page, quizzes), circlePanel(core, study, page), quizzes, quizzes,
    identifyPanel(core, study, page), progressPanel(quiz, page), settingsPanel(core, page)];     // in the order of src/core/common.h
  const tabs: HTMLElement[] = [];
  function go(i: number) {
    const first = !panel, again = document.body.dataset["mode"] === info.modes[i]!.name.toLowerCase(), mode = info.modes[i]!, id = mode.name.toLowerCase();
    for (const id of [...held.keys()]) release(id);
    panel?.leave?.();
    sound.stop();
    panel = panels[i]!;
    document.body.dataset["mode"] = id;
    document.body.style.setProperty("--mode", mode.color);
    $("menu").hidden = true;
    $("app").hidden = false;
    if (first) $("extra").prepend($("midi"));
    tabs.forEach((tab, k) => { if (k === i) tab.setAttribute("aria-current", "page"); else tab.removeAttribute("aria-current"); });
    const row = $("tabs"), tab = tabs[i]!;
    row.scrollTo({ left: tab.offsetLeft - (row.clientWidth - tab.offsetWidth) / 2, behavior: first ? "auto" : "smooth" });
    page.view(id);
    drawKey();
    panel.show(id, again);
    drawKeys();
    if (first)                                                    // sound may start only now, in a tap
      sound.start().then(() => { if (id === "ear" && panel === quizzes) quizzes.hear(); })
        .catch(() => text($("trouble-sound"), "No sound here"));
  }
  info.modes.forEach(({ name, about, color }, i) => {
    const id = name.toLowerCase(), b = make("button", `to ${id}`, calm(name)), tab = make("button", `tab ${id}`, calm(name));
    b.style.setProperty("--mode", color);
    b.append(make("small", "", about));
    b.addEventListener("click", () => go(i));
    $("modes").append(b);
    tab.addEventListener("click", () => go(i));
    $("tabs").append(tab);
    tabs.push(tab);
  });
  $("tabs").addEventListener("keydown", (e) => {                  // along the row, as well as with Tab
    const at = tabs.indexOf(e.target as HTMLElement), to = e.key === "ArrowRight" ? at + 1 : e.key === "ArrowLeft" ? at - 1 : -1;
    if (at < 0 || !e.key.startsWith("Arrow")) return;
    e.preventDefault();
    e.stopPropagation();
    tabs[to]?.focus();
  });
  const hear = () => { if (sound.busy) { sound.stop(); panel?.stopped?.(); } else panel?.hear(); };
  sound.onbusy = (busy) => text($("hear"), busy ? "Stop" : "Hear");
  $("hear").addEventListener("click", hear);
  $("main").addEventListener("click", () => panel?.main?.());
  $("back").addEventListener("click", () => panel?.step(-1));
  $("forward").addEventListener("click", () => panel?.step(1));

  const sounds = $<HTMLSelectElement>("sound");
  for (const { name, id } of info.sounds) sounds.append(new Option(calm(name), String(id)));
  sounds.addEventListener("change", () => { core.sound(Number(sounds.value)); page.changed(); });
  drawVolume();

  /* a computer's keyboard: 1 to 4, Enter, the arrows, Space, and two rows as a piano */
  const WHITE = "asdfghjkl;'", BLACK = "wertyuiop[";              // the white keys on the screen from the left; the black one after each
  const keyOf = (typed: string) => {
    const white = whites[WHITE.indexOf(typed)], before = whites[BLACK.indexOf(typed)];
    return white ?? (before !== undefined && isBlack(before + 1) && before < high ? before + 1 : -1);
  };
  window.addEventListener("keydown", (e) => {
    if (!panel || e.repeat || e.ctrlKey || e.metaKey || e.altKey || e.target instanceof HTMLSelectElement) return;
    const note = keyOf(e.key.toLowerCase());
    if (e.target instanceof HTMLInputElement && note < 0) return;     // the volume has the arrows
    const button = e.target instanceof HTMLButtonElement && !e.target.classList.contains("answer");
    if (e.key >= "1" && e.key <= "4") { if ($("answers").getClientRects().length) $("answers").querySelectorAll("button")[Number(e.key) - 1]?.click(); }
    else if (e.key === "Enter" && !button && !$("main").hidden) { e.preventDefault(); panel.main?.(); }
    else if (e.key === "ArrowLeft") panel.step(-1);
    else if (e.key === "ArrowRight") panel.step(1);
    else if (e.key === " " && !(e.target instanceof HTMLButtonElement)) { e.preventDefault(); hear(); }
    else if (note >= 0) { e.preventDefault(); press(e.code, note); }
  });
  window.addEventListener("keyup", (e) => release(e.code));
  window.addEventListener("blur", () => { for (const id of [...held.keys()]) release(id); });
  window.addEventListener("pointerdown", () => { if (panel) void sound.start().catch(() => {}); });   // after a call, say

  const tick = () => {                                            // (the browser stops it while the page is hidden)
    panel?.tick?.();
    requestAnimationFrame(tick);
  };
  tick();
  keepOffline(() => !panel);
}

/** Works without a network after the first visit. A new version shows at once, unless the player has begun. */
function keepOffline(idle: () => boolean) {
  const workers = navigator.serviceWorker as ServiceWorkerContainer | undefined;
  if (!workers) return;
  const updating = !!workers.controller;
  workers.addEventListener("controllerchange", () => { if (updating && idle()) location.reload(); });
  workers.register("sw.js").catch(() => { /* online only, then */ });
}

fetch("core.wasm").then((r) => { if (!r.ok) throw new Error(String(r.status)); return r.arrayBuffer(); }).then(run)
  .catch((e: unknown) => { console.error(e); text($("trouble"), "It didn't load. Try again, or use a newer browser."); });
