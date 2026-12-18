import { startJui } from './jui_driver.js';

const cropWidth = 512;
const cropHeight = 320;
const marks = { script: performance.now() };

function requireSwiftShader(adapter) {
  const info = adapter && adapter.info;
  if (!info || info.architecture !== 'swiftshader') throw new Error('refusing: adapter is not SwiftShader');
  marks.adapter = performance.now();
  marks.adapterInfo = { vendor: info.vendor, architecture: info.architecture, fallback: info.isFallbackAdapter };
}

async function run() {
  let readback;
  let shaderInfo;
  const wantsReadback = location.search.includes('readback');
  const hooks = {
    usage: wantsReadback ? GPUTextureUsage.COPY_SRC : 0,
    checkAdapter: requireSwiftShader,
    ready: () => { marks.wasmAndDevice = performance.now(); },
    shader: (module) => { shaderInfo = module.getCompilationInfo(); },
    encoded: (encoder, texture, device) => {
      if (!wantsReadback || readback) return;
      readback = device.createBuffer({ size: cropWidth * cropHeight * 4, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
      encoder.copyTextureToBuffer({ texture }, { buffer: readback, bytesPerRow: cropWidth * 4 }, [cropWidth, cropHeight]);
    },
  };
  const { gpu } = await startJui(document.getElementById('screen'), 'jui.wasm', hooks);
  marks.submitted = performance.now();
  await gpu.device.queue.onSubmittedWorkDone();
  marks.firstFrame = performance.now();
  const compilation = await shaderInfo;
  marks.shaderMessages = compilation.messages.map((message) => `${message.type}: ${message.message}`);
  if (!wantsReadback) return { marks, format: gpu.format };
  await readback.mapAsync(GPUMapMode.READ);
  const pixels = new Uint8Array(readback.getMappedRange()).slice();
  let binary = '';
  for (let index = 0; index < pixels.length; index += 32768) binary += String.fromCharCode(...pixels.subarray(index, index + 32768));
  return { marks, format: gpu.format, crop: btoa(binary) };
}

window.juiResult = run();
