"use strict";
const fs = require("node:fs");
const vm = require("node:vm");
const assert = require("node:assert/strict");
const path = require("node:path");
const html = fs.readFileSync(path.join(__dirname, "../docs/index.html"), "utf8");
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const ids = [...html.matchAll(/\bid="([^"]+)"/g)].map(match => match[1]);
assert.equal(new Set(ids).size, ids.length, "Duplicate element IDs");
for (const match of html.matchAll(/href="([^"]+)"/g)) {
  const target = match[1];
  if (target.startsWith("#")) assert(ids.includes(target.slice(1)), target);
  else if (!target.startsWith("https://")) assert(fs.existsSync(path.resolve(__dirname, "../docs", target)), target);
}

class Element {
  constructor() {
    this.children = []; this.value = ""; this.textContent = ""; this.style = {setProperty() {}};
    this.disabled = false; this.checked = false; this.listeners = {};
    this.classList = {add() {}, remove() {}};
  }
  setAttribute() {}
  append(...nodes) { this.children.push(...nodes); }
  replaceChildren(...nodes) { this.children = nodes; }
  addEventListener(name, listener) { this.listeners[name] = listener; }
}
const elements = Object.fromEntries(ids.map(id => [id, new Element()]));
elements.sensorInput.value = html.match(/<textarea id="sensorInput"[^>]*>([^<]+)<\/textarea>/)[1];
let callback = null;
const audible = [];
class AudioContext {
  constructor() { this.currentTime = 0; }
  createOscillator() {
    return {frequency: {}, connect() {}, disconnect() {}, start() {}, stop() {}};
  }
  createGain() {
    return {connect() {}, gain: {
      setValueAtTime() {},
      linearRampToValueAtTime(value, t) {
        audible.push([value > 0 ? "on" : "off", Math.round(t * 1000)]);
      }
    }};
  }
}
const context = vm.createContext({
  AudioContext,
  document: {
    getElementById: id => { assert(elements[id], id); return elements[id]; },
    createElement: () => new Element(), createTextNode: text => text
  },
  setTimeout: (next, ms) => { assert.equal(ms, 100); callback = next; return 1; },
  clearTimeout: () => { callback = null; }
});
vm.runInContext(script, context);
const parse = text => JSON.parse(JSON.stringify(context.parseBoard(text)));
assert.equal(elements.leds.children.length, 16);
assert.match(elements.result.textContent, /4장 · 1\.9초/);
assert.equal(parse("10 00 10").cards[0].length, 3);
assert.equal(parse("10 00 10").ambiguous, true);
assert.equal(parse("10 10").cards.length, 2);
for (const text of ["", "12", "<script>", "11 00 11", "01 00 00 00 11", Array(17).fill("11").join(" ")]) assert(parse(text).error);

// Compare the HTML's separate implementation against literal card words.
const words = ["3", "13", "103", "1003", "100003", "10000003", "2", "02", "202", "2002", "200002", "20000002"];
function ways(text, offset = 0) {
  if (offset === text.length) return 1;
  return words.reduce((count, word) => count + (text.startsWith(word, offset) ? ways(text, offset + word.length) : 0), 0);
}
for (let code = 0; code < 65536; code++) {
  const symbols = Array.from({length:8}, (_, i) => (code >> (2 * i)) & 3);
  const compact = symbols.join("").replace(/0+$/, "");
  const count = compact.length ? ways(compact) : 0;
  const result = parse(symbols.map(s => s.toString(2).padStart(2, "0")).join(" "));
  assert.equal(!result.error, count > 0);
  if (count > 0) assert.equal(result.ambiguous, count > 1);
}

elements.sound.checked = true;
elements.play.listeners.click();
// A single tone per note, with a 4 ms attack and release.
assert.deepEqual(audible, [
  ["on", 4], ["off", 600], ["on", 704], ["off", 1500],
  ["on", 1604], ["off", 1700], ["on", 1804], ["off", 1900]
]);
assert.match(elements.playState.textContent, /부저 ON/);
assert(elements.play.disabled && !elements.stop.disabled);
let steps = 0;
while (callback) { const next = callback; callback = null; next(); assert(++steps < 30); }
assert.match(elements.playState.textContent, /재생 완료/);
assert(elements.stop.disabled && !elements.play.disabled);
elements.play.listeners.click();
elements.stop.listeners.click();
assert.equal(callback, null);
assert.match(elements.playState.textContent, /중단/);
elements.sensorInput.value = "11 00 11"; elements.sensorInput.listeners.input();
assert(elements.play.disabled);
elements.sensorInput.value = "10 00 10"; elements.sensorInput.listeners.input();
assert(!elements.play.disabled);
// Exercise the same dropdown options readers use with the article.
const examples = [...html.matchAll(/<option value="([^"]+)">([^<]+)<\/option>/g)];
for (const [name, lengths, ticks] of [
  ["12월 16일", [6, 8, 1, 1], 19],
  ["파랑 한 장", [6, 8, 2], 18],
  ["쉼표 넣기", [3, 2, 1], 8],
  ["네 가지 길이", [6, 4, 2, 4], 19],
  ["짧은 음 반복", Array(11).fill(1), 21],
  ["긴 음 반복", [8, 8], 17]
]) {
  const [, value] = examples.find(([, , label]) => label.startsWith(name));
  elements.example.value = value;
  elements.example.listeners.change();
  assert.equal(elements.sensorInput.value, value);
  assert(!elements.play.disabled);
  assert.equal(elements.score.children.length, lengths.length);
  assert(context.makeTimeline(parse(value).cards).every(item => item.duration === 100));
  assert.equal(elements.timeline.children.length, ticks);
  assert.deepEqual((parse(value).cards || []).map(card => card.length), lengths);
  if (name === "12월 16일") {
    assert.match(elements.result.textContent, /4장 · 1\.9초/);
    elements.sensorInput.value = value.replace(/11 11$/, "01 11");
    elements.sensorInput.listeners.input();
    assert.match(elements.result.textContent, /3장 · 1\.8초/);
    assert.equal(elements.timeline.children.length, 18);
    assert.equal(elements.timeline.children[17].style.background, "#0000ff");
  }
}
console.log("PASS: HTML links/IDs, 65,536 parser inputs, six scores, 100 ms playback, stop and edit");
