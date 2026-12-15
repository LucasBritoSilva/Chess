// DOM integration with the real WebAssembly engine; this is not a rendering test.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { JSDOM } from 'jsdom';

const html = await readFile(new URL('../web/index.html', import.meta.url), 'utf8');
const dom = new JSDOM(html, { url: 'http://localhost:8080/', pretendToBeVisual: true });
const { window } = dom;
globalThis.document = window.document;
globalThis.window = window;
let acceptRestart = true;
window.confirm = () => acceptRestart;
// jsdom does not implement modal dialog focus/top-layer behavior.
window.HTMLDialogElement.prototype.showModal = function () { this.open = true; };
window.HTMLDialogElement.prototype.close = function () {
  this.open = false;
  this.dispatchEvent(new window.Event('close'));
};
// jsdom has no pointer capture or layout; `hit` stands for the element under the pointer.
const captured = new Map();
window.Element.prototype.setPointerCapture = function (id) { captured.set(id, this); };
window.Element.prototype.hasPointerCapture = function (id) { return captured.get(id) === this; };
window.Element.prototype.releasePointerCapture = function (id) { captured.delete(id); };
let hit = null;
document.elementFromPoint = () => hit;
await import('../web/js/app.js');
const $ = id => document.getElementById(id);
const square = name => document.querySelector(`[data-square="${name}"]`);
const click = id => $(id).click();
const move = (from, to) => { square(from).click(); square(to).click(); };
const restart = () => click('new-game');
const playSequence = moves => { for (const m of moves) move(m.slice(0, 2), m.slice(2, 4)); };
const checkTitle = text => assert.equal($('status-title').textContent, text);

checkTitle('Brancas jogam.');
assert.equal(document.querySelectorAll('.square').length, 64);
assert.equal(document.querySelectorAll('.square svg').length, 32);
assert.equal($('board').getAttribute('aria-busy'), 'false');
square('e2').click();
assert.equal(document.querySelectorAll('.legal').length, 2);
assert.equal(square('e2').getAttribute('aria-pressed'), 'true');
square('e5').click();
assert.match($('feedback').textContent, /inválido/);
assert.equal(document.querySelectorAll('#history li').length, 0);
square('e4').click();
checkTitle('Pretas jogam.');
assert.match(square('e4').getAttribute('aria-label'), /peão \(brancas\)/);
assert.match($('history').textContent, /e4/);
acceptRestart = false;
click('new-game');
checkTitle('Pretas jogam.');
acceptRestart = true;
restart();
assert.equal($('history').children.length, 0);
assert.equal(document.querySelectorAll('.square svg').length, 32);
assert.equal($('board').firstElementChild.dataset.square, 'a8');
assert.equal(square('e2').tabIndex, 0, 'Squares keep native keyboard access');
square('e2').click();
square('e2').click();
assert.equal(document.querySelectorAll('.selected').length, 0);

