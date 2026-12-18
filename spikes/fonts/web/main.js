async function bytes(path) {
  return (await fetch(path)).arrayBuffer();
}

async function localFontAccess() {
  const result = { queryLocalFontsInWindow: typeof window.queryLocalFonts };
  try {
    result.permission = (await navigator.permissions.query({ name: 'local-fonts' })).state;
  } catch (error) {
    result.permission = `query failed: ${error.name}`;
  }
  if (typeof window.queryLocalFonts === 'function') {
    try {
      const fonts = await window.queryLocalFonts();
      result.withoutGesture = `resolved with ${fonts.length} fonts`;
    } catch (error) {
      result.withoutGesture = `${error.name}: ${error.message}`;
    }
  }
  return result;
}

function htmlInCanvas() {
  const canvas = document.getElementById('probe');
  const context = canvas.getContext('2d');
  return {
    drawElementImage: typeof context.drawElementImage,
    captureElementImage: typeof canvas.captureElementImage,
    canvasContentAttribute: 'content' in canvas,
    drawElementImageToTexture: typeof GPUQueue === 'function' ? typeof GPUQueue.prototype.drawElementImageToTexture : 'no GPUQueue',
    shapeText: typeof context.shapeText,
  };
}

window.juiResult = (async () => {
  const [fontBytes, wasmBytes] = await Promise.all([bytes('noto-subset.ttf'), bytes('text.wasm')]);
  const worker = new Worker('worker.js');
  const measured = new Promise((resolve, reject) => {
    worker.onmessage = ({ data }) => resolve(data);
    worker.onerror = (event) => reject(new Error(event.message));
  });
  worker.postMessage({ fontBytes, wasmBytes });
  const result = await measured;
  result.window = { localFontAccess: await localFontAccess(), htmlInCanvas: htmlInCanvas(),
    userAgent: navigator.userAgent, crossOriginIsolated: window.crossOriginIsolated };
  return result;
})();
