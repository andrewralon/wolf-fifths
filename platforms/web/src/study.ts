// SPDX-License-Identifier: MPL-2.0
// Explore, Circle, Identify and Progress.
import type { Circle, Quiz, Shape, Study } from "./core.js";
import { $, calm, type Look, make, type Page, type Panel, say, text, TOPICS } from "./page.js";

const steps = (back: string, forward: string, main: string) => {   // the row of buttons above the piano
  $("back").setAttribute("aria-label", back);
  $("forward").setAttribute("aria-label", forward);
  for (const id of ["back", "forward", "hear"]) $<HTMLButtonElement>(id).disabled = false;
  $("main").hidden = !main;
  text($("main"), main);
  text($("score"), "");
};
const lit = (s: Shape, note: number): Look => note % 12 === s.root ? "root" : s.lit >> note % 12 & 1 ? "tone" : "";

/** A chord or a scale, or what is held: its name, its notes with their degrees, and a line about it. */
function card(s: Shape, empty = "") {
  text($("title"), s.title || empty);
  $("title").classList.toggle("empty", !s.title);
  text($("name"), s.name);
  $("degrees").replaceChildren(...s.notes.map((n, i) => {
    const box = make("span", `note ${i ? "tone" : "root"}`, n.name);
    box.append(make("small", "", n.degree));
    return box;
  }));
  text($("line"), s.line);
}

export function explorePanel(study: Study, page: Page): Panel {
  const root = $<HTMLSelectElement>("root"), kind = $<HTMLSelectElement>("kind");
  const { roots, chords, scales } = study.lists();
  roots.forEach((r, i) => root.append(new Option(r, String(i))));
  for (const [label, names, scale] of [["Chords", chords, 0], ["Scales", scales, 1]] as const) {
    const group = document.createElement("optgroup");
    group.label = label;
    names.forEach((n, i) => group.append(new Option(calm(n), `${scale} ${i}`)));
    kind.append(group);
  }
  let inversion = 0, s = study.shape(0, false, 0, 0);
  const scale = () => kind.value.startsWith("1");
  const draw = () => {
    s = study.shape(Number(root.value), scale(), Number(kind.value.slice(2)), inversion);
    card(s);
    $("main").hidden = scale();
    say(`${s.title} ${s.name}, ${s.line}: ${s.notes.map((n) => n.name).join(" ")}`);
    page.keys();
  };
  const hear = () => page.sound.play(s.midi, scale() ? 260 : 190, !scale());
  root.addEventListener("change", () => { draw(); hear(); });
  kind.addEventListener("change", () => { inversion = 0; draw(); hear(); });
  return {
    show() { steps("The one before", "The next one", "Invert"); draw(); },
    look: (note) => lit(s, note),
    hear,
    step(e) {
      kind.selectedIndex = (kind.selectedIndex + e + kind.options.length) % kind.options.length;
      inversion = 0;
      draw();
      hear();
    },
    main() { if (scale()) return; inversion = (inversion + 1) % s.notes.length; draw(); hear(); },
  };
}