playSequence(['f2f3', 'e7e5', 'g2g4', 'd8h4']);
checkTitle('Pretas vencem!');
assert.match($('status-description').textContent, /xeque-mate/);
assert.match($('history').textContent, /Qh4#/);
const endedHistory = $('history').textContent;
move('e2', 'e4');
assert.equal($('history').textContent, endedHistory);
restart();
playSequence(['e2e4', 'a7a6', 'e4e5', 'd7d5', 'e5d6']);
assert.match(square('d5').getAttribute('aria-label'), /vazia/);
assert.match($('history').textContent, /exd6/);
restart();
playSequence(['g1f3', 'g8f6', 'e2e3', 'e7e6', 'f1e2', 'f8e7', 'e1g1']);
assert.match(square('f1').getAttribute('aria-label'), /torre \(brancas\)/);
assert.match($('history').textContent, /O-O/);
restart();
playSequence(['a2a4', 'h7h5', 'a4a5', 'h5h4', 'a5a6', 'h4h3', 'a6b7', 'h3g2', 'b7a8']);
assert.equal($('promotion-dialog').open, true);
assert.equal($('promotion-options').children.length, 4);
click('cancel-promotion');
assert.match(square('b7').getAttribute('aria-label'), /peão \(brancas\)/);
square('a8').click();
$('promotion-options').querySelector('[aria-label="Promover a cavalo"]').click();
assert.equal($('promotion-dialog').open, false);
assert.match(square('a8').getAttribute('aria-label'), /cavalo \(brancas\)/);
assert.match($('history').textContent, /bxa8=N/);
restart();
checkTitle('Brancas jogam.');

// Drag and drop. After a capture, events keep targeting the origin square.
const pointer = (type, target, x, extra = {}) => target.dispatchEvent(new window.PointerEvent(type, {
  bubbles: true, pointerId: 1, isPrimary: true, button: 0, clientX: x, clientY: 0, ...extra,
}));
const mouseClick = name => square(name).dispatchEvent(new window.MouseEvent('click', { bubbles: true, detail: 1 }));
const hold = (from, extra) => { pointer('pointerdown', square(from), 0, extra); pointer('pointermove', square(from), 40, extra); };
const dragTo = (from, to) => {
  hold(from);
  hit = to ? square(to) : document.body;
  pointer('pointerup', square(from), 80);
  mouseClick(from); // The browser click that follows a mouse drag.
};
const moveCount = () => document.querySelectorAll('.history-row > span:not(:first-child)')
  .values().filter(cell => cell.textContent !== '—').toArray().length;
const assertClean = () => {
  assert.equal(document.querySelectorAll('.drag-ghost, .dragging').length, 0);
  assert.equal(captured.size, 0);
};

hold('e2');
assert.equal(document.querySelectorAll('.drag-ghost').length, 1);
assert.equal(square('e2').classList.contains('dragging'), true);
assert.equal(square('e2').classList.contains('selected'), true);
assert.equal(document.querySelectorAll('.legal').length, 2);
hit = square('e4');
pointer('pointerup', square('e2'), 80);
mouseClick('e2');
assert.equal(moveCount(), 1);
assert.equal(document.querySelectorAll('.selected, .legal').length, 0);
assertClean();
dragTo('d7', 'd5');
dragTo('e4', 'd5');
assert.match($('history').textContent, /exd5/);
assert.equal(moveCount(), 3);
assertClean();

for (const destination of ['e4', null, 'd8']) {
  dragTo('d8', destination); // Illegal square, outside the board and origin.
  assert.equal(moveCount(), 3);
  assert.equal(document.querySelectorAll('.selected, .legal').length, 0);
  assertClean();
}

for (const cancel of [
  () => pointer('pointercancel', square('d8'), 40),
  () => pointer('lostpointercapture', square('d8'), 40),
  () => window.dispatchEvent(new window.Event('blur')),
  () => { acceptRestart = false; restart(); acceptRestart = true; },
]) {
  hold('d8');
  cancel();
  hit = square('d5');
  pointer('pointerup', square('d8'), 80);
  mouseClick('d8');
  assert.equal(moveCount(), 3);
  assert.equal(document.querySelectorAll('.selected, .legal').length, 0);
  assertClean();
}
hold('d8');
restart();
assert.equal(moveCount(), 0);
assertClean();

// Below the threshold the gesture stays a click.
pointer('pointerdown', square('e2'), 0);
pointer('pointermove', square('e2'), 3);
assert.equal(document.querySelectorAll('.drag-ghost').length, 0);
pointer('pointerup', square('e2'), 3);
mouseClick('e2');
assert.equal(square('e2').classList.contains('selected'), true);
assertClean();
// A drag without a trailing click (touch) must not swallow the next keyboard click.
hold('e2');
hit = square('e4');
pointer('pointerup', square('e2'), 80);
square('e7').click();
assert.equal(square('e7').classList.contains('selected'), true);
restart();

for (const extra of [{ button: 2 }, { isPrimary: false }]) {
  hold('e2', extra);
  assertClean();
}
hold('e7'); // Not this side's turn.
assertClean();

playSequence(['a2a4', 'h7h5', 'a4a5', 'h5h4', 'a5a6', 'h4h3', 'a6b7', 'h3g2']);
dragTo('b7', 'a8');
assert.equal($('promotion-dialog').open, true);
assert.equal(moveCount(), 8);
assertClean();
hold('b1');
assertClean();
click('cancel-promotion');
assert.match(square('b7').getAttribute('aria-label'), /peão \(brancas\)/);
dragTo('b7', 'a8');
$('promotion-options').querySelector('[aria-label="Promover a dama"]').click();
assert.match(square('a8').getAttribute('aria-label'), /dama \(brancas\)/);
assert.equal(moveCount(), 9);

restart();
playSequence(['f2f3', 'e7e5', 'g2g4']);
dragTo('d8', 'h4');
checkTitle('Pretas vencem!');
hold('e2');
assertClean();
restart();
console.log('PASS: DOM + real WebAssembly: selection, illegal moves, history, mate, reset/cancel, castling, en passant, promotion and drag and drop.');
window.close();
