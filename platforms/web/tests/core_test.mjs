// SPDX-License-Identifier: MPL-2.0
// The web app's C core as the page and the worklet use it, under Node: node platforms/web/tests/core_test.mjs
import { readFileSync } from "node:fs";
import { Core, Quiz, Study, ASK, RIGHT, WRONG, HEAR, NEW, SCORED, WON } from "../build/app/core.js";

const wasm = readFileSync(new URL("../build/app/core.wasm", import.meta.url));
let checks = 0, fails = 0;
const check = (ok, what) => { checks++; if (!ok) { fails++; console.log("  FAIL", what); } };
const pcs = (mask) => [...Array(12).keys()].filter((i) => mask >> i & 1);
const module = new WebAssembly.Module(wasm);
const quizOf = (seed) => new Quiz(new Core(module, seed));
check(!WebAssembly.Module.imports(module).length, "it asks nothing of the page");

/* every topic, level and mode: the view is sound JSON, and what it calls right is right */
for (const ear of [false, true]) for (let level = 1; level <= 5; level++) for (let topic = -1; topic < 7; topic++) {
  const quiz = quizOf(1 + level * 100 + topic);
  quiz.start(ear);
  quiz.core.level(level);
  quiz.drill(topic);
  const has = quiz.view().topics;
  if (topic >= 0 && !(has >> topic & 1)) { check(quiz.view().drill === -1, `level ${level} has nothing about topic ${topic}`); continue; }
  for (let i = 0; i < 40; i++) {
    const at = `${ear ? "ear" : "quiz"} level ${level} topic ${topic} question ${i}`;
    let v = quiz.view();
    quiz.out();
    if (v.won) { check(v.wonWhat.endsWith(`LEVEL ${level}`) && /^(ALL \d+ )?DONE/.test(v.wonScore) && (topic >= 0 || v.allPlaces === 20) && !v.live, `${at}: ${v.wonWhat}`); check(v.places === v.allPlaces && v.goOn === (ear ? "START OVER" : "NEXT KEY"), `${at}: ${v.goOn}`); break; }
    check(v.live && v.state === ASK && v.prompt && (topic < 0 || v.topic === topic) && v.level === level, `${at}: asked`);
    check(v.midi.length >= 2 && v.midi.every((n) => n >= 48 && n <= 96) && v.play.length >= v.midi.length, `${at}: it sounds`);
    check(v.byKeys ? !v.choices.length && v.notes.length : v.choices.length >= 2 && v.choices.length <= 4 && new Set(v.choices).size === v.choices.length, `${at}: answers`);
    check(v.high >= v.low + 12 && v.midi.every((n) => v.topic === 3 || v.topic === 5 || ear || n >= v.low && n <= v.high), `${at}: in reach`);
    check(!ear && v.topic !== 3 && v.topic !== 5 || v.low === 60 && v.high === 72, `${at}: the keys don't give it away`);
    check((v.startKey >= 0) === (!!v.byKeys && (v.topic === 2 || v.topic === 6)) && (v.startKey < 0 || v.startKey === v.low && v.wanted === 1 << v.low % 12), `${at}: where it starts`);
    check(!ear || !v.byKeys && v.detail === "LISTEN", `${at}: by ear, nothing is given away`);
    if (v.byKeys) {
      for (let n = 0; n < 20 && v.state === ASK; n++) { quiz.note(60 + pcs(v.wanted & ~v.got)[0]); v = quiz.view(); }
      check(v.notes.every((n) => n.got), `${at}: every note is filled in`);
    } else { quiz.pick(v.right); v = quiz.view(); }
    check(v.inKey === (ear ? 0 : 1) && v.allPlaces <= 20, `${at}: a set`);
    check(v.state === RIGHT && v.places === i + 1 && v.done === i + 1 && v.score === i + 1 && v.streak === i + 1, `${at}: right`);
    check(!ear || v.detail, `${at}: what it was`);
    quiz.goOn();
  }
}

/* a miss, showing the answer, the history */
{
  const quiz = quizOf(9);
  quiz.start(false);
  while (!quiz.view().byKeys) quiz.drill(-1);
  quiz.out();
  let v = quiz.view();
  quiz.note(60 + pcs(~v.wanted & 0xfff)[0]);
  v = quiz.view();
  check(!("hints" in v) && v.missed && v.canReveal && v.badKey >= 60 && quiz.out() & SCORED, "a slip");
  quiz.reveal();
  check(quiz.view().state === WRONG && quiz.view().shown && quiz.out() & HEAR, "shown, and heard");
  quiz.goOn();
  check(quiz.view().state === ASK && quiz.out() & NEW && quiz.view().canGoBack, "on");
  quiz.history(-1);
  check(quiz.view().inHistory && quiz.view().shown, "back");
}

