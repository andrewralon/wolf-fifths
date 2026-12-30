// SPDX-License-Identifier: MPL-2.0
// The web app in Chrome, as a phone: real taps, and the sound that comes out. A site from tools/build_site.sh:
//   node platforms/web/tests/browser_test.mjs SITE [PICTURES]       (CHROME: the browser, when it isn't found)
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { extname, join, normalize } from "node:path";

const [site, pictures] = process.argv.slice(2);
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
  const p = await run(`(() => { const e = document.querySelector(${JSON.stringify(sel)}); if (!e) return null; const b = e.getBoundingClientRect();
    return { x: b.x + b.width / 2, y: b.y + b.height * (e.classList.contains("white") ? .85 : .5) }; })()`);
  if (!p) throw new Error("nothing to tap: " + sel);
  await send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [p] });
  await sleep(ms);
  await send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
  await sleep(60);
};
const get = (sel) => run(`document.querySelector(${JSON.stringify(sel)}).textContent`);
const seen = (sel) => run(`document.querySelector(${JSON.stringify(sel)})?.getClientRects().length > 0`);
const until = async (expression, ms = 5000) => { for (const t = Date.now(); Date.now() - t < ms; await sleep(40)) if (await run(expression)) return true; return false; };
const choose = (sel, v) => run(`(() => { const s = document.querySelector("${sel}"); s.value = "${v}"; s.dispatchEvent(new Event("change")); })()`);
const loud = async (ms) => { let m = 0; for (const t = Date.now(); Date.now() - t < ms; await sleep(30)) m = Math.max(m, await run("window.peak()")); return m; };
const fits = async (what) => {
  const r = await run(`(() => { const s = document.querySelector("#score"), had = s.textContent; s.textContent = "118/120   Streak 118"; const w = innerWidth, h = innerHeight, bad = [];
    for (const e of document.querySelectorAll("main:not([hidden]) *")) { if (!e.getClientRects().length || e.closest(".sr") || e.tagName === "OPTION") continue;
      const b = e.getBoundingClientRect(); if (b.left < -1 || b.right > w + 1) bad.push(e.id || e.className);
      if (/^(BUTTON|SPAN|SMALL|H1)$/.test(e.tagName) && e.scrollWidth > e.clientWidth + 1 && e.clientWidth) bad.push("text of " + (e.id || e.className) + ": " + e.textContent); }
    const t = document.documentElement.scrollHeight; s.textContent = had; return { bad, tall: t - h }; })()`);
  check(!r.bad.length && r.tall <= 1, `${what}: everything fits${r.bad.length ? ": " + r.bad : ""}${r.tall > 1 ? `, ${r.tall} px too tall` : ""}`);
};

