// SPDX-License-Identifier: MPL-2.0
// The page: what is shown, and what the player does. The quiz itself is in the C core.
import { ASK, HEAR, NEW, Quiz, RIGHT, SCORED, STOP, VERDICT, WRONG, type View } from "./core.js";
import { connectMidi, hasMidi, midiAllowed } from "./midi.js";
import { Sound } from "./sound.js";

const TOPICS = ["Intervals", "Chords", "Scales", "Key signatures", "Circle of fifths", "Chords in keys"];
const EAR_TOPICS = 3;                                             // the first ones
const STORE = "wolf-fifths-app";

const $ = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;
const text = (el: HTMLElement, s: string) => { if (el.textContent !== s) el.textContent = s; };
const make = (tag: string, cls: string, s = "") => {
  const el = document.createElement(tag);
  el.className = cls;
  el.textContent = s;
  return el;
};

/* ---- saved in this browser ---- */
interface Saved { progress?: string; level?: number; topic?: number; sound?: number }
function load(): Saved {
  try { return (JSON.parse(localStorage.getItem(STORE) ?? "{}") ?? {}) as Saved; } catch { return {}; }
}
function save(quiz: Quiz, sound: number) {
  const { level, drill } = quiz.view();
  const saved: Saved = { progress: btoa(String.fromCharCode(...quiz.progress)), level, topic: drill, sound };
  try { localStorage.setItem(STORE, JSON.stringify(saved)); } catch { /* private window: this visit only */ }
}
function restore(quiz: Quiz, saved: Saved) {
  try {
    if (saved.progress) quiz.restore(Uint8Array.from(atob(saved.progress), (c) => c.charCodeAt(0)));
  } catch { /* not ours: start fresh */ }
  quiz.set(Number(saved.topic ?? -1), Number(saved.level ?? 1));
}

