// SPDX-License-Identifier: MPL-2.0
// Quiz and Ear.
import { ASK, HEAR, NEW, type Quiz, RIGHT, SCORED, STOP, VERDICT, WRONG } from "./core.js";
import { $, type Look, make, type Page, type Panel, say, text, TOPICS } from "./page.js";

const EAR_TOPICS = 3;                                             // the first ones
const INTERVAL = 0, SCALE = 2;

export function quizPanel(quiz: Quiz, page: Page): Panel {
  const topic = $<HTMLSelectElement>("topic"), level = $<HTMLSelectElement>("level");
  let v = quiz.view();

  const answers = [0, 1, 2, 3].map((i) => {
    const b = make("button", "answer");
    b.addEventListener("click", () => { quiz.pick(i); update(); });
    $("answers").append(b);
    return b;
  });
  ["All topics", ...TOPICS].forEach((t, i) => topic.append(new Option(t, String(i - 1))));
  const practise = () => { quiz.set(Number(topic.value), Number(level.value)); page.save(); update(); };
  topic.addEventListener("change", practise);
  level.addEventListener("change", practise);

  /* after everything that can change the quiz */
  function update() {
    const out = quiz.out();
    if (!out) return;
    v = quiz.view();
    if (out & STOP) page.sound.stop();
    if (out & HEAR) hear();
    if (out & SCORED) page.save();
    draw();
    if (out & VERDICT) say(v.missed ? `The answer: ${v.byKeys ? v.notes.map((n) => n.name).join(" ") : v.choices[v.right]}` : "Correct");
    else if (out & NEW) say(`${v.prompt} ${v.detail}`);
  }
  const hear = () => page.sound.play(v.midi, v.topic === SCALE ? 280 : v.topic === INTERVAL ? 520 : 200, v.topic !== SCALE);

  function draw() {
    const asking = v.state === ASK;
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

    $<HTMLButtonElement>("back").disabled = !v.canGoBack;
    $<HTMLButtonElement>("forward").disabled = !v.inHistory && asking;
    $<HTMLButtonElement>("hear").disabled = !v.live;
    $("main").hidden = asking && !v.canReveal;
    text($("main"), asking ? "Show answer" : v.inHistory ? "Back to quiz" : "Next");

    topic.value = String(v.drill);
    for (const o of topic.options) o.hidden = o.disabled = !!v.ear && Number(o.value) >= EAR_TOPICS;
    level.value = String(v.level);
    page.keys();
  }

  return {
    show(mode) {
      $("back").setAttribute("aria-label", "Earlier question");
      $("forward").setAttribute("aria-label", "Later question");
      quiz.start(mode === "ear");
      update();
    },
    /* any octave counts, so a note lights in each: the answer once there is one, or help after a slip */
    look(note): Look {
      const bit = 1 << note % 12, asking = v.state === ASK;
      if (v.badKey === note) return "bad";
      if (!v.live) return "";
      if (asking) return v.got & bit ? "good" : v.missed && v.wanted & bit ? "hint" : "";
      return (v.byKeys && v.wanted || v.midi.reduce((m, n) => m | 1 << n % 12, 0)) & bit ? "good" : "";
    },
    press(note) { quiz.note(note); update(); },
    hear() { if (v.live) hear(); },
    step(e) { quiz.history(e); update(); },
    main() { if (v.state === ASK) quiz.reveal(); else quiz.goOn(); update(); },
    tick(holding) { quiz.tick(holding); update(); },
  };
}