try {
  await send("Page.enable");
  await send("Runtime.enable");
  await send("Network.enable");
  await send("Emulation.setTouchEmulationEnabled", { enabled: true });
  await size(390, 760);
  /* hear what goes to the speaker */
  await send("Page.addScriptToEvaluateOnNewDocument", { source: `{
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
  for (const [w, h] of [[320, 568], [375, 553], [760, 390], [844, 340], [1280, 800], [390, 760]]) { await size(w, h); await fits(`the menu, ${w} x ${h}`); await shot(`1-menu-${w}`); }

  /* a MIDI keyboard */
  await finger("#midi");
  check(await until(`document.querySelector("#midi").textContent === "MIDI keyboard connected"`), "a MIDI keyboard connects");

  /* by ear */
  await finger("#modes .ear");
  check(await seen("#answers") && (await get("#detail")) === "LISTEN", "the ear quiz asks");
  check(await loud(1500) > 0.02, "and is heard");
  await fits("ear");
  await shot("2-ear");
  await finger(".answer:nth-child(2)");
  check(await until(`document.querySelectorAll('.answer.good, .answer.mark').length === 1`), "the right answer is marked");
  check((await get("#detail")) !== "LISTEN", "and says what it was: " + await get("#detail"));
  await shot("3-ear-answered");

  /* the quiz, until each kind of question and each verdict has been seen */
  await choose("#mode", "quiz");
  check((await get("#score")).startsWith("0/0"), "the quiz counts from nothing");
  const saw = {};
  for (let i = 0; i < 80 && !(saw.right && saw.wrong && saw.played && saw.shown); i++) {
    if (await seen("#answers")) {
      if (saw.right && saw.wrong) { await choose("#topic", 5); continue; }
      await finger(`.answer:nth-child(${1 + i % 4})`);
      const kind = await run(`document.querySelector(".answer.good") ? "right" : "wrong"`);
      if (!saw[kind]) { saw[kind] = 1; await shot(`4-choice-${kind}`); await fits(`choice, ${kind}`); }
      if (kind === "right") { check(await until(`!document.querySelector(".answer.good")`, 2500), "after a right answer it goes on by itself"); }
      else await finger("#main");
    } else {
      if (!saw.asked) { saw.asked = 1; await shot("5-play-asked"); await fits("played on the keys"); }
      const want = !saw.played;
      for (let n = 60; n <= 72 && (await run(`!document.querySelector("#verdict").matches(".good, .warn")`)); n++) {
        await finger(`[data-note="${n}"]`);
        if (!want && await seen("#main")) break;
      }
      if (want) {
        check(await run(`document.querySelector("#verdict").matches(".good, .warn") || document.querySelector("#notes .good") !== null`), "played on the keys: " + await get("#verdict"));
        await shot("6-play-found");
        saw.played = 1;
      } else {
        await shot("7-play-miss");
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
  await choose("#sound", 1);
  await run(`document.querySelector("#hear")`);
  check(await until("window.peak() < .001", 6000), "silence");
  const held = finger(`[data-note="64"]`, 700);
  check(await loud(500) > 0.02, "a key is heard");
  await held;
  check(await until("window.peak() < .001", 6000), "and stops when let go");

  /* the same key twice, quickly: two notes, and no zoom (Chrome wouldn't zoom here: so see that the page refuses it) */
  await run(`window.touches = []; for (const t of ["touchstart", "touchend"]) window.addEventListener(t, (e) => touches.push(e.defaultPrevented));
    window.downs = 0; new MutationObserver((l) => { for (const m of l) if (m.target.classList.contains("down") && !m.oldValue.includes("down")) downs++; })
      .observe(document.querySelector('[data-note="64"]'), { attributeFilter: ["class"], attributeOldValue: true })`);
  await finger(`[data-note="64"]`); await finger(`[data-note="64"]`);
  check(await run("downs === 2 && touches.length === 4 && touches.every(Boolean) && visualViewport.scale === 1"), "a key tapped twice plays twice, without a zoom");
  check(await run(`[...document.querySelectorAll("#app *")].every((e) => ["none", "manipulation"].includes(getComputedStyle(e).touchAction))`), "nor anywhere else");
  check(await until("window.peak() < .001", 6000), "silence again");

  await run("midi(0x90, 67, 100)");
  check(await loud(400) > 0.02 && await run(`document.querySelector('[data-note="67"]').classList.contains("down")`), "a MIDI note is heard and shown");
  await run("midi(0x90, 67, 0)");
  check(await until("window.peak() < .001", 6000), "and stops");

  /* the history */
  await finger("#back");
  check((await get("#score")).startsWith("History "), "back: " + await get("#score"));
  await shot("9-history");
  await fits("history");
  await finger("#main");
  check(!(await get("#score")).startsWith("History "), "and back to the quiz");

  /* the widest words there are, on a small phone and other shapes */
  await choose("#topic", 2);
  await choose("#level", 3);
  await choose("#mode", "ear");
  for (const [name, w, h] of [["small phone", 320, 568], ["phone in Safari", 375, 553], ["on its side", 760, 390], ["on its side in Safari", 844, 340], ["tablet", 820, 1100], ["computer", 1280, 800]]) {
    await size(w, h);
    let widest = "";
    for (let i = 0; i < 12; i++) { await choose("#topic", 2); const t = await get("#answers"); widest = t.length > widest.length ? t : widest; }
    await fits(name + ", ear");
    await shot(`a-${w}-ear`);
    await choose("#mode", "quiz");
    for (let i = 0; i < 60 && !(await seen("#build")); i++) await choose("#topic", 2);
    await fits(name + ", a scale to play");
    await shot(`a-${w}-scale`);
    await choose("#mode", "ear");
  }
  await size(390, 760);

  /* Explore */
  const look = (l) => run(`[...document.querySelectorAll('.key[data-look="${l}"]')].filter((k) => k.getClientRects().length).map((k) => k.dataset.note).join(" ")`);
  const all = (sel) => run(`[...document.querySelectorAll(${JSON.stringify(sel)})].map((e) => e.textContent).join(" ")`);
  await choose("#mode", "explore");
  check((await get("#title")) === "C" && (await look("root")) === "60 72" && (await look("tone")) === "64 67", "Explore: C major, on the piano too");
  await finger("#main");
  check((await get("#title")) === "C/E" && (await get("#line")) === "1ST INVERSION", "Explore: inverted");
  check(await loud(600) > 0.02, "Explore: heard");
  await finger("#forward");
  check((await run(`document.querySelector("#kind").selectedIndex`)) === 1 && (await get("#line")) === "ROOT POSITION", "Explore: the next one, " + await get("#name"));
  await finger("#back"); await finger("#back");
  check((await run(`document.querySelector("#kind").value[0]`)) === "1" && !(await seen("#main")), "Explore: and round to the last scale");

  /* Circle */
  await choose("#mode", "circle");
  check((await get("#key")) === "C MAJOR" && (await all("#chords span")) === "C Dm Em F G Am Bdim", "Circle: C major and its chords");
  await finger("#ring g:nth-of-type(3)");
  check((await get("#key")) === "D MAJOR" && (await get("#ring .sign")) === "2#", "Circle: a tap on D");
  check(await loud(600) > 0.02, "Circle: heard");
  await finger("#chords button:nth-child(5)");
  check((await look("root")) === "69" && (await look("tone")) === "61 64", "Circle: its V, on the piano");
  await finger("#back"); await finger("#back"); await finger("#back");
  check((await get("#key")) === "F MAJOR", "Circle: three 5ths down");

  /* Identify */
  await choose("#mode", "identify");
  check(!(await seen("#main")) && (await run(`document.querySelector("#hear").disabled`)), "Identify: nothing yet");
  for (const n of [60, 64, 67, 69]) await finger(`[data-note="${n}"]`);
  check((await get("#title")) === "C6" && (await get("#line")) === "ALSO Am7", "Identify: C6, or Am7");
  await finger(`[data-note="69"]`);
  check((await get("#title")) === "C", "Identify: a second tap takes a note away");
  await finger("#main");
  check((await get("#title")) === "PLAY SOME NOTES", "Identify: cleared");
  for (const n of [62, 65, 69]) await run(`midi(0x90, ${n}, 100)`);
  for (const n of [62, 65, 69]) await run(`midi(0x80, ${n}, 0)`);
  check((await get("#title")) === "Dm", "Identify: from a MIDI keyboard, and it stays: " + await get("#title"));
  await run("midi(0x90, 60, 100), midi(0x80, 60, 0)");
  check((await get("#title")) === "C" && (await get("#name")) === "ONE NOTE", "Identify: then a new one");

  /* Progress */
  await choose("#mode", "progress");
  check((await run(`document.querySelectorAll(".total").length`)) === 6 && (await run(`document.querySelectorAll(".total:not(.none)").length`)) > 1 && !(await seen("#piano")), "Progress: six topics, some begun");

  /* their widest, in each shape */
  for (const [name, w, h] of [["phone", 390, 760], ["small phone", 320, 568], ["phone in Safari", 375, 553], ["on its side", 760, 390], ["on its side in Safari", 844, 340], ["tablet", 820, 1100], ["computer", 1280, 800]]) {
    await size(w, h);
    await choose("#mode", "explore");
    const widest = await run(`(() => { const k = document.querySelector("#kind"), r = document.querySelector("#root"); let most = 0, at = [0, 0];
      for (let i = 0; i < r.options.length; i++) for (let j = 0; j < k.options.length; j++) { r.selectedIndex = i; k.selectedIndex = j; r.dispatchEvent(new Event("change"));
        const n = document.querySelector("#degrees").textContent.length * 100 + document.querySelector("#name").textContent.length + document.querySelector("#title").textContent.length; if (n > most) { most = n; at = [i, j]; } }
      r.selectedIndex = at[0]; k.selectedIndex = at[1]; r.dispatchEvent(new Event("change")); return document.querySelector("#title").textContent; })()`);
    await fits(`${name}, Explore ${widest}`);
    await shot(`c-${w}-explore`);
    await choose("#mode", "circle");
    await run(`document.querySelectorAll("#ring g")[6].dispatchEvent(new Event("click"))`);
    await fits(`${name}, Circle`);
    await shot(`c-${w}-circle`);
    await choose("#mode", "identify");
    await finger("#main").catch(() => {});
    for (const n of [61, 65, 68, 70]) await finger(`[data-note="${n}"]`);
    await fits(`${name}, Identify ${await get("#title")}`);
    await shot(`c-${w}-identify`);
    await choose("#mode", "progress");
    await fits(`${name}, Progress`);
    await shot(`c-${w}-progress`);
  }
  await size(390, 760);
  await choose("#mode", "quiz");

  /* what was done is still there next time */
  const before = await run(`localStorage.getItem("wolf-fifths-app")`);
  await send("Page.reload");
  await until(`!!document.querySelector("#modes .quiz")`);
  await finger("#modes .quiz");
  check(await run(`document.querySelector("#level").value === "3" && document.querySelector("#sound").value === "1"`), "level and sound are kept");
  check(JSON.parse(before).progress === await run(`JSON.parse(localStorage.getItem("wolf-fifths-app")).progress`), "progress is kept");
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

  /* starting over, asked first */
  await choose("#mode", "progress");
  await run("window.confirm = () => false");
  await finger("#forget");
  check((await run(`document.querySelectorAll(".total:not(.none)").length`)) > 1, "Start over asks, and No keeps it all");
  await run("window.confirm = () => true");
  await finger("#forget");
  check((await run(`document.querySelectorAll(".total:not(.none)").length`)) === 0, "Yes forgets it");
  await send("Page.reload");
  await until(`!!document.querySelector("#modes .progress")`);
  await finger("#modes .progress");
  check((await run(`document.querySelectorAll(".total:not(.none)").length`)) === 0, "for good");

  /* the title goes back to the first page, from the app and from the simulated FM-1 */
  for (const [page, title] of [["app/", ".home"], ["play/", "h1 a"]]) {
    if (page === "play/") { await send("Page.navigate", { url: new URL("../play/", url).href }); await until(`location.pathname === "/play/" && !!document.querySelector("h1 a")`); await shot("b-play"); }
    check((await get(title)) === "Wolf Fifths", page + " says Wolf Fifths");
    await finger(title);
    check(await until(`location.pathname === "/" && document.readyState === "complete"`), page + " title goes to the first page");
  }
  await shot("b-site");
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