/* a set to its end: nothing twice, the celebration, and over again */
{
  const quiz = quizOf(2), asked = new Set();
  quiz.start(false);
  quiz.drill(3);
  let v = quiz.view();
  while (!v.won) {
    check(!asked.has(v.prompt + v.detail), `not twice: ${v.prompt} ${v.detail}`);
    asked.add(v.prompt + v.detail);
    if (v.byKeys) while (v.state === ASK) { quiz.note(60 + pcs(v.wanted & ~v.got)[0]); v = quiz.view(); } else quiz.pick(v.right);
    quiz.goOn();
    v = quiz.view();
  }
  check(quiz.out() & WON && v.won && v.wonScore === `${asked.size > 1 ? `ALL ${asked.size} ` : ""}DONE.  SCORE ${asked.size}/${asked.size}`, "celebrated: " + v.prompt);
  quiz.tick(false);
  check(quiz.view().won, "it stays");
  quiz.goOn();
  check(quiz.view().live && !quiz.view().done, "and starts over");
}

/* what is saved: out, in, older versions', and refused when it is damaged */
{
  const a = quizOf(3), b = quizOf(4), core = b.core;
  a.start(true);
  a.pick(a.view().right);
  a.core.level(4); a.core.sound(3); a.core.key(-3, true);
  const saved = a.core.savedProgress, settings = a.core.savedSettings;
  check(core.restoreProgress(saved) && b.view().streak === 1, "progress comes back");
  check(core.restoreSettings(settings) && core.settings.level === 4 && core.settings.sound === 3 && core.settings.key === "C MINOR", "and the settings");
  check(!core.restoreProgress(saved.slice(1)), "the wrong length is refused");
  saved.fill(255); settings.fill(255);
  check(!core.restoreProgress(saved) && b.view().streak === 0, "nonsense is refused, and it starts over");
  check(!core.restoreSettings(settings) && core.settings.level === 1 && core.settings.sound === core.info.sounds[0].id, "of the settings too: the first sound");
  check(!core.restoreProgress(new Uint8Array(100000)), "far too much");
  const old = new Uint8Array(320), at = new DataView(old.buffer);  // build 10: 24 items a topic
  at.setUint32(0, 1, true); at.setUint16(4 + 2 * 6 * 24, 12, true); at.setUint16(4 + 2 * 6 * 24 + 12, 9, true); at.setUint16(318, 7, true);
  check(core.restoreProgress(old) && b.totals().best === 7 && b.totals().topics[0].seen === 12 && b.totals().topics[0].percent === 75, "build 10's progress");
  const hints = quizOf(4).core.savedSettings.slice(0, 16);                  // 1.0.0: six topics, and HINTS, here off, where TOUCH is now
  hints[hints.length - 5] = 0; hints[6] = 0; hints[7] = 3;
  const c = quizOf(4).core, test3 = quizOf(4).core.savedSettings.slice(0, 16);   // (and 1.1.0's first test builds: before DIM LIGHTS)
  test3[6] = 0;
  check(c.restoreSettings(test3) && c.settings.rows[2].value === "ALL THE SAME" && c.settings.rows[3].value === "6", "the settings of a test build");
  check(c.restoreSettings(hints) && c.settings.rows[2].value === "SOFT TO LOUD" && c.settings.rows.slice(6).map((r) => r.value).join(" ") === "ON ON OFF OFF OFF OFF ON", "1.0.0's settings: " + c.settings.rows.map((r) => r.value));
}

/* the settings: every row turns, and comes round */
{
  const core = quizOf(6).core, { rows } = core.settings;
  check(rows.length === 13 && rows.every((r) => r.name && r.value), "the rows");
  rows.forEach((r, i) => {
    const seen = new Set();
    for (let n = 0; n < 40 && !seen.has(core.settings.rows[i].value); n++) { seen.add(core.settings.rows[i].value); core.turn(i, 0); }
    check(seen.size === (r.isSwitch || r.name === "KEY" ? 2 : r.name === "DIM LIGHTS" ? 6 : i ? core.info.sounds.length : 5) && core.settings.rows[i].value === r.value, `${r.name}: ${[...seen]}`);
  });
  for (let i = 6; i < 12; i++) check(core.turn(i, 0), "a topic off");
  check(!core.turn(12, 0) && core.settings.rows[12].value === "ON", "the last one stays");
  check(rows[4].onPage && rows[2].forMidi && rows[3].fm1Only && rows.filter((r) => r.onPage || r.forMidi || r.fm1Only).length === 3, "which rows the page shows");
  check(core.velocity(20) === 20 && core.velocity(127) === 127, "soft to loud");
  core.turn(2, 0);
  check(core.velocity(20) === core.velocity(127) && core.settings.rows[2].value === "ALL THE SAME", "all the same");
}

