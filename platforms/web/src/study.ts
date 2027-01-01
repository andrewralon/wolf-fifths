// SPDX-License-Identifier: MPL-2.0
// Explore, Learn, Circle, Identify, Progress and Settings.
import type { Core, Lesson, Progression, Quiz, Shape, Study } from "./core.js";
import { hasMidi } from "./midi.js";
import { $, calm, type Look, make, type Page, type Panel, say, text } from "./page.js";
import type { QuizPanel } from "./quiz.js";

const steps = (back: string, forward: string, main: string) => {   // the row of buttons above the piano
  $("back").setAttribute("aria-label", back);
  $("forward").setAttribute("aria-label", forward);
  for (const id of ["back", "forward", "hear"]) $<HTMLButtonElement>(id).disabled = false;
  $("main").hidden = !main;
  text($("main"), main);
};
const lit = (s: { root: number; lit: number }, note: number): Look => note % 12 === s.root ? "root" : s.lit >> note % 12 & 1 ? "tone" : "";

/** A chord or a scale, or what is held: its name, its notes with their degrees, and a line about it. */
function card(s: Shape, empty = "") {
  text($("title"), s.title || empty);
  $("title").classList.toggle("empty", !s.title);
  $("title").classList.toggle("long", s.title.length > 12);
  text($("name"), s.name);
  $("degrees").replaceChildren(...s.notes.map((n, i) => {
    const box = make("span", `note ${i ? "tone" : "root"}`, n.name);
    box.append(make("small", "", n.degree));
    return box;
  }));
  text($("line"), s.line);
  $("lines").replaceChildren();
  $("tune").replaceChildren();
  $("dots").replaceChildren();
}

