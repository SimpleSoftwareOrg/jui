import { startRender, uploadReplay } from './render_host.js';

let state = null;
let canvas = null;

async function probe() {
  const adapter = self.navigator && navigator.gpu ? await navigator.gpu.requestAdapter() : null;
  postMessage({ type: 'probe', gpu: adapter !== null });
}

async function debugCommand(message) {
  const debug = await import('./debug.js');
  postMessage(await debug.run(state, message));
}

onmessage = ({ data }) => {
  if (data.type === 'probe') probe();
  if (data.type === 'start') {
    canvas = data.canvas;
    startRender(data, (message) => postMessage(message), (callback) => requestAnimationFrame(callback)).then((started) => { state = started; })
      .catch((error) => postMessage({ type: 'error', error: String(error.stack || error) }));
  }
  if (data.type === 'resize' && canvas) {
    canvas.width = data.width;
    canvas.height = data.height;
  }
  if (data.type === 'debug') debugCommand(data);
  if (data.type === 'replay' && state) uploadReplay(state, data.url, data.keepalive).then((result) => postMessage({ ...result, id: data.id }));
};
