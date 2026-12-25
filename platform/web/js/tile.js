// A canvas inside a longer page (#1738): who gets a turn of the wheel and a swipe of the finger, JUI or the page around it. `main.js` loads
// this file when the core first says that a direction is closed; it never says so of a canvas that fills the window. `editor.word` is the
// core's last word, 1024 to 8192: nothing can move up, down, left, right. The first event of a turn or a swipe decides for all of it, as
// browsers do between an inner scroller and the page.
// 200 ms without a wheel event begin a new turn, and so does a pointer that has itself moved more than 10 CSS px from where the turn began.
// For 100 ms at a new place the core's word is still about the old one: JUI keeps such a turn, a turn too many rather than a page that jumps.
let mine, last = -200, moved, left, top;

const follow = ({ timeStamp, clientX, clientY }) => {
  if (!(Math.hypot(clientX - left, clientY - top) <= 10)) [moved, left, top] = [timeStamp, clientX, clientY];
};
const begins = (event) => {
  follow(event);
  const before = last;
  last = event.timeStamp;
  return last - before >= 200 || moved > before;
};

// A turn that began beside the tile stays the page's when the tile comes under the pointer.
addEventListener('wheel', (event) => { if (begins(event)) mine = false; }, { passive: true });
addEventListener('pointermove', follow, true);

// Can a box around the canvas scroll along that axis? What is around an <iframe> only its page can say (`outerScrolls`, #1808).
// The document's scroller does, unless a site has locked it with `overflow: hidden` on the body.
const room = (box, side, axis, page = box === document.scrollingElement) => box && (box['scroll' + side] > box['client' + side]
  && (page ? /visible|auto|scroll/ : /auto|scroll/).test(getComputedStyle(page ? document.body : box)[axis]) || room(box.parentElement, side, axis));

export const tile = ({ canvas, a11y, config, life: { signal }, input: { editor } }) => [canvas, editor.element].forEach((target) => {
  // A canvas can be started again after stop(): then it has another editor. A password field brings another element.
  if (target.tile === editor) return;
  target.tile = editor;
  // All of it ends with stop().
  const options = { capture: true, signal };
  if (target === canvas) {
    // The text field and the accessibility mirror lie over the canvas; an empty update puts them there again, also when the page has scrolled
    // before this file came.
    const follows = () => a11y.apply(new Uint8Array());
    follows();
    addEventListener('scroll', follows, options);
    // main.js's own listener stays on the canvas: a stopped one leaves the wheel to the page.
    signal.addEventListener('abort', () => (editor.passes = true));
  }
  target.style.touchAction = 'manipulation';
  // Before main.js's own listener on the same element. Only on the window, the document and the body a browser takes a listener for passive.
  const listen = (type, listener) => target.addEventListener(type, listener, options);
  const open = (way, bit) => way && !(editor.word & (way < 0 ? bit : 2 * bit));
  // A thumb begins in an arc: a way across is the page's only when JUI has nothing up or down either.
  const ours = (across, down) => open(down, 1024) || (across ** 2 > down ** 2
    ? open(across, 4096) || !(config.outerScrolls || room(canvas, 'Width', 'overflowX')) : !(config.outerScrolls || room(canvas, 'Height', 'overflowY')));
  let from, swipe;
  // Another listener may want an event that is the page's: main.js leaves it alone, nobody stops it.
  listen('wheel', (event) => {
    if (begins(event)) mine = last - moved < 100 || (event.shiftKey && !event.deltaX ? ours(event.deltaY, 0) : ours(event.deltaX, event.deltaY));
    // The browser scrolls with it already, and may have brought the tile under the pointer by that: the whole turn is the page's.
    editor.passes = !(mine &&= event.cancelable);
  });
  listen('touchstart', ({ targetTouches }) => { if (!targetTouches[1]) [from, swipe] = targetTouches; });
  listen('touchmove', (event) => {
    const [at, second] = event.targetTouches;
    swipe ??= !second && ours(from.clientX - at.clientX, from.clientY - at.clientY);
    if (swipe && event.cancelable) event.preventDefault();
  });
});
