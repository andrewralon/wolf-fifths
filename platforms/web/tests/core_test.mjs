// SPDX-License-Identifier: MPL-2.0
// The web app's C core as the page and the worklet use it, under Node: node platforms/web/tests/core_test.mjs
import { readFileSync } from "node:fs";
import { Core, Quiz, Study, ASK, RIGHT, WRONG, HEAR, NEW, SCORED } from "../build/app/core.js";

const wasm = readFileSync(new URL("../build/app/core.wasm", import.meta.url));
let checks = 0, fails = 0;
const check = (ok, what) => { checks++; if (!ok) { fails++; console.log("  FAIL", what); } };
const pcs = (mask) => [...Array(12).keys()].filter((i) => mask >> i & 1);
const module = new WebAssembly.Module(wasm);
check(!WebAssembly.Module.imports(module).length, "it asks nothing of the page");

/* every topic, level and mode: the view is sound JSON, and what it calls right is right */
for (const ear of [false, true]) for (let level = 1; level <= 3; level++) for (let topic = -1; topic < (ear ? 3 : 6); topic++) {
  const quiz = new Quiz(new Core(module), 1 + level * 100 + topic);
  quiz.start(ear);
  quiz.set(topic, level);
  for (let i = 0; i < 40; i++) {
    const at = `${ear ? "ear" : "quiz"} level ${level} topic ${topic} question ${i}`;
    let v = quiz.view();
    quiz.out();
    check(v.live && v.state === ASK && v.prompt && (topic < 0 || v.topic === topic) && v.level === level, `${at}: asked`);
    check(v.midi.length >= 2 && v.midi.every((n) => n >= 48 && n <= 96), `${at}: it sounds`);
    check(v.byKeys ? !v.choices.length && v.notes.length : v.choices.length === 4 && new Set(v.choices).size === 4, `${at}: answers`);
    check(!ear || !v.byKeys && !v.detail, `${at}: by ear, nothing is given away`);
    if (v.byKeys) {
      for (let n = 0; n < 20 && v.state === ASK; n++) { quiz.note(60 + pcs(v.wanted & ~v.got)[0]); v = quiz.view(); }
      check(v.notes.every((n) => n.got), `${at}: every note is filled in`);
    } else { quiz.pick(v.right); v = quiz.view(); }
    check(v.state === RIGHT && v.done === i + 1 && v.score === i + 1 && v.streak === i + 1, `${at}: right`);
    check(!ear || v.detail, `${at}: what it was`);
    quiz.goOn();
  }
}

/* a miss, showing the answer, the history */
{
  const quiz = new Quiz(new Core(module), 9);
  quiz.start(false);
  while (!quiz.view().byKeys) quiz.set(-1, 1);
  quiz.out();
  let v = quiz.view();
  quiz.note(60 + pcs(~v.wanted & 0xfff)[0]);
  v = quiz.view();
  check(v.missed && v.canReveal && v.badKey >= 60 && quiz.out() & SCORED, "a slip");
  quiz.reveal();
  check(quiz.view().state === WRONG && quiz.view().shown && quiz.out() & HEAR, "shown, and heard");
  quiz.goOn();
  check(quiz.view().state === ASK && quiz.out() & NEW && quiz.view().canGoBack, "on");
  quiz.history(-1);
  check(quiz.view().inHistory && quiz.view().shown, "back");
}

/* progress: out, in, and refused when it is damaged */
{
  const a = new Quiz(new Core(module), 3), b = new Quiz(new Core(module), 4);
  a.start(true);
  a.pick(a.view().right);
  const saved = a.progress;
  check(b.restore(saved) && b.view().streak === 1, "progress comes back");
  check(!b.restore(saved.slice(1)), "the wrong length is refused");
  saved.fill(255);
  check(!b.restore(saved) && b.view().streak === 0, "nonsense is refused, and it starts over");
}