export function circlePanel(study: Study, page: Page): Panel {
  const SVG = "http://www.w3.org/2000/svg";
  let key = 0, degree = 0, c: Circle = study.circle(0, 0);
  const hear = () => page.sound.play(c.midi, 190, true);
  const go = (k: number, d: number) => { key = k; degree = d; draw(); hear(); };

  /* twelve wedges: the major key outside, its relative minor inside */
  const at = (place: number, r: number) => {
    const a = (place * 30 - 90) * Math.PI / 180;
    return [100 + r * Math.cos(a), 100 + r * Math.sin(a)] as const;
  };
  const P = (place: number, r: number) => at(place, r).map((x) => x.toFixed(2)).join(" ");
  const label = (cls: string, x: number, y: number) => {
    const t = document.createElementNS(SVG, "text");
    t.setAttribute("class", cls);
    t.setAttribute("x", x.toFixed(2));
    t.setAttribute("y", y.toFixed(2));
    return t;
  };
  const wedges = Array.from({ length: 12 }, (_, i) => {
    const g = document.createElementNS(SVG, "g");
    g.setAttribute("role", "button");
    g.setAttribute("tabindex", "0");
    const path = document.createElementNS(SVG, "path");
    path.setAttribute("d", `M${P(i - .5, 98)}A98 98 0 0 1 ${P(i + .5, 98)}L${P(i + .5, 34)}A34 34 0 0 0 ${P(i - .5, 34)}Z`);
    const major = label("major", ...at(i, 81)), minor = label("minor", ...at(i, 52));
    g.append(path, major, minor);
    const choose = () => go(study.keyAt(key, i), 0);
    g.addEventListener("click", choose);
    g.addEventListener("keydown", (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); e.stopPropagation(); choose(); } });
    $("ring").append(g);
    return { g, major, minor };
  });
  const sign = label("sign", 100, 100);
  $("ring").append(sign);
  const chords = Array.from({ length: 7 }, (_, d) => {
    const b = make("button", "chord");
    b.append(make("small", ""), make("span", ""));
    b.addEventListener("click", () => go(key, d));
    $("chords").append(b);
    return b;
  });

  function draw() {
    c = study.circle(key, degree);
    const here = (key + 12) % 12;
    wedges.forEach(({ g, major, minor }, i) => {
      const d = (i - here + 12) % 12;                             // I, V and IV, and their minors inside, are the key's own
      g.setAttribute("class", d === 0 ? "here" : d === 1 || d === 11 ? "near" : "");
      g.setAttribute("aria-pressed", String(d === 0));
      g.setAttribute("aria-label", `${c.keys[i]!.major} major`);
      text(major, c.keys[i]!.major);
      text(minor, c.keys[i]!.minor);
    });
    text(sign, c.signature ? `${Math.abs(c.signature)}${c.signature < 0 ? "b" : "#"}` : "0");
    text($("key"), c.title);
    chords.forEach((b, d) => {
      text(b.children[0]!, c.chords[d]!.degree);
      text(b.children[1]!, c.chords[d]!.name);
      b.setAttribute("aria-pressed", String(d === degree));
    });
    say(`${c.title}, ${c.chords[degree]!.name}`);
    page.keys();
  }
  return {
    show() { steps("A 5th down", "A 5th up", ""); draw(); },
    look: (note) => lit(c, note),
    hear,
    step(e) { go(study.keyAt(key, (key + 12 + e) % 12), 0); },
  };
}

/** The keys on the page stay down until they are tapped again: a mouse has one finger. MIDI: what is held, and it stays. */
export function identifyPanel(study: Study, page: Page): Panel {
  const notes = new Set<number>(), midiHeld = new Set<number>();
  let s = study.identify([]);
  const draw = () => {
    s = study.identify([...notes]);
    card(s, "PLAY SOME NOTES");
    $("main").hidden = !notes.size;
    $<HTMLButtonElement>("hear").disabled = !notes.size;
    if (notes.size) say(`${s.title} ${s.name}`);
    page.keys();
  };
  return {
    show() {
      steps("", "", "Clear");
      $<HTMLButtonElement>("back").disabled = $<HTMLButtonElement>("forward").disabled = true;
      draw();
    },
    look: (note) => !notes.has(note) ? "" : note % 12 === s.root ? "root" : "tone",
    press(note, midi) {
      if (midi) {
        if (!midiHeld.size) notes.clear();                        // a new chord
        midiHeld.add(note);
        notes.add(note);
      } else if (!notes.delete(note) && notes.size < 8) notes.add(note);
      draw();
    },
    release(note, midi) { if (midi) midiHeld.delete(note); },
    leave() { midiHeld.clear(); },
    hear() { if (s.midi.length) page.sound.play(s.midi, 190, true); },
    step() {},
    main() { notes.clear(); draw(); },
  };
}

export function progressPanel(quiz: Quiz, page: Page): Panel {
  const draw = () => {
    const t = quiz.totals();
    $("totals").replaceChildren(...t.topics.map(({ seen, percent }, i) => {
      const row = make("div", `total${seen ? "" : " none"}`), bar = make("span", "bar"), fill = make("span", "");
      fill.style.width = `${percent}%`;
      fill.className = percent >= 80 ? "good" : percent >= 50 ? "fair" : "poor";
      bar.append(fill);
      row.append(make("span", "", TOPICS[i]), bar, make("span", "percent", seen ? `${percent}%` : "-"));
      return row;
    }));
    text($("streaks"), `STREAK ${t.streak}   BEST ${t.best}`);
    text($("review"), t.review.length ? `To review: ${t.review.map(calm).join(", ")}` : "Nothing to review yet");
    $<HTMLButtonElement>("forget").disabled = !t.topics.some((x) => x.seen);
  };
  $("forget").addEventListener("click", () => {
    if (!confirm("Forget your progress and start over?")) return;
    quiz.forget();
    page.save();
    draw();
  });
  return { show() { text($("score"), ""); draw(); }, look: () => "", hear() {}, step() {} };
}
