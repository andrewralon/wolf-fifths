// SPDX-License-Identifier: MPL-2.0
// The web app in Chrome, as a phone: real taps, and the sound that comes out. A site from tools/build_site.sh:
//   node platforms/web/tests/browser_test.mjs SITE [PICTURES] [quiz|modes|shapes]
// quiz, modes: what a player does, in two halves. shapes: whether everything fits, on every shape of screen. Without a
// word: one after the other. CHROME: the browser, when it isn't found.
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { extname, join, normalize } from "node:path";

const [site, pictures, part] = process.argv.slice(2);
if (pictures) mkdirSync(pictures, { recursive: true });
const chrome = process.env.CHROME ?? ["/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/google-chrome",
  "/usr/bin/chromium"].find(existsSync);
if (!site || !chrome) { console.error("browser_test: needs a site, and Chrome"); process.exit(2); }

let checks = 0, fails = 0;
const check = (ok, what) => { checks++; if (!ok) fails++; console.log(ok ? "  ok  " : "  FAIL", what); };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

const TYPES = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".woff2": "font/woff2", ".png": "image/png", ".svg": "image/svg+xml",
  ".webmanifest": "application/manifest+json" };
const missing = [], changed = new Map();                          // changed: files served otherwise than on the disk
let online = true;
const server = createServer((q, r) => {
  if (!online) { r.destroy(); return; }
  let p = join(site, normalize(new URL(q.url, "http://x").pathname));
  if (p.endsWith("/")) p += "index.html";
  if (!existsSync(p)) { if (!p.endsWith("favicon.ico")) missing.push(q.url); r.writeHead(404).end(); return; }
  r.writeHead(200, { "content-type": TYPES[extname(p)] ?? "text/plain" }).end(changed.get(new URL(q.url, "http://x").pathname) ?? readFileSync(p));
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const url = `http://127.0.0.1:${server.address().port}/app/`;

const profile = mkdtempSync(join(tmpdir(), "wolf-"));
const browser = spawn(chrome, ["--headless=new", "--remote-debugging-port=0", `--user-data-dir=${profile}`, "--no-first-run",
  "--mute-audio", "--disable-extensions", ...(process.env.CI ? ["--no-sandbox"] : []), "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
const endpoint = await new Promise((ok, no) => {
  let said = "";
  browser.stderr.on("data", (d) => { said += d; const m = said.match(/ws:\/\/\S+/); if (m) ok(m[0]); });
  browser.on("exit", () => no(new Error("Chrome stopped: " + said)));
  setTimeout(() => no(new Error("Chrome didn't start: " + said)), 30000).unref();
});
const port = new URL(endpoint).port;
const tab = (await (await fetch(`http://127.0.0.1:${port}/json`)).json()).find((t) => t.type === "page");
const ws = new WebSocket(tab.webSocketDebuggerUrl);
await new Promise((r) => { ws.onopen = r; });
let id = 0;
const waiting = new Map(), errors = [];
ws.onmessage = ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) { waiting.get(m.id)(m); waiting.delete(m.id); }
  else if (m.method === "Runtime.exceptionThrown") errors.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  else if (m.method === "Runtime.consoleAPICalled" && m.params.type === "error") errors.push(m.params.args.map((a) => a.description ?? a.value).join(" "));
};
const send = (method, params = {}) => new Promise((ok, no) => {
  waiting.set(++id, (m) => (m.error ? no(new Error(`${method}: ${m.error.message}`)) : ok(m.result)));
  ws.send(JSON.stringify({ id, method, params }));
});
const run = async (expression) => {
  const r = await send("Runtime.evaluate", { expression, returnByValue: true, awaitPromise: true });
  if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description ?? expression);
  return r.result.value;
};
const size = (width, height) => send("Emulation.setDeviceMetricsOverride", { width, height, deviceScaleFactor: 2, mobile: true });
const shot = async (name) => {
  if (!pictures) return;
  await sleep(150);
  writeFileSync(join(pictures, name + ".png"), Buffer.from((await send("Page.captureScreenshot")).data, "base64"));
};
const finger = async (sel, ms = 40) => {
  const p = await run(`(() => { const e = document.querySelector(${JSON.stringify(sel)}); if (!e?.getClientRects().length) return null; const b = e.getBoundingClientRect();
    return { x: b.x + b.width / 2, y: b.y + b.height * (e.classList.contains("white") ? .85 : .5) }; })()`);
  if (!p) throw new Error("nothing to tap: " + sel);
  await send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [p] });
  await sleep(ms);
  await send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
  await sleep(60);
};
const get = (sel) => run(`document.querySelector(${JSON.stringify(sel)}).textContent`);
const look = (l) => run(`[...document.querySelectorAll(${JSON.stringify(l.split(" ").map((x) => `.key[data-look="${x}"]`).join())})].filter((k) => k.getClientRects().length).map((k) => k.dataset.note).join(" ")`);
const seen = (sel) => run(`document.querySelector(${JSON.stringify(sel)})?.getClientRects().length > 0`);
const until = async (expression, ms = 5000) => { for (const t = Date.now(); Date.now() - t < ms; await sleep(40)) if (await run(expression)) return true; return false; };
const choose = (sel, v) => run(`(() => { const s = document.querySelector("${sel}"); s.value = "${v}"; s.dispatchEvent(new Event("change")); })()`);
const mode = (m) => run(`document.querySelector(".tab.${m}").click()`);
const view = () => run(`(() => { const b = new Uint8Array(core.memory.buffer), at = core.quiz_view(); return JSON.parse(new TextDecoder().decode(b.subarray(at, b.indexOf(0, at)))); })()`);
const right = async () => {                                       // answer what is asked, by finger
  let v = await view();
  if (v.choices.length) await finger(`.answer:nth-child(${v.right + 1})`);
  else for (; v.state === 0; v = await view()) await finger(`[data-note="${v.low + (Math.log2((v.wanted & ~v.got) & -(v.wanted & ~v.got)) - v.low % 12 + 12) % 12}"]`, 15);
  await finger("#main");
};
const kept = (sel) => run(`(() => { const s = document.querySelector("${sel}"); return s.selectedOptions[0].textContent; })()`);
const loud = async (ms) => { let m = 0; for (const t = Date.now(); Date.now() - t < ms; await sleep(30)) m = Math.max(m, await run("window.peak()")); return m; };
const fits = async (what) => {
  const r = await run(`(() => { const s = document.querySelector("#score"), had = s.textContent; s.textContent = "118/120   Streak\u00a0118"; const w = innerWidth, h = innerHeight, bad = [];
    for (const e of document.querySelectorAll("main:not([hidden]) *")) { if (!e.getClientRects().length || e.closest(".sr") || e.closest("#tabs") || e.tagName === "OPTION" || e.tagName === "OPTGROUP") continue;
      const b = e.getBoundingClientRect(); if (b.left < -1 || b.right > w + 1) bad.push(e.id || e.className);
      if (/^(BUTTON|SPAN|SMALL|H1)$/.test(e.tagName) && e.scrollWidth > e.clientWidth + 1 && e.clientWidth) bad.push("text of " + (e.id || e.className) + ": " + e.textContent); }
    const c = document.querySelector("#controls").getBoundingClientRect();                      // nothing runs under the buttons
    for (const e of c.height ? document.querySelectorAll("#chords button, .card *, #won *, #answers button, #build *") : []) { const b = e.getBoundingClientRect();
      if (b.height && b.bottom > c.top + 1 && b.top < c.bottom && b.right > c.left && b.left < c.right) bad.push("under the buttons: " + (e.id || e.className)); }
    const t = document.documentElement.scrollHeight; s.textContent = had; return { bad, tall: t - h }; })()`);
  check(!r.bad.length && r.tall <= 1, `${what}: everything fits${r.bad.length ? ": " + r.bad : ""}${r.tall > 1 ? `, ${r.tall} px too tall` : ""}`);
};