/* the study modes: every shape on every root, every key, and names for what is held */
{
  const study = new Study(new Core(module)), { roots, chords, scales } = study.lists();
  check(roots.length === 18 && chords.length > 10 && scales.length > 10, "lists");
  for (let r = 0; r < roots.length; r++) for (const scale of [false, true]) (scale ? scales : chords).forEach((name, i) => {
    const s = study.shape(r, scale, i, 1), bits = s.midi.reduce((m, n) => m | 1 << n % 12, 0);
    check(s.name === name && s.title.startsWith(roots[r]) && s.lit === bits && s.lit >> s.root & 1, `${roots[r]} ${name}`);
    check(s.midi.every((n, k) => !k || n > s.midi[k - 1]), `${roots[r]} ${name}: upwards`);
    check(scale ? s.line.includes("W") : s.line === "1ST INVERSION" && s.title.includes("/"), `${roots[r]} ${name}: ${s.line}`);
  });
  check(study.shape(0, false, 0, 9).line === "ROOT POSITION", "an inversion there isn't");
  for (let key = -7; key <= 7; key++) for (let d = 0; d < 7; d++) {
    const c = study.circle(key, d);
    check(c.signature === key && c.keys.length === 12 && c.chords.length === 7 && c.midi.length === 3, `key ${key} degree ${d}`);
    check(study.keyAt(key, (key + 12) % 12) === key && c.title === c.keys[(key + 12) % 12].major + " MAJOR", `key ${key} is in its place`);
  }
  check(study.circle(0, 0).chords.map((c) => c.degree).join(" ") === "I ii iii IV V vi vii°", "the numerals");
  check(study.keyAt(7, 8) === -4 && study.keyAt(0, 11) === -1, "around the circle");
  const names = (...n) => { const s = study.identify(n); return [s.title, s.name, s.line].join("|"); };
  check(names(67, 60, 64) === "C|MAJOR|", "C E G, in any order");
  check(names(64, 67, 72) === "C/E|MAJOR|", "an inversion");
  check(names(60, 64, 67, 69) === "C6|MAJOR 6|ALSO Am7", "two names");
  check(names(60, 67) === "C G|PERFECT 5TH|" && names(60, 61) === "C Db|MINOR 2ND|" && names(60) === "C|ONE NOTE|" && names() === "||", "less than a chord");
  check(study.identify([60, 61, 62, 63, 64, 65, 66, 67, 68, 69]).midi.length === 8, "ten fingers");
}

/* the totals */
{
  const quiz = new Quiz(new Core(module), 5);
  quiz.start(true);
  quiz.pick((quiz.view().right + 1) % 4);
  let t = quiz.totals();
  check(t.topics.length === 6 && t.topics.reduce((n, x) => n + x.seen, 0) === 1 && t.review.length === 1, "a miss is there to review");
  quiz.forget();
  t = quiz.totals();
  check(!t.review.length && t.topics.every((x) => !x.seen), "forgotten");
}

/* the synth: each sound is heard, in tune, and ends */
{
  const c = new WebAssembly.Instance(module, {}).exports;
  c._initialize();
  c.synth_setup();
  const render = (blocks) => {
    const out = new Float64Array(blocks * 256);
    for (let b = 0; b < blocks; b++) {
      c.synth_run();
      const lr = new Int32Array(c.memory.buffer, c.synth_block(), 512);
      for (let i = 0; i < 256; i++) out[b * 256 + i] = lr[2 * i] / 8388608;
    }
    return out;
  };
  const peak = (x) => x.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
  const level = (x, hz) => {
    let re = 0, im = 0;
    x.forEach((v, i) => { re += v * Math.cos(2 * Math.PI * hz * i / 44100); im += v * Math.sin(2 * Math.PI * hz * i / 44100); });
    return Math.hypot(re, im) / x.length;
  };
  new Core(module).sounds().forEach((name, i) => {
    c.synth_choose(i);
    c.synth_note_on(69, 96);
    const x = render(100);
    check(peak(x) > 0.02 && peak(x) <= 1, `${name}: heard, peak ${peak(x).toFixed(3)}`);
    check(level(x, 440) > 4 * level(x, 466.16), `${name}: an A is an A`);
    c.synth_note_off(69);
    render(700);
    check(peak(render(20)) < 0.001, `${name}: ends`);
  });
}
console.log(`web core: ${checks} checks, ${fails} failures`);
process.exit(fails ? 1 : 0);