/* what every platform shares, and the study modes: every shape in every key, every lesson, and names for what is held */
{
  const core = new Core(module, 1), study = new Study(core), { info } = core;
  check(info.modes.map((m) => m.name).join(" ") === "EXPLORE LEARN CIRCLE QUIZ EAR IDENTIFY PROGRESS SETTINGS" && info.modes.every((m) => /^#[0-9a-f]{6}$/.test(m.color)), "the modes");
  check(info.keys.length === 30 && new Set(info.keys.map((k) => k.name)).size === 30 && info.chords.length > 10 && info.scales.length === info.lessons.length, "lists");
  for (const k of info.keys) {
    core.key(k.signature, !!k.minor);
    const tonic = k.name.split(" ")[0];
    check(core.settings.key === k.name, k.name);
    for (const scale of [false, true]) (scale ? info.scales : info.chords).forEach((name, i) => {
      const s = study.shape(scale, i, 1), bits = s.midi.reduce((m, n) => m | 1 << n % 12, 0);
      check(s.name === name && s.title.startsWith(tonic) && s.lit === bits && s.lit >> s.root & 1, `${tonic} ${name}`);
      check(s.midi.every((n, j) => !j || n > s.midi[j - 1]) && s.play.length === s.midi.length * (scale ? 1 : 2), `${tonic} ${name}: upwards`);
      check(s.low === s.midi[0] && s.high >= s.midi[s.midi.length - 1] && s.high >= s.low + 12, `${tonic} ${name}: in reach, from its first note`);
      check(scale ? s.line.includes("W") : s.line === "1ST INVERSION" && s.title.includes("/"), `${tonic} ${name}: ${s.line}`);
    });
    for (let d = 0; d < (k.minor ? 9 : 7); d++) {
      const c = study.circle(d), here = c.keys[(k.signature + 12) % 12];
      check(c.signature === k.signature && c.keys.length === 12 && c.chords.length === (k.minor ? 9 : 7) && c.degree === d && c.midi.length === 3, `${k.name} chord ${d}`);
      check(c.title === (k.minor ? here.minor.slice(0, -1) + " MINOR" : here.major + " MAJOR"), `${k.name} is in its place`);
    }
    info.lessons.forEach((name, i) => {
      const { pages } = study.lesson(i, 0);
      check(pages === 7 || pages === 8, `${name}: two or three tunes`);
      for (let page = 0; page < pages; page++) {
        const l = study.lesson(i, page), at = `${k.name}, lesson ${name}, page ${page}`, tune = page > 2 && page < pages - 2;
        check(l.title === `${tonic} ${name}` && l.name && l.play.length > 4 && !l.learned && l.pages === pages, at);
        check(!!l.isTune === tune && !!l.showNotes === (page === 1) && !!l.showSteps === (page === 2) && (l.lines.length > 0) === (!tune && page !== 1), `${at}: what is on it`);
        check(/^[WH+ ]+$/.test(l.line) === (page === 1 || page === 2) && l.play.every(([n]) => n >= l.low && n <= l.high), `${at}: its steps, in reach`);
      }
    });
  }
  const pitch = (name) => ({ C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 }[name[0]] + name.split("#").length - name.slice(1).split("b").length + 12) % 12;
  /* the progressions: every chord in reach, its place, and the whole of it played */
  for (const k of info.keys) {
    core.key(k.signature, !!k.minor);
    const { names } = study.progression(0, 0);
    check(names.length === (k.minor ? 6 : 8), `${k.name}: its progressions`);
    names.forEach((name, i) => {
      const { chords, low, high } = study.progression(i, 0);
      chords.forEach((c, d) => {
        const p = study.progression(i, d), circle = study.circle(0), at = `${k.name}, ${name}, chord ${d}`, mask = p.one.reduce((m, [n]) => m | 1 << n % 12, 0);
        check(p.name === name && p.step === d && p.at === i && p.lit === mask && p.low === low && p.high === high, at);
        check(p.play.length === 3 * chords.length && p.play.every(([n]) => n >= low && n <= high) && high - low <= 16, `${at}: in reach`);
        check(c.name.endsWith("dim") ? p.place < 0 : pitch(circle.keys[p.place][p.inner ? "minor" : "major"]) === pitch(c.name) && !!p.inner === c.name.endsWith("m"), `${at}: on the circle, ${c.name}`);
      });
    });
  }
  core.key(0, false);
  check(study.progression(0, 0).chords.map((c) => `${c.degree} ${c.name}`).join(" ") === "I C V G vi Am IV F", "the pop loop");
  check(study.progression(99, 99).at === 0, "a progression there isn't");
  check(study.shape(false, 0, 9).line === "ROOT POSITION", "an inversion there isn't");
  check(study.circle(0).chords.map((c) => c.degree).join(" ") === "I ii iii IV V vi vii°", "the numerals");
  core.relativeKey();
  check(core.settings.key === "A MINOR" && study.circle(0).chords.map((c) => `${c.degree} ${c.name}`).join(" ") === "i Am ii° Bdim III C iv Dm v Em V E VI F VII G vii° G#dim", "and in minor: " + study.circle(0).chords.map((c) => `${c.degree} ${c.name}`).join(" "));
  core.parallelKey();
  check(core.settings.key === "A MAJOR" && core.settings.about === "3 SHARPS", "parallel");
  core.nextKey(1);
  check(core.settings.key === "E MAJOR", "a 5th up");
  core.key(7, false); study.choose(8, false);
  check(core.settings.key === "G# MAJOR" || core.settings.key === "Ab MAJOR", "around the circle");
  core.key(0, false); study.choose(11, true);
  check(core.settings.key === "D MINOR", "a minor key on the circle");
  const names = (...n) => { const s = study.identify(n); return [s.title, s.name, s.line].join("|"); };
  check(names(67, 60, 64) === "C|MAJOR|", "C E G, in any order");
  check(names(64, 67, 72) === "C/E|MAJOR|", "an inversion");
  check(names(60, 64, 67, 69) === "C6|MAJOR 6|ALSO Am7", "two names");
  check(names(60, 67) === "C G|PERFECT 5TH|" && names(60, 61) === "C Db|MINOR 2ND|" && names(60) === "C|ONE NOTE|" && names() === "||", "less than a chord");
  check(study.identify([60, 61, 62, 63, 64, 65, 66, 67, 68, 69]).midi.length === 8, "ten fingers");
}

/* the totals */
{
  const quiz = quizOf(5);
  quiz.start(true);
  quiz.pick((quiz.view().right + 1) % quiz.view().choices.length);
  let t = quiz.totals();
  check(t.topics.length === 7 && t.topics.reduce((n, x) => n + x.seen, 0) === 1 && t.review.length === 1, "a miss is there to review");
  check(t.percent === 0 && t.levels.length === 5 && t.keys.length === 24 && t.levels.every((l) => l.sets.length === 24 && !l.percent), "nothing complete");
  check(t.keys.map((k) => k.name).join(" ") === "C Db D Eb E F F# G Ab A Bb B C C# D Eb E F F# G G# A Bb B", "the keys: " + t.keys.map((k) => k.name).join(" "));
  quiz.core.level(4);
  quiz.start(false);
  for (let v = quiz.view(); !v.won; v = quiz.view()) { if (v.byKeys) quiz.note(60 + pcs(v.wanted & ~v.got)[0]); else quiz.pick(v.right); if (quiz.view().state === RIGHT) quiz.goOn(); }
  t = quiz.totals();
  check(t.percent === 1 && t.levels[3].percent === 5 && t.levels[3].sets.filter((s) => s.done === 20).length === 1 && new Set(t.levels[3].sets.map((s) => s.color)).size === 2, "one set done");
  check(t.keys.filter((k) => k.percent === 20).length === 1, "a fifth of its key");
  quiz.forget();
  t = quiz.totals();
  check(!t.levels[3].percent, "forgotten, the sets too");
  check(!t.review.length && t.topics.every((x) => !x.seen), "forgotten");
}

/* a lesson: six right, and it is learned */
{
  const quiz = quizOf(8), study = new Study(quiz.core);
  quiz.start(false, 3);
  let v = quiz.view(), n = 0;
  for (; !v.won && n < 60; n++) {
    if (v.byKeys) while (v.state === ASK) { quiz.note(60 + pcs(v.wanted & ~v.got)[0]); v = quiz.view(); } else quiz.pick(v.right);
    quiz.goOn();
    v = quiz.view();
  }
  check(n === 6 && v.wonScore === "LEARNED" && v.wonWhat === quiz.core.info.lessons[3], "six questions: " + v.wonWhat);
  quiz.out();
  check(study.lesson(3, 0).learned && !study.lesson(2, 0).learned, "learned");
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
  new Core(module, 1).info.sounds.forEach(({ name, id }) => {
    c.synth_choose(id);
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