/* the widest there is in each mode, on each shape of screen */
async function shapes() {
  /* the widest words there are, on a small phone and other shapes */
  await choose("#level", 5);
  await choose("#topic", 2);
  await mode("ear");
  for (const [name, w, h] of [["small phone", 320, 568], ["phone in Safari", 375, 553], ["on its side", 760, 390], ["on its side in Safari", 844, 340], ["tablet", 820, 1100], ["computer", 1280, 800]]) {
    await size(w, h);
    let widest = "";
    for (let i = 0; i < 12; i++) { await choose("#topic", 2); const t = await get("#answers"); widest = t.length > widest.length ? t : widest; }
    await fits(name + ", ear");
    await shot(`a-${w}-ear`);
    await mode("quiz");
    for (let i = 0; i < 60 && !(await seen("#build")); i++) await choose("#topic", 2);
    await fits(name + ", a scale to play");
    await shot(`a-${w}-scale`);
    await mode("ear");
  }
  /* their widest, in each shape */
  for (const [name, w, h] of [["phone", 390, 760], ["small phone", 320, 568], ["phone in Safari", 375, 553], ["on its side", 760, 390], ["on its side in Safari", 844, 340], ["tablet", 820, 1100], ["computer", 1280, 800]]) {
    await size(w, h);
    await mode("explore");
    const widest = await run(`(() => { const k = document.querySelector("#kind"), r = document.querySelector("#key"); let most = 0, at = [0, 0];
      for (let i = 0; i < r.options.length; i++) for (let j = 0; j < k.options.length; j++) { r.selectedIndex = i; k.selectedIndex = j; r.dispatchEvent(new Event("change"));
        const n = document.querySelector("#degrees").textContent.length * 100 + document.querySelector("#name").textContent.length + document.querySelector("#title").textContent.length; if (n > most) { most = n; at = [i, j]; } }
      r.selectedIndex = at[0]; k.selectedIndex = at[1]; r.dispatchEvent(new Event("change")); return document.querySelector("#title").textContent; })()`);
    await fits(`${name}, Explore ${widest}`);
    await shot(`c-${w}-explore`);
    await mode("circle");
    await run(`document.querySelectorAll("#ring g")[18].dispatchEvent(new Event("click"))`);
    await fits(`${name}, Circle`);
    await shot(`c-${w}-circle`);
    await mode("circle");
    for (const [key, i, what] of [["7 0", 6, "full"], ["7 0", 7, "blues"], ["7 1", 5, "minor"], ["7 1", 0, "short"]]) {
      await choose("#key", key);
      await run(`(() => { const s = document.querySelector("#progression"); s.selectedIndex = ${i}; s.dispatchEvent(new Event("change")); })()`);
      await fits(`${name}, Circle, ${await kept("#progression")}`);
      await shot(`c-${w}-prog-${what}`);
    }
    await mode("identify");
    await finger("#main").catch(() => {});
    for (const n of [61, 65, 68, 70]) await finger(`[data-note="${n}"]`);
    await fits(`${name}, Identify ${await get("#title")}`);
    await shot(`c-${w}-identify`);
    await mode("progress");
    await fits(`${name}, Progress`);
    await shot(`c-${w}-progress`);
    await finger("#page");
    await fits(`${name}, Progress by topic`);
    await shot(`c-${w}-progress-topics`);
    await mode("settings");
    await fits(`${name}, Settings`);
    await shot(`c-${w}-settings`);
    await mode("learn");
    for (const i of [0, 3, 13]) { await choose("#lesson", i); for (let page = 0; page < 8; page++) { await fits(`${name}, Learn ${i} page ${page}`); if (i === 3 || i === 0 && page === 2) await shot(`c-${w}-learn${i || "-major"}${page}`); await run(`document.querySelector("#forward").click()`); } }
  }
  await size(390, 760);
}