function run(wasm: ArrayBuffer) {
  const quiz = new Quiz(new WebAssembly.Module(wasm), crypto.getRandomValues(new Uint32Array(1))[0]!);
  const sound = new Sound(wasm);
  const saved = load();
  restore(quiz, saved);
  const names = quiz.sounds();
  let voice = Number(saved.sound) in names ? Number(saved.sound) : 0;
  sound.choose(voice);
  const held = new Map<number | string, number>();                // a pointer or a computer key: its note
  let on = false;                                                 // past the first screen

  /* ---- after everything that can change the quiz ---- */
  function update() {
    const out = quiz.out();
    if (!out) return;
    const v = quiz.view();
    if (out & STOP) sound.stop();
    if (out & HEAR) sound.hear(v);
    if (out & SCORED) save(quiz, voice);
    draw(v);
    if (out & VERDICT) say(v.missed ? `The answer: ${v.byKeys ? v.notes.map((n) => n.name).join(" ") : v.choices[v.right]}` : "Correct");
    else if (out & NEW) say(`${v.prompt} ${v.detail}`);
  }
  const say = (s: string) => text($("said"), s);

  /* ---- drawing ---- */
  const answers = [0, 1, 2, 3].map((i) => {
    const b = make("button", "answer");
    b.addEventListener("click", () => { quiz.pick(i); update(); });
    $("answers").append(b);
    return b;
  });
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

  function draw(v: View) {
    const asking = v.state === ASK;
    document.body.dataset["mode"] = v.ear ? "ear" : "quiz";
    $("quiz").setAttribute("aria-pressed", String(!v.ear));
    $("ear").setAttribute("aria-pressed", String(!!v.ear));
    text($("score"), v.inHistory ? `History ${v.at + 1}/${v.answered}` : `${v.score}/${v.done}   Streak ${v.streak}`);
    text($("prompt"), v.live ? v.prompt : "NOTHING TO ASK");
    text($("detail"), v.live ? v.detail || "LISTEN" : "CHOOSE ANOTHER TOPIC");

    $("answers").hidden = !!v.byKeys;
    answers.forEach((b, i) => {
      const right = !asking && i === v.right, picked = !asking && i === v.chosen;
      text(b, v.choices[i] ?? "");
      b.className = `answer${right ? (v.state === RIGHT ? " good" : " mark") : picked ? " bad" : asking ? "" : " dim"}`;
      b.setAttribute("aria-disabled", String(!asking));
      if (asking) b.removeAttribute("aria-label");
      else b.setAttribute("aria-label", `${v.choices[i]}${right ? ", the right answer" : picked ? ", your answer" : ""}`);
    });
    $("build").hidden = !v.byKeys;
    $("notes").replaceChildren(...v.notes.filter((n) => n.got || !asking || !v.hideCount).map((n) =>
      make("span", `note${n.got ? " good" : asking ? "" : " bad"}`, n.got || !asking ? n.name : "")));
    text($("verdict"), v.state === RIGHT ? "CORRECT" : v.state === WRONG ? (v.shown ? "THAT IS THE ANSWER" : "FOUND IT, WITH A SLIP")
      : v.missed ? "NOT THAT ONE. KEEP GOING" : "PLAY IT BELOW, IN ANY OCTAVE");
    $("verdict").className = v.state === RIGHT ? "good" : asking && v.missed ? "bad" : asking ? "" : "warn";

    ($("back") as HTMLButtonElement).disabled = !v.canGoBack;
    ($("forward") as HTMLButtonElement).disabled = !v.inHistory && asking;
    ($("hear") as HTMLButtonElement).disabled = !v.live;
    $("next").hidden = asking && !v.canReveal;
    text($("next"), asking ? "Show answer" : v.inHistory ? "Back to quiz" : "Next");

    ($("topic") as HTMLSelectElement).value = String(v.drill);
    for (const o of ($("topic") as HTMLSelectElement).options) o.hidden = o.disabled = !!v.ear && Number(o.value) >= EAR_TOPICS;
    ($("level") as HTMLSelectElement).value = String(v.level);

    /* the keys: any octave counts, so a note lights in each. The answer once there is one, or help after a slip */
    const answer = v.midi.reduce((m, n) => m | 1 << n % 12, 0);
    const lit = asking || !v.live ? 0 : v.byKeys ? v.wanted || answer : answer;
    const down = new Set(held.values());
    for (const [note, key] of keys) {
      const bit = 1 << note % 12;
      key.classList.toggle("good", !!(lit & bit) || (asking && !!(v.got & bit)));
      key.classList.toggle("hint", asking && !!v.missed && !!(v.wanted & ~v.got & bit));
      key.classList.toggle("bad", v.badKey === note);
      key.classList.toggle("down", down.has(note));
    }
  }

  /* ---- playing ---- */
  function press(id: number | string, note: number) {
    if (held.get(id) === note) return;
    release(id);
    held.set(id, note);
    sound.on(note);
    quiz.note(note);
    update();
    draw(quiz.view());
  }
  function release(id: number | string) {
    const note = held.get(id);
    if (note === undefined) return;
    held.delete(id);
    if (![...held.values()].includes(note)) sound.off(note);
    draw(quiz.view());
  }
  const noteAt = (e: PointerEvent) => {
    const el = document.elementFromPoint(e.clientX, e.clientY);
    return el instanceof HTMLElement && el.dataset["note"] ? Number(el.dataset["note"]) : undefined;
  };
  $("piano").addEventListener("pointerdown", (e) => {
    const note = noteAt(e);
    if (note !== undefined) press(e.pointerId, note);
  });
  for (const type of ["pointerup", "pointercancel"] as const)
    window.addEventListener(type, (e) => release(e.pointerId));
  $("piano").addEventListener("contextmenu", (e) => e.preventDefault());

  /* a MIDI keyboard: asked for once, by a tap; after that it connects by itself */
  const midi = () => {
    connectMidi((note) => { if (on) press(`midi ${note}`, note); }, (note) => release(`midi ${note}`),
      (n) => text($("midi"), n ? "MIDI keyboard connected" : "Plug in a MIDI keyboard"))
      .catch(() => text($("midi"), "MIDI is not allowed here"));
  };
  $("midi").hidden = !hasMidi();
  $("midi").addEventListener("click", midi);
  void midiAllowed().then((yes) => { if (yes && hasMidi()) midi(); });

  /* ---- the controls ---- */
  const start = (ear: boolean) => {
    void sound.start().then(() => { if (on && ear && quiz.view().state === ASK) sound.hear(quiz.view()); })
      .catch(() => text($("trouble"), "No sound in this browser."));
    on = true;
    $("first").hidden = true;
    $("app").hidden = false;
    quiz.start(ear);
    update();
  };
  $("start-quiz").addEventListener("click", () => start(false));
  $("start-ear").addEventListener("click", () => start(true));
  $("quiz").addEventListener("click", () => { if (quiz.view().ear) { quiz.start(false); update(); } });
  $("ear").addEventListener("click", () => { if (!quiz.view().ear) { quiz.start(true); update(); } });
  const next = () => { if (quiz.view().state === ASK) quiz.reveal(); else quiz.goOn(); update(); };
  $("next").addEventListener("click", next);
  $("hear").addEventListener("click", () => sound.hear(quiz.view()));
  $("back").addEventListener("click", () => { quiz.history(-1); update(); });
  $("forward").addEventListener("click", () => { quiz.history(1); update(); });

  ["All topics", ...TOPICS].forEach((t, i) => $("topic").append(new Option(t, String(i - 1))));
  names.forEach((n, i) => $("sound").append(new Option(n[0] + n.slice(1).toLowerCase(), String(i))));
  ($("sound") as HTMLSelectElement).value = String(voice);
  const practise = () => {
    quiz.set(Number(($("topic") as HTMLSelectElement).value), Number(($("level") as HTMLSelectElement).value));
    save(quiz, voice);
    update();
  };
  $("topic").addEventListener("change", practise);
  $("level").addEventListener("change", practise);
  $("sound").addEventListener("change", () => {
    voice = Number(($("sound") as HTMLSelectElement).value);
    sound.choose(voice);
    save(quiz, voice);
  });

  /* a computer's keyboard: 1 to 4, Enter, the arrows, Space, and two rows as a piano */
  const PIANO = "awsedftgyhujk";
  window.addEventListener("keydown", (e) => {
    if (!on || e.repeat || e.ctrlKey || e.metaKey || e.altKey || e.target instanceof HTMLSelectElement) return;
    const note = PIANO.indexOf(e.key.toLowerCase());
    const control = e.target instanceof HTMLButtonElement && !e.target.classList.contains("answer");
    if (e.key >= "1" && e.key <= "4") quiz.pick(Number(e.key) - 1);
    else if (e.key === "Enter" && !control && quiz.view().state !== ASK) { e.preventDefault(); quiz.goOn(); }
    else if (e.key === "ArrowLeft") quiz.history(-1);
    else if (e.key === "ArrowRight") quiz.history(1);
    else if (e.key === " " && !(e.target instanceof HTMLButtonElement)) { e.preventDefault(); sound.hear(quiz.view()); }
    else if (note >= 0) press(e.code, 60 + note);
    update();
  });
  window.addEventListener("keyup", (e) => release(e.code));
  window.addEventListener("blur", () => { for (const id of [...held.keys()]) release(id); });
  window.addEventListener("pointerdown", () => { if (on) void sound.start().catch(() => {}); });   // after a call, say

  const tick = () => {                                            // (the browser stops it while the page is hidden)
    if (on) { quiz.tick(held.size > 0); update(); }
    requestAnimationFrame(tick);
  };
  tick();
  keepOffline(() => !on);
  for (const id of ["start-quiz", "start-ear"]) ($(id) as HTMLButtonElement).disabled = false;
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
