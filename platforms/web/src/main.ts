// SPDX-License-Identifier: MPL-2.0
// The page: the menu, the modes, the piano, and what is saved. The music and the quiz are in the C core.
import { Core, Quiz, Study } from "./core.js";
import { connectMidi, hasMidi, midiAllowed } from "./midi.js";
import { $, calm, make, type Page, type Panel, text } from "./page.js";
import { quizPanel } from "./quiz.js";
import { Sound } from "./sound.js";
import { circlePanel, explorePanel, identifyPanel, progressPanel } from "./study.js";

const STORE = "wolf-fifths-app";
/* in the order of the FM-1's help pages */
const MODES: [string, string, string][] = [
  ["explore", "Explore", "Chords and scales"], ["circle", "Circle", "Keys and their chords"],
  ["quiz", "Quiz", "Play it, or choose"], ["ear", "Ear", "Name what you hear"],
  ["identify", "Identify", "Name what you play"], ["progress", "Progress", "What to review"]];

/* ---- saved in this browser ---- */
interface Saved { progress?: string; level?: number; topic?: number; sound?: number }
function load(): Saved {
  try { return (JSON.parse(localStorage.getItem(STORE) ?? "{}") ?? {}) as Saved; } catch { return {}; }
}
function restore(quiz: Quiz, saved: Saved) {
  try {
    if (saved.progress) quiz.restore(Uint8Array.from(atob(saved.progress), (c) => c.charCodeAt(0)));
  } catch { /* not ours: start fresh */ }
  quiz.set(Number(saved.topic ?? -1), Number(saved.level ?? 1));
}

function run(wasm: ArrayBuffer) {
  const core = new Core(new WebAssembly.Module(wasm));
  const quiz = new Quiz(core, crypto.getRandomValues(new Uint32Array(1))[0]!), study = new Study(core);
  const saved = load();
  restore(quiz, saved);
  const names = core.sounds();
  let voice = Number(saved.sound) in names ? Number(saved.sound) : 0;

  const page: Page = {
    sound: new Sound(wasm),
    keys: drawKeys,
    save() {
      const { level, drill } = quiz.view();
      const data: Saved = { progress: btoa(String.fromCharCode(...quiz.progress)), level, topic: drill, sound: voice };
      try { localStorage.setItem(STORE, JSON.stringify(data)); } catch { /* private window: this visit only */ }
    },
  };
  const sound = page.sound;
  sound.choose(voice);
  const held = new Map<number | string, number>();                // a pointer, a computer key or a MIDI note: its note
  let panel: Panel | undefined;                                   // none yet: the menu

  /* ---- the piano ---- */
  const keys = new Map<number, HTMLElement>();
  for (let note = 60; note <= 84; note++) {
    const black = [1, 3, 6, 8, 10].includes(note % 12);
    const key = make("div", `key ${black ? "black" : "white"}${note > 72 ? " wide" : ""}`, note % 12 ? "" : "C");
    key.dataset["note"] = String(note);
    if (black) {                                                  // on the line between the white keys beside it
      const before = [0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6][note % 12]! + 1 + 7 * Math.floor((note - 60) / 12);
      key.style.left = `calc((${before} - .31) * 100% / var(--whites))`;
    }
    keys.set(note, key);
    $("piano").append(key);
  }
  function drawKeys() {
    const down = new Set(held.values());
    for (const [note, key] of keys) {
      key.dataset["look"] = panel?.look(note) ?? "";
      key.classList.toggle("down", down.has(note));
    }
  }
  const isMidi = (id: number | string) => typeof id === "string" && id.startsWith("midi");
  function press(id: number | string, note: number) {
    if (!panel || held.get(id) === note) return;
    release(id);
    held.set(id, note);
    sound.on(note);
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
    connectMidi((note) => press(`midi ${note}`, note), (note) => release(`midi ${note}`),
      (n) => text($("midi"), n ? "MIDI keyboard connected" : "Plug in a MIDI keyboard"))
      .catch(() => text($("midi"), "MIDI is not allowed here"));
  };
  $("midi").hidden = !hasMidi();
  $("midi").addEventListener("click", midi);
  void midiAllowed().then((yes) => { if (yes && hasMidi()) midi(); });

  /* ---- the modes ---- */
  const quizzes = quizPanel(quiz, page);
  const panels: Record<string, Panel> = {
    explore: explorePanel(study, page), circle: circlePanel(study, page), quiz: quizzes, ear: quizzes,
    identify: identifyPanel(study, page), progress: progressPanel(quiz, page) };
  const modes = $<HTMLSelectElement>("mode");
  function go(mode: string) {
    const first = !panel;
    for (const id of [...held.keys()]) release(id);
    panel?.leave?.();
    sound.stop();
    panel = panels[mode]!;
    modes.value = document.body.dataset["mode"] = mode;
    $("menu").hidden = true;
    $("app").hidden = false;
    for (const el of document.querySelectorAll<HTMLElement>("[data-in]")) el.hidden = !el.dataset["in"]!.split(" ").includes(mode);
    panel.show(mode);
    drawKeys();
    if (first)                                                    // sound may start only now, in a tap
      sound.start().then(() => { if (mode === "ear" && panel === quizzes) quizzes.hear(); })
        .catch(() => text($("score"), "No sound here"));
  }
  for (const [mode, name, about] of MODES) {
    const b = make("button", `to ${mode}`, name);
    b.dataset["mode"] = mode;
    b.append(make("small", "", about));
    b.addEventListener("click", () => go(mode));
    $("modes").append(b);
    modes.append(new Option(name, mode));
  }
  modes.addEventListener("change", () => go(modes.value));
  $("hear").addEventListener("click", () => panel?.hear());
  $("main").addEventListener("click", () => panel?.main?.());
  $("back").addEventListener("click", () => panel?.step(-1));
  $("forward").addEventListener("click", () => panel?.step(1));

  const sounds = $<HTMLSelectElement>("sound");
  names.forEach((n, i) => sounds.append(new Option(calm(n), String(i))));
  sounds.value = String(voice);
  sounds.addEventListener("change", () => { voice = Number(sounds.value); sound.choose(voice); page.save(); });

  /* a computer's keyboard: 1 to 4, Enter, the arrows, Space, and two rows as a piano */
  const PIANO = "awsedftgyhujk";
  window.addEventListener("keydown", (e) => {
    if (!panel || e.repeat || e.ctrlKey || e.metaKey || e.altKey || e.target instanceof HTMLSelectElement) return;
    const note = PIANO.indexOf(e.key.toLowerCase());
    const button = e.target instanceof HTMLButtonElement && !e.target.classList.contains("answer");
    if (e.key >= "1" && e.key <= "4") { if (panel === quizzes) $("answers").querySelectorAll("button")[Number(e.key) - 1]?.click(); }
    else if (e.key === "Enter" && !button && !$("main").hidden) { e.preventDefault(); panel.main?.(); }
    else if (e.key === "ArrowLeft") panel.step(-1);
    else if (e.key === "ArrowRight") panel.step(1);
    else if (e.key === " " && !(e.target instanceof HTMLButtonElement)) { e.preventDefault(); panel.hear(); }
    else if (note >= 0) press(e.code, 60 + note);
  });
  window.addEventListener("keyup", (e) => release(e.code));
  window.addEventListener("blur", () => { for (const id of [...held.keys()]) release(id); });
  window.addEventListener("pointerdown", () => { if (panel) void sound.start().catch(() => {}); });   // after a call, say

  const tick = () => {                                            // (the browser stops it while the page is hidden)
    panel?.tick?.(held.size > 0);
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
