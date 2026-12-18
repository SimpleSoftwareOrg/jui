import { createRing, isRing, now, openWriter } from './channel.js';

const ringCapacity = 65536;
const inputRecordBytes = 32;
const inputKind = 4;
const inputActions = { pointerdown: 1, pointerup: 2, keydown: 3 };

export function link(shared) {
  if (shared) {
    const ring = createRing(ringCapacity);
    return [ring, ring];
  }
  const channel = new MessageChannel();
  return [channel.port1, channel.port2];
}

export function transferables(...ends) {
  return ends.filter((end) => !isRing(end));
}

function inputWriter(end) {
  const writer = openWriter(end);
  let sequence = 0;
  return (action, x, y, code, stamp) => {
    const record = new DataView(new ArrayBuffer(inputRecordBytes));
    record.setUint32(0, inputRecordBytes, true);
    record.setUint16(4, inputKind, true);
    record.setUint32(8, ++sequence, true);
    record.setUint32(16, action, true);
    record.setInt32(20, x, true);
    record.setInt32(24, y, true);
    record.setUint32(28, code, true);
    return writer.send(new Uint8Array(record.buffer), stamp);
  };
}

function eventTime(event) {
  return performance.timeOrigin + event.timeStamp;
}

function listen(canvas, sendInput) {
  const pointer = (event) => sendInput(inputActions[event.type], Math.round(event.offsetX), Math.round(event.offsetY),
    event.button, eventTime(event));
  canvas.addEventListener('pointerdown', pointer);
  canvas.addEventListener('pointerup', pointer);
  canvas.addEventListener('keydown', (event) => sendInput(inputActions.keydown, 0, 0, event.keyCode, eventTime(event)));
}

export function startJui(canvas, onMessage) {
  const shared = self.crossOriginIsolated === true;
  const protocol = new Worker('protocol_worker.js', { type: 'module' });
  const render = new Worker('render_worker.js', { type: 'module' });
  const [recordsOut, recordsIn] = link(shared);
  const [actionsOut, actionsIn] = link(shared);
  const [inputOut, inputIn] = link(shared);
  const offscreen = canvas.transferControlToOffscreen();
  protocol.onmessage = ({ data }) => onMessage('protocol', data);
  render.onmessage = ({ data }) => onMessage('render', data);
  render.postMessage({ type: 'start', canvas: offscreen, records: recordsIn, actions: actionsOut, input: inputIn },
    [offscreen, ...transferables(recordsIn, actionsOut, inputIn)]);
  protocol.postMessage({ type: 'start', records: recordsOut, actions: actionsIn }, transferables(recordsOut, actionsIn));
  const sendInput = inputWriter(inputOut);
  listen(canvas, sendInput);
  return { shared, protocol, render, startedAt: now() };
}
