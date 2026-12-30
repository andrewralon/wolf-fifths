// SPDX-License-Identifier: MPL-2.0
// The web app's C core as the page and the worklet use it, under Node: node platforms/web/tests/core_test.mjs
import { readFileSync } from "node:fs";
import { Quiz, ASK, RIGHT, WRONG, HEAR, NEW, SCORED } from "../build/app/core.js";

const wasm = readFileSync(new URL("../build/app/core.wasm", import.meta.url));
let checks = 0, fails = 0;
const check = (ok, what) => { checks++; if (!ok) { fails++; console.log("  FAIL", what); } };
const pcs = (mask) => [...Array(12).keys()].filter((i) => mask >> i & 1);
const module = new WebAssembly.Module(wasm);
check(!WebAssembly.Module.imports(module).length, "it asks nothing of the page");

/* every topic, level and mode: the view is sound JSON, and what it calls right is right */
for (const ear of [false, true]) for (let level = 1; level <= 3; level++) for (let topic = -1; topic < (ear ? 3 : 6); topic++) {
  const quiz = new Quiz(module, 1 + level * 100 + topic);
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
  const quiz = new Quiz(module, 9);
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
  const a = new Quiz(module, 3), b = new Quiz(module, 4);
  a.start(true);
  a.pick(a.view().right);
  const saved = a.progress;
  check(b.restore(saved) && b.view().streak === 1, "progress comes back");
  check(!b.restore(saved.slice(1)), "the wrong length is refused");
  saved.fill(255);
  check(!b.restore(saved) && b.view().streak === 0, "nonsense is refused, and it starts over");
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
  new Quiz(module, 1).sounds().forEach((name, i) => {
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
