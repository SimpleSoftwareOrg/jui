import { startJui } from './js/main.js';

const params = new URLSearchParams(location.search);
const messages = [];

window.juiMessages = messages;
window.juiReady = startJui(document.getElementById('screen'), {
  core: params.get('core') || 'jui.wasm',
  protocol: params.get('protocol'),
  stream: params.get('stream'),
  actions: params.get('actions'),
  packages: params.has('packages') ? params.get('packages') : 'catalogs/manifest.json',
  debug: params.has('debug'),
  readback: params.has('debug'),
  expectAdapter: params.get('adapter'),
  renderIn: params.get('render') || 'auto',
  onMessage: (source, data) => messages.push({ source, ...data }),
}).then((jui) => { window.jui = jui; return true; });
