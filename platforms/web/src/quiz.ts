// SPDX-License-Identifier: MPL-2.0
// Quiz and Ear, and the questions of a lesson.
import { ASK, HEAR, NEW, type Quiz, RIGHT, SCORED, STOP, VERDICT, WON } from "./core.js";
import { $, calm, type Look, make, type Page, type Panel, say, text } from "./page.js";

export interface QuizPanel extends Panel {
  /** A lesson's questions. */
  lesson(i: number): void;
  /** A celebration is on the screen, and nothing waits for an answer. */
  done(): boolean;
}

export function quizPanel(quiz: Quiz, page: Page): QuizPanel {
  const { core } = quiz, { info } = core;
  const topic = $<HTMLSelectElement>("topic"), level = $<HTMLSelectElement>("level");
  let v = quiz.view();

  const answers = [0, 1, 2, 3].map((i) => {
    const b = make("button", "answer");
    b.addEventListener("click", () => { quiz.pick(i); update(); });
    $("answers").append(b);
    return b;
  });
  [info.allTopics, ...info.topics].forEach((t, i) => topic.append(new Option(calm(t), String(i - 1))));
  info.levels.forEach((_, i) => level.append(new Option(`Level ${i + 1}`, String(i + 1))));
  topic.addEventListener("change", () => { quiz.drill(Number(topic.value)); page.save(); update(); });
  const setLevel = (to: number) => { core.level(to); page.changed(); };
  level.addEventListener("change", () => setLevel(Number(level.value)));
  $("harder").addEventListener("click", () => setLevel(v.level + 1));

  /* after everything that can change the quiz */
  function update() {
    const out = quiz.out();
    if (!out) return;
    v = quiz.view();
    if (out & STOP) page.sound.stop();
    if (out & HEAR) hear();
    if (out & WON) page.sound.play(info.fanfare.play, false);
    if (out & (SCORED | WON)) page.save();
    draw();
    if (out & WON) say(`${v.prompt} ${v.wonWhat}. ${v.wonScore}. ${v.wonNote}`);
    else if (out & VERDICT) say(v.missed ? `The answer: ${v.byKeys ? v.notes.map((n) => n.name).join(" ") : v.choices[v.right]}` : v.said);
    else if (out & NEW) say(`${v.prompt} ${v.detail}`);
  }
  const hear = () => page.sound.play(v.play);

  function draw() {
    const asking = v.state === ASK, won = !!v.won;
    text($("score"), v.inHistory ? `History ${v.at + 1}/${v.answered}` : `${v.places}/${v.allPlaces}   ${calm(info.streak)}\u00a0${v.streak}`);
    $("asked").hidden = $("work").hidden = won;
    $("won").hidden = !won;
    text($("prompt"), v.prompt);
    text($("detail"), v.live ? v.detail : "CHOOSE ANOTHER TOPIC");
    if (won) {
      text($("pun"), v.prompt);
      text($("pun-aside"), `${v.wonLeft ?? ""} ${v.wonRight ?? ""}`.trim());
      $("pun-aside").hidden = !v.wonLeft;
      text($("won-what"), v.wonWhat ?? "");
      text($("won-score"), v.wonScore ?? "");
      text($("won-note"), v.wonNote ?? "");
      $("harder").hidden = v.lesson >= 0 || v.level >= info.levels.length;
      text($("harder"), `Level ${v.level + 1}`);
    }

    $("answers").hidden = !!v.byKeys;
    answers.forEach((b, i) => {
      const right = !asking && i === v.right, picked = !asking && i === v.chosen;
      b.hidden = i >= v.choices.length;
      text(b, v.choices[i] ?? "");
      b.className = `answer${right ? (v.state === RIGHT ? " good" : " mark") : picked ? " bad" : asking ? "" : " dim"}`;
      b.setAttribute("aria-disabled", String(!asking));
      if (asking) b.removeAttribute("aria-label");
      else b.setAttribute("aria-label", `${v.choices[i]}${right ? ", the right answer" : picked ? ", your answer" : ""}`);
    });
    $("build").hidden = !v.byKeys;
    $("notes").replaceChildren(...v.notes.filter((n) => n.got || !asking || !v.hideCount).map((n) =>
      make("span", `note${n.got ? " good" : asking ? "" : " bad"}`, n.got || !asking ? n.name : "")));
    text($("verdict"), v.said);
    $("verdict").className = v.state === RIGHT ? "good" : asking && v.missed ? "bad" : asking ? "" : "warn";
    text($("again"), v.again);

    $<HTMLButtonElement>("back").disabled = !v.canGoBack;
    $<HTMLButtonElement>("forward").disabled = !v.inHistory && asking;
    $<HTMLButtonElement>("hear").disabled = !v.live;
    $("main").hidden = asking && !v.canReveal && !won;
    text($("main"), v.inHistory ? "Back to quiz" : won ? calm(v.goOn ?? "") : asking ? "Show answer" : "Next");

    topic.value = String(v.drill);
    for (const o of topic.options) o.hidden = o.disabled = Number(o.value) >= 0 && !(v.topics >> Number(o.value) & 1);
    level.value = String(v.level);
    page.key();
    page.keys();
  }
  function begin(ear: boolean, lesson: number) {
    $("back").setAttribute("aria-label", "Earlier question");
    $("forward").setAttribute("aria-label", "Later question");
    quiz.start(ear, lesson);
    update();
  }

  return {
    show(mode) { begin(mode === "ear", -1); },
    lesson(i) { page.view("try"); begin(false, i); },
    done: () => !!v.won,
    /* any octave counts, so a note lights in each: the answer once there is one. While a scale is asked, where it starts */
    look(note): Look {
      const bit = 1 << note % 12, asking = v.state === ASK;
      if (v.badKey === note) return "bad";
      if (!v.live) return "";
      if (asking) return v.got & bit ? "good" : v.startKey === note ? "root" : "";
      return (v.byKeys && v.wanted || v.midi.reduce((m, n) => m | 1 << n % 12, 0)) & bit ? "good" : "";
    },
    range: () => v,
    key: () => v,
    secret: () => !!v.live && v.state === ASK,
    changed: update,
    press(note) { quiz.note(note); update(); },
    hear() { if (v.live) hear(); },
    step(e) { quiz.history(e); update(); },
    main() { if (v.canReveal) quiz.reveal(); else if (v.won || v.state !== ASK) quiz.goOn(); update(); },
    tick() { quiz.tick(); update(); },
  };
}