export function explorePanel(core: Core, study: Study, page: Page): Panel {
  const kind = $<HTMLSelectElement>("kind");
  for (const [label, names, scale] of [["Chords", core.info.chords, 0], ["Scales", core.info.scales, 1]] as const) {
    const group = document.createElement("optgroup");
    group.label = label;
    names.forEach((n, i) => group.append(new Option(calm(n), `${scale} ${i}`)));
    kind.append(group);
  }
  let inversion = 0, s = study.shape(false, 0, 0);
  const scale = () => kind.value.startsWith("1");
  const draw = () => {
    s = study.shape(scale(), Number(kind.value.slice(2)), inversion);
    card(s);
    $("main").hidden = scale();
    say(`${s.title} ${s.name}, ${s.line}: ${s.notes.map((n) => n.name).join(" ")}`);
    page.keys();
  };
  const hear = () => page.sound.play(s.play);
  kind.addEventListener("change", () => { inversion = 0; draw(); hear(); });
  return {
    show() { steps("The one before", "The next one", "Invert"); draw(); },
    changed() { draw(); hear(); },
    look: (note) => lit(s, note),
    range: () => s,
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

const SVG = "http://www.w3.org/2000/svg";
const svg = (tag: string, attributes: Record<string, string | number>) => {
  const el = document.createElementNS(SVG, tag);
  for (const [k, v] of Object.entries(attributes)) el.setAttribute(k, String(v));
  return el;
};

/** A lesson for each scale: a few pages, a tune, and its questions, which are the quiz's. */
export function learnPanel(core: Core, study: Study, page: Page, quiz: QuizPanel): Panel {
  const { info } = core, lesson = $<HTMLSelectElement>("lesson");
  info.lessons.forEach((n, i) => lesson.append(new Option(calm(n), String(i))));
  let at = 0, trying = false, s: Lesson = study.lesson(0, 0);
  const last = () => s.pages - 1;

  function draw() {
    const i = Number(lesson.value), { learned } = core.settings;
    s = study.lesson(i, at);
    const title = s.title, notes = s.showNotes ? s.notes : [];
    card({ ...s, notes });
    $("title").classList.toggle("learned", !!s.learned);
    $("dots").replaceChildren(...Array.from({ length: s.pages }, (_, k) => make("i", k === at ? "here" : "")));
    $("lines").replaceChildren(...s.lines.map((l) => make("span", "", l + " ")));
    $("line").classList.toggle("steps", !!s.showSteps);
    if (s.isTune) tune();
    info.lessons.forEach((n, k) => text(lesson.options[k]!, `${learned >> k & 1 ? "✓ " : ""}${calm(n)}`));
    $<HTMLButtonElement>("back").disabled = !at;
    $<HTMLButtonElement>("forward").disabled = at === last();
    text($("main"), at === last() ? "Start" : "Next");
    say(`${title}. ${s.name}. ${s.showSteps ? s.line : ""} ${s.lines.join(" ")}${notes.map((n) => n.name).join(" ")}`);
    page.keys();
  }
  function tune() {                                               // it goes up and down as the notes do
    const pitch = s.play.map(([n]) => n), low = Math.min(...pitch), high = Math.max(...pitch);
    const [, start, length] = s.play[s.play.length - 1]!, all = start + length;
    const picture = svg("svg", { viewBox: "0 0 300 90", role: "img", "aria-label": "The tune, as it goes up and down" });
    for (const [n, t, l] of s.play)
      picture.append(svg("rect", { x: t * 300 / all, y: 82 - (n - low) * 78 / (high - low), width: Math.max(2, l * 300 / all), height: 6, rx: 2,
        class: n % 12 === s.root ? "root" : "" }));
    $("tune").replaceChildren(picture);
  }
  function go(to: number) {
    page.sound.stop();
    if (trying) page.view("learn");
    trying = false;
    s = study.lesson(Number(lesson.value), 0);                       // (not every lesson has as many pages)
    at = Math.max(0, Math.min(last(), to));
    steps("The page before", "The next page", "Next");
    draw();
  }
  lesson.addEventListener("change", () => go(0));
  return {
    show() { trying = false; go(at); },
    leave() { $("line").classList.remove("steps"); },
    changed() { if (trying) quiz.changed?.(); else draw(); },
    look: (note) => trying ? quiz.look(note) : lit(s, note),
    range: () => trying ? quiz.range!() : s,
    secret: () => trying && !!quiz.secret?.(),
    press(note, midi) { if (trying) quiz.press?.(note, midi); },
    hear() { if (trying) quiz.hear(); else page.sound.play(s.play); },
    step(e) { if (trying) quiz.step(e); else go(at + e); },
    main() {
      if (trying && quiz.done()) {
        lesson.selectedIndex = (lesson.selectedIndex + 1) % lesson.options.length;
        go(0);
      } else if (trying) quiz.main?.();
      else if (at < last()) go(at + 1);
      else { trying = true; page.sound.stop(); quiz.lesson(Number(lesson.value)); }
    },
    tick(holding) { if (trying) quiz.tick?.(holding); },
  };
}

export function circlePanel(core: Core, study: Study, page: Page): Panel {
  let degree = 0, c = study.circle(0);
  /* the second page: a progression. begun: how many of its notes have begun, three to a chord, while it plays */
  let second = false, p: Progression = study.progression(0, 0), begun = -1, ended = 0;
  const list = $<HTMLSelectElement>("progression");
  const step = (to: number) => { p = study.progression(p.at, to); draw(); };
  const pick = (i: number) => { begun = -1; page.sound.stop(); p = study.progression(i, 0); draw(); };
  const hear = () => {
    if (second) { step(0); begun = ended = 0; page.sound.play(p.play); }
    else page.sound.play(c.play);
  };
  list.addEventListener("change", () => { pick(list.selectedIndex); hear(); });
  const chord = (d: number) => { degree = d; draw(); hear(); };

  /* twelve wedges: the major key outside, its relative minor inside */
  const at = (place: number, r: number) => {
    const a = (place * 30 - 90) * Math.PI / 180;
    return [100 + r * Math.cos(a), 100 + r * Math.sin(a)] as const;
  };
  const P = (place: number, r: number) => at(place, r).map((x) => x.toFixed(2)).join(" ");
  const label = (cls: string, x: number, y: number) => svg("text", { class: cls, x: x.toFixed(2), y: y.toFixed(2) });
  const ring = (i: number, out: number, inside: number, minor: boolean) => {
    const g = svg("g", { role: "button", tabindex: 0 }), name = label(minor ? "minor" : "major", ...at(i, minor ? 52 : 81));
    g.append(svg("path", { d: `M${P(i - .5, out)}A${out} ${out} 0 0 1 ${P(i + .5, out)}L${P(i + .5, inside)}A${inside} ${inside} 0 0 0 ${P(i - .5, inside)}Z` }), name);
    const choose = () => { study.choose(i, minor); page.changed(); };
    g.addEventListener("click", choose);
    g.addEventListener("keydown", (e) => {
      const { key } = e as KeyboardEvent;
      if (key === "Enter" || key === " ") { e.preventDefault(); e.stopPropagation(); choose(); }
    });
    $("ring").append(g);
    return { g, name };
  };
  const majors = Array.from({ length: 12 }, (_, i) => ring(i, 98, 66, false));
  const minors = Array.from({ length: 12 }, (_, i) => ring(i, 66, 34, true));
  const sign = label("sign", 100, 100);
  $("ring").append(sign);
  $("relative").addEventListener("click", () => { core.relativeKey(); page.changed(); });
  $("parallel").addEventListener("click", () => { core.parallelKey(); page.changed(); });

  function draw() {
    c = study.circle(degree);
    const here = (c.signature + 12) % 12, { relative, parallel } = core.settings;
    for (const [wedges, minor] of [[majors, 0], [minors, 1]] as const) wedges.forEach(({ g, name }, i) => {
      const d = (i - here + 12) % 12, own = minor === c.minor;    // beside the key: its IV and V, and their relatives
      g.setAttribute("class", d === 0 ? own ? "here" : "other" : d === 1 || d === 11 ? own ? "near" : "beside" : "");
      g.setAttribute("aria-pressed", String(own && d === 0));
      const { major, minor: small } = c.keys[i]!;
      g.setAttribute("aria-label", minor ? `${small.slice(0, -1)} minor` : `${major} major`);
      text(name, minor ? small : major);
    });
    text(sign, c.signature ? `${Math.abs(c.signature)}${c.signature < 0 ? "b" : "#"}` : "0");
    text($("relative").lastElementChild!, calm(relative));
    text($("parallel").lastElementChild!, calm(parallel));
    $("chords").classList.toggle("nine", c.chords.length > 7);
    $("chords").replaceChildren(...c.chords.map((x, d) => {
      const b = make("button", "chord");
      b.append(make("small", "", x.degree), make("span", "", x.name));
      b.setAttribute("aria-pressed", String(d === c.degree));
      b.addEventListener("click", () => { chord(d); $("chords").querySelectorAll("button")[d]?.focus(); });
      return b;
    }));
    for (const [wedges, minor] of [[majors, 0], [minors, 1]] as const)
      wedges.forEach(({ g, name }, i) => {
        const now = second && i === p.place && minor === p.inner;
        g.classList.toggle("now", now);
        if (now) text(name, p.chords[p.step]!.name);              // as the chord is spelled: V of C# minor is G#, not Ab
      });
    $("relative").hidden = $("parallel").hidden = second;
    list.hidden = !second;
    text($("main"), second ? "Chords" : "Progressions");
    text($("heard"), second ? `${p.line} ${p.line2}` : "");
    $("chords").classList.toggle("bars", second && p.chords.length > 8);
    $("chords").classList.toggle("eight", second && p.chords.length === 8);
    if (second) walk();
    else say(`${c.title}, ${c.chords[c.degree]!.name}`);
    page.keys();
  }
  function walk() {
    if (list.options.length !== p.names.length || p.names.some((n, i) => list.options[i]!.text !== calm(n)))
      list.replaceChildren(...p.names.map((n) => new Option(calm(n))));
    list.selectedIndex = p.at;
    $("chords").classList.remove("nine");
    $("chords").replaceChildren(...p.chords.map((x, d) => {
      const b = make("button", "chord");
      b.append(make("small", "", x.degree), make("span", "", x.name));
      b.setAttribute("aria-pressed", String(d === p.step));
      b.addEventListener("click", () => { begun = -1; step(d); page.sound.play(p.one); $("chords").querySelectorAll("button")[d]?.focus(); });
      return b;
    }));
    if (begun < 1) say(`${p.name}: ${p.chords.map((x) => x.name).join(" ")}`);
  }
  function turn(to: boolean) {
    second = to;
    begun = -1;
    page.sound.stop();
    if (second) { steps("The progression before", "The next progression", "Chords"); p = study.progression(p.at, 0); }
    else steps("A 5th down", "A 5th up", "Progressions");
    draw();
  }
  return {
    show(_, again) { turn(!!again && !second); },
    leave() { begun = -1; },
    changed() {
      const { name, at } = p;
      p = study.progression(at, 0);
      if (!second) return chord(0);
      if (p.name !== name) p = study.progression(0, 0);           // the other kind of key has others
      begun = -1;
      page.sound.stop();
      draw();
    },
    look: (note) => lit(second ? p : c, note),
    range: () => second ? p : c,
    hear,
    stopped() { if (begun >= 0) { begun = -1; step(0); } },
    sounding(note, on) {
      if (begun < 0 || note < 0) return;
      if (on) { if (begun++ % 3 === 0) step(Math.floor((begun - 1) / 3)); }
      else if (++ended === p.play.length) { begun = -1; step(0); }        // and back to its beginning
    },
    step(e) { if (second) pick((p.at + e + p.names.length) % p.names.length); else { core.nextKey(e); page.changed(); } },
    main() { turn(!second); },
  };
}

/** The keys on the page stay down until they are tapped again: a mouse has one finger. MIDI: what is held, and it stays. */
export function identifyPanel(core: Core, study: Study, page: Page): Panel {
  const notes = new Set<number>(), midiHeld = new Set<number>();
  let s = study.identify([]);
  const draw = () => {
    s = study.identify([...notes]);
    card(s, core.info.hold);
    $("app").classList.toggle("nothing", !notes.size);
    $("main").hidden = !notes.size;
    $<HTMLButtonElement>("hear").disabled = !notes.size;
    if (notes.size) say(`${s.title} ${s.name}`);
    page.keys();
  };
  return {
    show() {                                                      // always from its first page
      notes.clear();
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
    leave() { midiHeld.clear(); $("app").classList.remove("nothing"); },
    hear() { if (s.midi.length) page.sound.play(s.play); },
    step() {},
    main() { notes.clear(); draw(); },
  };
}

export function progressPanel(quiz: Quiz, page: Page): Panel {
  const { info } = quiz.core;
  let topics = false;                                             // its second page
  const draw = () => {
    $("levels").hidden = topics;
    $("totals").hidden = $("review").hidden = $("forget").hidden = !topics;
    text($("page"), topics ? "Levels" : "Topics");
    const t = quiz.totals(), all = make("div", "total all"), done = make("span", "bar"), part = make("span", "");
    part.style.width = `${t.percent}%`;
    done.append(part);
    all.append(make("span", "", calm(info.complete)), done, make("span", "percent", `${t.percent}%`));
    const block = (minor: number) => {                            // a row for each level, and in it each key
      const grid = make("div", "sets"), at = t.keys.flatMap((k, i) => k.minor === minor ? [i] : []);
      grid.setAttribute("role", "table");
      const row = (...cells: HTMLElement[]) => { const r = make("div", "set-row"); r.setAttribute("role", "row"); r.append(...cells); grid.append(r); };
      const cell = (role: string, className: string, words: string) => { const c = make("span", className, words); c.setAttribute("role", role); return c; };
      row(cell("columnheader", "what", minor ? "Minor" : "Major"), ...at.map((i) => cell("columnheader", "of", t.keys[i]!.name)));
      t.levels.forEach((l, n) => row(cell("rowheader", "what", `${n + 1} ${calm(info.levels[n]!)}`), ...at.map((i) => {
        const { done, color } = l.sets[i]!, c = cell("cell", "set", "");
        c.style.background = color;
        c.setAttribute("aria-label", String(done));
        return c;
      })));
      return grid;
    };
    $("levels").replaceChildren(all, block(0), block(1));
    $("totals").replaceChildren(...t.topics.map(({ seen, percent, color }, i) => {
      const row = make("div", `total${seen ? "" : " none"}`), bar = make("span", "bar"), fill = make("span", "");
      fill.style.width = `${percent}%`;
      fill.style.background = color;
      bar.append(fill);
      row.append(make("span", "", calm(info.topics[i]!)), bar, make("span", "percent", seen ? `${percent}%` : "-"));
      return row;
    }));
    text($("streaks"), `${info.streak} ${t.streak}   ${info.best} ${t.best}`);
    text($("review"), t.review.length ? `${calm(info.review)}: ${t.review.map(calm).join(", ")}` : calm(info.noReview));
    $<HTMLButtonElement>("forget").disabled = !t.topics.some((x) => x.seen);
  };
  const turn = () => { topics = !topics; draw(); };
  $("page").addEventListener("click", turn);
  $("forget").addEventListener("click", () => {
    if (!confirm("Forget your progress and start over?")) return;
    quiz.forget();
    page.save();
    draw();
  });
  return { show(_, again) { topics = !!again && !topics; draw(); }, look: () => "", hear() {}, step() {} };
}

/** The rows are the core's: a switch, or a value to turn. */
export function settingsPanel(core: Core, page: Page): Panel {
  const turn = (row: number, e: number) => {
    if (!core.turn(row, e)) say("One topic stays on");
    page.changed();
  };
  const rows = core.settings.rows.map(({ name, isSwitch, onPage, forMidi, fm1Only }, i) => {
    const row = make("div", "setting"), value = make("button", "value");
    value.addEventListener("click", () => turn(i, 0));
    row.append(make("span", "", calm(name)));
    const arrow = (s: string, e: number, what: string) => {
      const b = make("button", "turn", s);
      b.setAttribute("aria-label", `${calm(name)}: ${what}`);
      b.addEventListener("click", () => turn(i, e));
      return b;
    };
    if (isSwitch) row.append(value);
    else row.append(arrow("‹", -1, "the one before"), value, arrow("›", 1, "the next one"));
    if (!onPage && !fm1Only && (!forMidi || hasMidi())) $("rows").append(row);
    return value;
  });
  const draw = () => core.settings.rows.forEach(({ name, value }, i) => {
    text(rows[i]!, calm(value));
    rows[i]!.setAttribute("aria-label", `${calm(name)}: ${calm(value)}`);
    rows[i]!.classList.toggle("off", value === "OFF");
  });
  return { show: draw, changed: draw, look: () => "", hear() {}, step() {} };
}