try {
  await send("Page.enable");
  await send("Runtime.enable");
  await send("Network.enable");
  await send("Emulation.setTouchEmulationEnabled", { enabled: true });
  await size(390, 760);
  /* hear what goes to the speaker */
  await send("Page.addScriptToEvaluateOnNewDocument", { source: `{
    const Instance = WebAssembly.Instance;                        // the page's core, to know what is right
    WebAssembly.Instance = function (...a) { const i = new Instance(...a); window.core = i.exports; return i; };
    const connect = AudioNode.prototype.connect; let a;
    AudioNode.prototype.connect = function (to, ...r) {
      if (to instanceof AudioDestinationNode) { a = this.context.createAnalyser(); a.fftSize = 8192; connect.call(this, a); }
      return connect.call(this, to, ...r); };
    window.peak = () => { if (!a) return 0; const x = new Float32Array(8192); a.getFloatTimeDomainData(x); return Math.max(...x.map(Math.abs)); };
    const keyboard = { id: "k", state: "connected" };
    navigator.requestMIDIAccess = async () => ({ inputs: new Map([["k", keyboard]]) });
    window.midi = (...bytes) => keyboard.onmidimessage({ data: new Uint8Array(bytes) }); }` });
  await send("Page.navigate", { url });
  check(await until(`!!document.querySelector("#modes .quiz")`), "it loads");
  if ((!part || part === "shapes")) for (const [w, h] of [[320, 568], [375, 553], [760, 390], [844, 340], [1280, 800], [390, 760]]) { await size(w, h); await fits(`the menu, ${w} x ${h}`); await shot(`1-menu-${w}`); }

  if (part === "front") {                                          // the front page's pictures (tools/make_pictures.sh)
    await finger("#modes .learn");
    await choose("#lesson", 6);
    for (let i = 0; i < 3; i++) await finger("#forward");
    await sleep(400);
    await shot("learn");
    await choose("#key", "0 1");
    await mode("circle");
    await sleep(600);
    await shot("circle");
  } else player: {
  if ((!part || part === "shapes")) { await finger("#modes .quiz"); await shapes(); }
  if (part === "shapes") break player;
  if ((!part || part === "shapes")) { await send("Page.navigate", { url }); await sleep(300); await run("localStorage.clear()"); await send("Page.reload"); await until(`!!document.querySelector("#modes .quiz")`); }

  /* a MIDI keyboard */
  await finger("#midi");
  check(await until(`document.querySelector("#midi").textContent === "MIDI keyboard connected"`), "a MIDI keyboard connects");

  if (part !== "modes") {
  /* by ear */
  await finger("#modes .ear");
  check(await seen("#answers") && (await get("#detail")) === "LISTEN", "the ear quiz asks");
  check(await until("window.peak() > .02"), "and is heard");      // the first sound: a busy computer takes a while
  await fits("ear");
  await shot("2-ear");
  await finger(".answer:nth-child(2)");
  check(await until(`document.querySelectorAll('.answer.good, .answer.mark').length === 1`), "the right answer is marked");
  check((await get("#detail")) !== "LISTEN", "and says what it was: " + await get("#detail"));
  await shot("3-ear-answered");

  /* the row of modes: in order, the one that is on in its colour and in sight, big enough for a finger, and by keyboard */
  check((await run(`[...document.querySelectorAll(".tab")].map((e) => e.textContent).join(" ")`)) === "Explore Learn Circle Quiz Ear Identify Progress Settings", "the modes in a row");
  for (const m of ["settings", "explore", "progress", "learn"]) {
    await mode(m);
    await sleep(500);
    check(await run(`(() => { const t = document.querySelector(".tab.${m}"), b = t.getBoundingClientRect(), c = getComputedStyle(t); return t.getAttribute("aria-current") === "page" && document.querySelectorAll(".tab[aria-current]").length === 1
      && b.left >= 0 && b.right <= innerWidth && b.height >= 44 && c.color === "rgb(0, 0, 0)" && c.backgroundColor !== "rgba(0, 0, 0, 0)"; })()`), `${m}: lit, and in sight`);
  }
  await finger(".tab.circle");
  check(await run(`document.body.dataset.mode === "circle"`), "a tap on one goes there");
  await run(`document.querySelector(".tab.circle").focus()`);
  await send("Input.dispatchKeyEvent", { type: "keyDown", key: "ArrowRight" });
  check(await run(`document.activeElement.classList.contains("quiz") && document.body.dataset.mode === "circle"`), "the arrows move along it");

  /* the quiz, until each kind of question and each verdict has been seen */
  await mode("quiz");
  check((await get("#score")).startsWith("0/20") && (await run(`document.querySelector("#key").value`)) === await view().then((v) => `${v.signature} ${v.minor}`), "the quiz begins a set, and shows its key");
  await choose("#topic", 1);                                        /* chords at level 1: major or minor */
  for (let i = 0; i < 30 && !(await seen("#answers")); i++) await run(`document.querySelector("#topic").dispatchEvent(new Event("change"))`);
  check(await run(`[...document.querySelectorAll(".answer")].filter((b) => b.offsetHeight).length`) === 2 && (await view()).choices.length === 2, "two answers where the level knows two");
  await shot("4-choice-two"); await fits("two choices");
  await choose("#topic", -1);
  await choose("#level", 2);
  const saw = {};
  for (let i = 0; i < 80 && !(saw.right && saw.wrong && saw.played && saw.shown); i++) {
    if (await seen("#answers")) {
      if (saw.right && saw.wrong) { await choose("#topic", 5); continue; }
      await finger(`.answer:nth-child(${1 + ((await view()).right + (saw.right ? 1 : 0)) % (await view()).choices.length})`);
      const kind = await run(`document.querySelector(".answer.good") ? "right" : "wrong"`);
      if (!saw[kind]) { saw[kind] = 1; await shot(`4-choice-${kind}`); await fits(`choice, ${kind}`); }
      if (kind === "right") { await sleep(1800); check(await seen(".answer.good") && (await get("#main")) === "Next", "a right answer waits"); await finger("#main"); check(!(await seen(".answer.good")), "and Next goes on"); }
      else await finger("#main");
    } else {
      if (saw.played && saw.shown) { await choose("#topic", -1); continue; }
      if (!saw.asked) { saw.asked = 1; await shot("5-play-asked"); await fits("played on the keys"); }
      const want = !saw.played, { low, high } = await view();
      for (let n = low; n <= high && (await run(`!document.querySelector("#verdict").matches(".good, .warn")`)); n++) {
        await finger(`[data-note="${n}"]`);
        if (!want && await seen("#main")) break;
      }
      if (want) {
        check(await run(`document.querySelector("#verdict").matches(".good, .warn") || document.querySelector("#notes .good") !== null`), "played on the keys: " + await get("#verdict"));
        await shot("6-play-found");
        saw.played = 1;
      } else {
        await shot("7-play-miss");
        const { startKey, missed } = await view(), lit = await look("root tone good");
        if (missed && (await view()).state === 0) check(!(await seen('.key[data-look="tone"]')) && (startKey < 0 || lit.includes(startKey)), "a slip shows no key to play");
        if ((await get("#main")) !== "Show answer") { await finger("#main"); continue; }
        await finger("#main");
        check((await get("#verdict")) === "THAT IS THE ANSWER", "after a slip the answer can be shown");
        await shot("8-play-shown");
        saw.shown = 1;
      }
      if (await seen("#main")) await finger("#main");
      await until(`!document.querySelector("#verdict.good")`, 2500);
    }
  }
  check(saw.right && saw.wrong && saw.played && saw.shown, "every kind of question and verdict: " + Object.keys(saw));

  /* a key sounds while it is held, and then stops */
  await mode("explore");
  await choose("#sound", 1);
  check(await until("window.peak() < .001", 6000), "silence");
  const held = finger(`[data-note="64"]`, 700);
  check(await loud(500) > 0.02, "a key is heard");
  await held;
  check(await until("window.peak() < .001", 6000), "and stops when let go");

  /* the volume: in every mode, down to nothing, off and on again */
  const slide = (v) => run(`(() => { const s = document.querySelector("#volume"); s.value = ${v}; s.dispatchEvent(new Event("input")); s.dispatchEvent(new Event("change")); })()`).then(() => sleep(150));   // it slides there
  const note = async () => { const h = finger(`[data-note="64"]`, 500), x = await loud(400); await h; await until("window.peak() < .001", 6000); return x; };
  const before80 = await note();
  await slide(40);
  const at40 = await note();
  check(Math.abs(at40 / before80 - .25) < .06, `quieter: ${before80.toFixed(3)}, ${at40.toFixed(3)}`);
  await finger("#mute");
  await sleep(150);
  check(await note() < .001 && (await run(`document.querySelector("#mute").getAttribute("aria-label")`)) === "Sound off", "off");
  await finger("#mute");
  await sleep(150);
  check(Math.abs(await note() / at40 - 1) < .2 && (await run(`document.querySelector("#volume").value`)) === "40", "on again, as it was");
  await run(`document.querySelector("#volume").focus()`);
  await send("Input.dispatchKeyEvent", { type: "keyDown", key: "ArrowRight", code: "ArrowRight", windowsVirtualKeyCode: 39 });
  check(await run(`document.querySelector("#volume").value === "45"`), "by keyboard");
  const spot = await run(`(() => { const b = document.querySelector("#volume").getBoundingClientRect(); return { x: b.right - 6, y: b.y + b.height / 2 }; })()`);
  await send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [spot] }); await send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
  await sleep(100);
  check(Number(await run(`document.querySelector("#volume").value`)) > 90, "by finger: " + await run(`document.querySelector("#volume").value`));
  await slide(70);
  for (const m of ["explore", "learn", "circle", "ear", "identify", "progress", "settings", "quiz", "explore"]) { await mode(m); check(await seen("#volume") && await seen("#mute") && await seen("#key"), `${m}: the volume and the key are there`); }

  /* the same key twice, quickly: two notes, and no zoom (Chrome wouldn't zoom here: so see that the page refuses it) */
  await run(`window.touches = []; for (const t of ["touchstart", "touchend"]) window.addEventListener(t, (e) => touches.push(e.defaultPrevented));
    window.downs = 0; new MutationObserver((l) => { for (const m of l) if (m.target.classList.contains("down") && !m.oldValue.includes("down")) downs++; })
      .observe(document.querySelector('[data-note="64"]'), { attributeFilter: ["class"], attributeOldValue: true })`);
  await finger(`[data-note="64"]`); await finger(`[data-note="64"]`);
  check(await run("downs === 2 && touches.length === 4 && touches.every(Boolean) && visualViewport.scale === 1"), "a key tapped twice plays twice, without a zoom");
  check(await run(`[...document.querySelectorAll("#app *")].every((e) => ["none", "manipulation", "pan-x"].includes(getComputedStyle(e).touchAction))`), "nor anywhere else");
  check(await until("window.peak() < .001", 6000), "silence again");

  await run("midi(0x90, 67, 100)");
  check(await loud(400) > 0.02 && await run(`document.querySelector('[data-note="67"]').classList.contains("down")`), "a MIDI note is heard and shown");
  await run("midi(0x90, 67, 0)");
  check(await until("window.peak() < .001", 6000), "and stops");

  /* TOUCH: a MIDI keyboard plays soft and loud, or every key the same */
  const hit = async (velocity) => { await run(`midi(0x90, 67, ${velocity})`); const x = await loud(400); await run("midi(0x80, 67, 0)"); await until("window.peak() < .001", 6000); return x; };
  await choose("#sound", 7);                                     // the piano: an organ has no soft and loud
  await sleep(300); await until("window.peak() < .001", 8000);    // (Explore plays its chord in the new sound)
  const soft = await hit(25), hard = await hit(120);
  check(hard > 2 * soft, `soft to loud: ${soft.toFixed(3)}, ${hard.toFixed(3)}`);
  await mode("settings");
  await finger(".setting:nth-child(3) .value");
  check((await get(".setting:nth-child(3) .value")) === "All the same", "Settings: TOUCH");
  await mode("explore");
  const one = Math.max(await hit(25), await hit(25)), other = Math.max(await hit(120), await hit(120));
  check(Math.abs(one / other - 1) < .25, `all the same: ${one.toFixed(3)}, ${other.toFixed(3)}`);
  await mode("settings");
  await finger(".setting:nth-child(3) .value");

  /* the keys start where the scale does, on a phone and on a wide screen, and the computer's keyboard with them */
  await mode("explore");
  await choose("#kind", "1 0");
  const onPiano = () => run(`[...document.querySelectorAll(".key")].filter((k) => k.getClientRects().length).map((k) => Number(k.dataset.note))`);
  const type = async (key) => { await send("Input.dispatchKeyEvent", { type: "keyDown", key, code: "T" + key }); const down = await run(`document.querySelector(".key.down")?.dataset.note`); await send("Input.dispatchKeyEvent", { type: "keyUp", key, code: "T" + key }); return down; };
  await choose("#key", "2 0");
  let there = await onPiano();
  check(there[0] === 62 && there.at(-1) === 74 && (await look("root")) === "62 74", "D major goes from D to D: " + there);
  check((await type("a")) === "62" && (await type("w")) === "63" && (await type("k")) === "74" && (await type("r")) === "66", "and A to K play what is there");
  await shot("g-range-d");
  await choose("#key", "6 0");
  there = await onPiano();
  check(there[0] <= 54 + 12 && there.includes(54 + 12) || there.includes(54), "F# major has its F#: " + there);
  await shot("g-range-fs");
  await size(1280, 800);
  await sleep(200);
  there = await onPiano();
  check(there.at(-1) - there[0] >= 24, "two octaves where there is room: " + there.length);
  await shot("g-range-wide");
  await size(390, 760);
  await choose("#key", "0 0");

  /* a scale from its steps: its first key lit at the left, played upwards */
  await mode("quiz");
  check(await run(`document.querySelector("#key").disabled`), "a quiz keeps its key");
  await shot("g-key-locked");
  await choose("#topic", 6);
  for (let i = 0; i < 60 && !(await seen("#build")); i++) await choose("#topic", 6);
  const steps = await view();
  check(steps.startKey === steps.low && (await look("root")) === String(steps.low) && steps.detail.startsWith("PLAY THESE STEPS FROM"), "SCALE STEPS: " + steps.prompt + " " + steps.detail);
  await fits("steps to play");
  await shot("g-steps");
  await right();
  for (let i = 0; i < 60 && !(await get("#detail")).startsWith("WHICH STEPS"); i++) await choose("#topic", 6);
  await fits("steps to choose from");
  await shot("g-steps-choose");

  /* the history */
  for (let i = 0; i < 2; i++) { await choose("#topic", 0); await right(); }
  await finger("#back");
  check((await get("#score")).startsWith("History "), "back: " + await get("#score"));
  await shot("9-history");
  await fits("history");
  await finger("#main");
  check(!(await get("#score")).startsWith("History "), "and back to the quiz");

  } else {                                                         // where the first half leaves off
    await finger("#modes .ear");
    await run(`(() => { const s = document.querySelector("#volume"); s.value = 70; s.dispatchEvent(new Event("input")); s.dispatchEvent(new Event("change")); })()`);
    for (const t of [0, 1]) { await choose("#topic", t); await right(); }
    await choose("#sound", 1);
  }
  if (part === "quiz") break player;

  /* Explore */
  const all = (sel) => run(`[...document.querySelectorAll(${JSON.stringify(sel)})].map((e) => e.textContent).join(" ")`);
  await mode("explore");
  check((await get("#title")) === "C" && (await look("root")) === "60 72" && (await look("tone")) === "64 67" && (await kept("#key")) === "C major", "Explore: C major, on the piano too");
  await finger("#main");
  check((await get("#title")) === "C/E" && (await get("#line")) === "1ST INVERSION", "Explore: inverted");
  check(await loud(600) > 0.02, "Explore: heard");
  await finger("#forward");
  check((await run(`document.querySelector("#kind").selectedIndex`)) === 1 && (await get("#line")) === "ROOT POSITION", "Explore: the next one, " + await get("#name"));
  await finger("#back"); await finger("#back");
  check((await run(`document.querySelector("#kind").value[0]`)) === "1" && !(await seen("#main")), "Explore: and round to the last scale");

  check(!(await run(`document.querySelector("#key").disabled`)), "Explore: the key can be chosen");
  await choose("#key", "-3 1");
  check((await get("#title")).startsWith("C") && (await kept("#key")) === "C minor", "Explore: in C minor");
  await choose("#key", "0 0");

  /* Learn: the pages, a tune that lights the piano, the questions, learned */
  await mode("learn");
  check((await get("#title")) === "C MAJOR (IONIAN)" && (await all("#lines")).length > 40, "Learn: the first lesson");
  await shot("d-learn-what");
  await finger("#main");
  check((await get("#name")) === "THE SCALE" && (await run(`document.querySelectorAll("#degrees .note").length`)) === 7, "Learn: the scale");
  await finger("#forward");
  check((await get("#name")) === "ITS STEPS" && (await get("#line")) === "W W H W W W H", "Learn: its steps");
  await fits("Learn, steps");
  await shot("d-learn-steps");
  await finger("#forward");
  await finger("#hear");
  check(await until(`document.querySelectorAll(".key.playing").length > 0`, 2000) && await loud(300) > .02, "Learn: the tune lights the piano");
  await fits("Learn, a tune");
  await shot("d-learn-tune");
  for (let i = 0; i < 4; i++) await finger("#main");
  check((await get("#main")) === "Start", "Learn: the last page");
  await finger("#main");
  for (let i = 0; i < 12 && !(await seen("#won")); i++) await right();
  check(await seen("#won") && (await get("#won-score")) === "LEARNED", "Learn: learned, " + await get("#pun"));
  await fits("Learn, learned");
  await shot("d-learn-won");
  await finger("#main");
  check((await run(`document.querySelector("#lesson").selectedIndex`)) === 1 && (await run(`document.querySelector("#lesson").options[0].textContent[0]`)) === "✓", "Learn: ticked, and on to the next");

  await choose("#sound", 1);
  /* a set to its end: the celebration stays, and starts over when it is asked to */
  await mode("quiz");
  await choose("#level", 1);
  await choose("#topic", 1);
  for (let i = 0; i < 30 && !(await seen("#won")); i++) await right();
  check(await seen("#won") && /^CHORDS, LEVEL 1$/.test(await get("#won-what")) && (await get("#main")) === "Next key", `celebrated: ${await get("#pun")} ${await get("#won-score")}`);
  check((await get("#said")).includes("DONE"), "and said: " + await get("#said"));
  check((await get("#hear")) === "Hear", "the fanfare isn't stopped");
  await fits("a celebration");
  await shot("e-won");
  await run(`document.querySelector("#pun").textContent = "THE WELL-TEMPERED CLAWVIER"`);       // as long as they get, and with the small words too
  await run(`{ const a = document.querySelector("#pun-aside"); a.textContent = "SEE WHAT I DID THERE?!"; a.hidden = false; }`);
  for (const [w, h] of [[320, 568], [375, 553], [844, 340], [1280, 800]]) { await size(w, h); await fits(`a celebration, ${w} x ${h}`); await shot(`e-won-${w}`); }
  await size(390, 760);
  await sleep(2000);
  check(await seen("#won"), "it waits");
  await finger("#harder");
  check(!(await seen("#won")) && (await run(`document.querySelector("#level").value`)) === "2", "on to level 2");

  /* Settings: the same rows as on the FM-1 */
  await mode("settings");
  check((await run(`document.querySelectorAll(".setting").length`)) === 11 && (await get(".setting .value")) === "2", "Settings: the rows");
  await finger(".setting:nth-child(4) .value");
  check((await get(".setting:nth-child(4) .value")) === "My key", "Settings: the quiz in my key");
  await finger(".setting:nth-child(4) .value");
  await choose("#topic", -1);

  /* Circle */
  await mode("circle");
  check((await kept("#key")) === "C major" && (await all("#chords span")) === "C Dm Em F G Am Bdim", "Circle: C major and its chords");
  await finger("#ring g:nth-of-type(3)");
  check((await kept("#key")) === "D major" && (await get("#ring .sign")) === "2#", "Circle: a tap on D");
  check(await loud(600) > 0.02, "Circle: heard");
  await finger("#chords button:nth-child(5)");
  check((await look("root")) === "57 69" && (await look("tone")) === "61 64", "Circle: its V, on the piano");
  await finger("#back"); await finger("#back"); await finger("#back");
  check((await kept("#key")) === "F major", "Circle: three 5ths down");
  await finger("#relative");
  check((await kept("#key")) === "D minor" && (await all("#chords span")) === "Dm Edim F Gm Am A Bb C C#dim", "Circle: its relative minor: " + await all("#chords span"));
  await finger("#ring g:nth-of-type(13)");
  check((await kept("#key")) === "A minor", "Circle: a tap on Am");
  await finger("#parallel");
  check((await kept("#key")) === "A major", "Circle: parallel");
  await finger("#ring g:nth-of-type(1)");

  /* its second page: progressions. A second tap on Circle, or the button */
  await choose("#key", "0 0");
  await finger(".tab.circle");
  check((await kept("#progression")) === "Pop loop" && (await all("#chords span")) === "C G Am F" && (await get("#heard")).startsWith("Despacito"), "Circle, again: " + await all("#chords span"));
  await shot("h-prog");
  await until("window.peak() < .001", 6000);
  await finger("#hear");
  const steps_ = [], pressed = `[...document.querySelectorAll("#chords button")].findIndex((b) => b.getAttribute("aria-pressed") === "true")`;
  for (const t = Date.now(); Date.now() - t < 4200; await sleep(60)) { const now = await run(`${pressed} + " " + document.querySelector("#ring .now text")?.textContent`); if (now !== steps_.at(-1)) steps_.push(now); }
  check(steps_.join(", ") === "0 C, 1 G, 2 Am, 3 F, 0 C", "each chord in its turn, on the circle too: " + steps_);
  await until("window.peak() < .001", 6000);
  await finger("#hear");
  await sleep(1000);
  check((await get("#hear")) === "Stop" && (await run(pressed)) === 1, "while it plays, Hear is Stop");
  await finger("#hear");
  check((await get("#hear")) === "Hear" && (await run(pressed)) === 0 && await until("window.peak() < .001", 6000) && await loud(900) < .001, "it stops, back at its beginning");
  await finger("#chords button:nth-child(3)");
  check((await run(pressed)) === 2 && await loud(400) > .02, "a tap on a chord plays it");
  await finger("#forward");
  check((await kept("#progression")) === "50s loop", "the next one");
  await finger("#ring g:nth-of-type(13)");
  check((await kept("#key")) === "A minor" && (await kept("#progression")) === "Andalusian" && (await all("#chords span")) === "Am G F E", "in a minor key, its own: " + await all("#chords span"));
  await finger("#main");
  check((await get("#main")) === "Progressions" && !(await seen("#progression")) && await seen("#relative"), "and back to the key's chords");
  await finger("#main");
  await mode("explore");
  await mode("circle");
  check(!(await seen("#progression")), "from another mode: the first page");
  await choose("#key", "0 0");

  /* Identify */
  await mode("identify");
  check(!(await seen("#main")) && (await run(`document.querySelector("#hear").disabled`)), "Identify: nothing yet");
  await shot("f-ident-empty");
  for (const n of [60, 64, 67, 69]) await finger(`[data-note="${n}"]`);
  check((await get("#title")) === "C6" && (await get("#line")) === "ALSO Am7", "Identify: C6, or Am7");
  await finger(`[data-note="69"]`);
  check((await get("#title")) === "C", "Identify: a second tap takes a note away");
  await finger("#main");
  check((await get("#title")) === "HOLD SOME NOTES", "Identify: cleared");
  for (const n of [62, 65, 69]) await run(`midi(0x90, ${n}, 100)`);
  for (const n of [62, 65, 69]) await run(`midi(0x80, ${n}, 0)`);
  check((await get("#title")) === "Dm", "Identify: from a MIDI keyboard, and it stays: " + await get("#title"));
  await run("midi(0x90, 60, 100), midi(0x80, 60, 0)");
  check((await get("#title")) === "C" && (await get("#name")) === "ONE NOTE", "Identify: then a new one");
  await finger(".tab.identify");
  check((await get("#title")) === "HOLD SOME NOTES", "Identify: tapped again, its first page");

  /* Progress */
  await mode("progress");
  check((await run(`document.querySelectorAll("#totals .total").length`)) === 7 && (await run(`document.querySelectorAll("#totals .total:not(.none)").length`)) > 1 && !(await seen("#piano")), "Progress: seven topics, some begun");
  check((await run(`document.querySelectorAll("#levels .set").length`)) === 120 && await seen("#levels") && !(await seen("#totals")) && (await get("#levels .percent")) !== "0%", "Progress: five levels in 24 keys, " + await get("#levels .percent"));
  await finger("#page");
  check(!(await seen("#levels")) && await seen("#totals") && await seen("#forget"), "Progress: the topics");
  await finger(".tab.progress");
  check(await seen("#levels"), "Progress: tapped again, back");

  await size(390, 760);
  await mode("quiz");

  /* what was done is still there next time */
  const before = await run(`localStorage.getItem("wolf-fifths-app")`);
  await send("Page.reload");
  await until(`!!document.querySelector("#modes .quiz")`);
  await finger("#modes .quiz");
  check(await run(`document.querySelector("#level").value === "2" && document.querySelector("#sound").value === "1" && document.querySelector("#volume").value === "70"`), "level, sound and volume are kept");
  check(JSON.parse(before).progress === await run(`JSON.parse(localStorage.getItem("wolf-fifths-app")).progress`), "progress is kept");
  /* what the page saved up to build 10 */
  await run(`localStorage.setItem("wolf-fifths-app", JSON.stringify({ progress: btoa(String.fromCharCode(1, 0, 0, 0, ...new Array(${4 + 288 - 4}).fill(0), 9, ...new Array(27).fill(0))), level: 3, topic: 1, sound: 4 }))`);
  await send("Page.reload");
  await until(`!!document.querySelector("#modes .progress")`);
  await finger("#modes .quiz");
  check(await run(`document.querySelector("#level").value === "5" && document.querySelector("#sound").value === "4" && document.querySelector("#topic").value === "1"`), "an older version's settings are kept");
  await mode("progress");
  check((await run(`document.querySelectorAll("#totals .total:not(.none)").length`)) === 1, "and its progress");
  await mode("quiz");
  await finger(".tab.ear"); await finger(".answer"); await mode("quiz");
  /* installed, and without a network */
  const manifest = await send("Page.getAppManifest");
  const cannot = (await send("Page.getInstallabilityErrors")).installabilityErrors.map((e) => e.errorId).filter((e) => e !== "in-incognito");
  check(manifest.url && !manifest.errors.length && !cannot.length, "it can be installed" + (cannot.length ? ": " + cannot : ""));
  check(await run(`navigator.serviceWorker.ready.then(() => true)`), "its files are kept");
  online = false;
  await send("Network.clearBrowserCache");
  await send("Page.reload");
  check(await until(`!!document.querySelector("#modes .quiz")`), "it opens with the network gone");
  check(await run(`document.fonts.load('700 16px "Barlow Semi Condensed"').then((f) => f.length > 0)`), "with its typeface");
  await finger("#modes .ear");
  check(await loud(1500) > 0.02, "and plays");
  online = true;

  /* a new version: shown on the next visit, but never in the middle of a quiz */
  const old = readFileSync(join(site, "app/sw.js"), "utf8"), page = readFileSync(join(site, "app/index.html"), "utf8");
  changed.set("/app/sw.js", old.replace(/wolf-fifths-app-\w+/, "wolf-fifths-app-test"));
  changed.set("/app/", page.replace("About, and the sources", "A new version"));
  await run(`navigator.serviceWorker.getRegistration().then((r) => r.update())`);
  check(await until(`caches.keys().then((k) => k.length === 1 && k[0].endsWith("test"))`), "an update is fetched, and the old one removed");
  await sleep(300);
  check(await seen("#app"), "the quiz goes on meanwhile");
  await send("Page.reload");
  check(await until(`document.querySelector("#menu > p:last-child")?.textContent === "A new version" && !!document.querySelector("#modes .quiz")`), "then it is the new one");
  await finger("#modes .quiz");
  await mode("ear"); await choose("#topic", 0); await finger(".answer"); await choose("#topic", 1); await finger(".answer");

  /* by ear in random keys there is no key to show; in yours there is */
  const keyShown = () => run(`getComputedStyle(document.querySelector("#key")).visibility === "visible"`);
  await mode("ear"); check(!(await keyShown()), "Ear, random keys: no key");
  await mode("quiz"); check(await keyShown(), "Quiz: its key");
  const quizKeys = () => run(`[...document.querySelectorAll("#rows .value")].find((b) => b.getAttribute("aria-label").startsWith("Quiz keys")).click()`);
  await mode("settings"); await quizKeys(); await mode("ear"); check(await keyShown(), "Ear in your key: it is shown");
  await mode("settings"); await quizKeys();

  /* starting over, asked first */
  await mode("progress");
  await finger("#page");
  await run("window.confirm = () => false");
  await finger("#forget");
  check((await run(`document.querySelectorAll("#totals .total:not(.none)").length`)) > 1, "Start over asks, and No keeps it all");
  await run("window.confirm = () => true");
  await finger("#forget");
  check((await run(`document.querySelectorAll("#totals .total:not(.none)").length`)) === 0, "Yes forgets it");
  await send("Page.reload");
  await until(`!!document.querySelector("#modes .progress")`);
  await finger("#modes .progress");
  check((await run(`document.querySelectorAll("#totals .total:not(.none)").length`)) === 0, "for good");

  /* the title goes back to the first page, from the app and from the simulated FM-1 */
  for (const [page, title] of [["app/", ".home"], ["play/", "h1 a"]]) {
    if (page === "play/") { await send("Page.navigate", { url: new URL("../play/", url).href }); await until(`location.pathname === "/play/" && !!document.querySelector("h1 a")`); await shot("b-play"); }
    check((await get(title)) === "Wolf Fifths", page + " says Wolf Fifths");
    await finger(title);
    check(await until(`location.pathname === "/" && document.readyState === "complete"`), page + " title goes to the first page");
  }
  for (const [w, h] of [[390, 760], [1280, 800], [320, 568]]) {
    await size(w, h);
    await run(`(async () => { for (const i of document.images) i.loading = "eager"; await Promise.all([...document.images].map((i) => i.decode())); })()`);
    check(await run(`document.documentElement.scrollWidth <= innerWidth && [...document.images].every((i) => i.naturalWidth && i.hasAttribute("alt"))`), `the first page, ${w} wide: its pictures are there, and it fits`);
    await shot(`b-site-${w}`);
  }
  const shared = await run(`document.querySelector('meta[property="og:image"]').content`);
  check(existsSync(join(site, shared.split("/wolf-fifths/")[1])), "and the picture for where it is shared");
  }
  check(!errors.length, "no errors in the page" + (errors.length ? ": " + errors.join("\n") : ""));
  check(!missing.length, "no missing files" + (missing.length ? ": " + missing : ""));
} catch (e) { fails++; console.log("  FAIL", e.message); }
finally {
  browser.removeAllListeners("exit");
  const gone = new Promise((r) => browser.on("exit", r));
  browser.kill();
  await gone;
  server.close();
  server.closeAllConnections();
  rmSync(profile, { recursive: true, force: true, maxRetries: 5 });
}
console.log(`web app: ${checks} checks, ${fails} failures`);
process.exit(fails ? 1 : 0);
