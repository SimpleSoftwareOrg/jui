import { headerBytes, kind, now, pointerPhase } from './main.js';

// How long a person waited for an answer (docs/web-driver.md, "How long a person waits"): for each press that made an action, when the finger came
// down, when it was lifted, when the first picture after it was drawn and when the first one that holds the whole answer was. Only a page with
// the option `felt` loads this file, when it has started. It asks for no frame and changes none.
const action = 11; // the kind of the core's record (records/records.tsv), which the driver's own table leaves out
const [kindAt, causeAt, timeAt, phaseAt] = [4, 12, 16, 24];
const remembered = 64;
const waiting = 8;

export function open(state, each) {
  const inputs = [];
  let presses = [];
  let unseen = [];
  let begun;
  // On the clock of now(), as the times of every other message.
  const at = (view, start) => performance.timeOrigin + (Number(view.getBigUint64(start + timeAt, true)) - state.clockShift) / 1000;
  const begins = (is, view, start) => is === kind.text || is === kind.a11y_action ||
    ((is === kind.pointer || is === kind.key) && view.getUint32(start + phaseAt, true) === pointerPhase.down);
  const felt = {
    // The person's records, before the core has them.
    hear(source) {
      if (!source.used) return;
      const view = new DataView(source.sourceBuffer.buffer);
      const taken = now();
      let start = 0;
      each(source, (is, sequence, end) => {
        if (end - start >= phaseAt) {
          const time = at(view, start);
          if (begins(is, view, start)) unseen = [...unseen, begun = { down: time }].slice(-waiting);
          inputs[sequence % remembered] = { sequence, up: time, begun, taken };
        }
        start = end;
      });
    },
    // The core's records on their way to the agent.
    sent(bytes) {
      const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
      for (let start = 0; start < bytes.length; start += Math.max(headerBytes, view.getUint32(start, true))) {
        const input = view.getUint32(start + causeAt, true);
        const from = inputs[input % remembered];
        if (view.getUint32(start + kindAt, true) === action && from?.begun && from.sequence === input) presses = [...presses, { ...from, given: now() }].slice(-waiting);
      }
    },
    drawn() {
      if (!unseen.length && !presses.length) return;
      const time = now();
      unseen.forEach((press) => { press.reacted = time; });
      unseen = [];
      const answered = state.exports.jui_web_answered?.() >>> 0;
      const press = presses.find(({ sequence }) => sequence === answered);
      if (press) state.post({ type: 'felt', input: answered, down: press.begun.down, up: press.up, reacted: press.begun.reacted, taken: press.taken, given: press.given, drawn: time });
      // An answer to a later press ends the wait for the ones before it: the numbers go on past the largest, as in the core.
      if (answered) presses = presses.filter(({ sequence }) => (sequence - answered | 0) > 0);
    },
  };
  const send = state.actionWriter;
  // Measuring never costs a press or a picture: its first error ends it for this page, and what called it goes on.
  for (const [name, measure] of Object.entries(felt)) {
    felt[name] = (given) => {
      try {
        measure(given);
      } catch (error) {
        state.felt = null;
        state.actionWriter = send;
        console.warn('jui: felt ended', error);
      }
    };
  }
  state.felt = felt;
  state.actionWriter = (bytes) => {
    felt.sent(bytes); // first: the writer may give the bytes away
    send(bytes);
  };
}
