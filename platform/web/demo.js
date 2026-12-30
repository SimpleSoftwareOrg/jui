import { startJui } from './js/main.js';

const params = new URLSearchParams(location.search);
const messages = [];

window.juiMessages = messages;
window.juiReady = startJui(document.getElementById('screen'), {
  core: params.get('core') || 'jui.wasm',
  protocol: params.get('protocol'),
  stream: params.get('stream'),
  actions: params.get('actions'),
  replay: params.get('replay'),
  recordingCore: params.get('recording') || 'jui.recording.wasm',
  packages: params.has('packages') ? params.get('packages') : 'catalogs/manifest.json',
  layout: params.get('layout') || 'catalogs/manifest.json',
  shader: params.get('shader') || 'quad.wgsl',
  fonts: params.get('fonts') || 'fonts/fonts.json',
  debug: params.has('debug'),
  readback: params.has('debug'),
  expectAdapter: params.get('adapter'),
  scheme: params.get('scheme'),
  renderIn: params.get('render') || 'auto',
  startLine: params.get('line') !== 'off',
  outerScrolls: params.has('outer'),
  felt: params.has('felt'),
  onMessage: (source, data) => messages.push({ source, at: performance.now(), ...data }),
}).then((jui) => { window.jui = jui; return true; });
