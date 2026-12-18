import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const [layoutPath, webDirectory] = process.argv.slice(2);
const layout = JSON.parse(readFileSync(layoutPath, 'utf8'));
const modules = { core: 'core_window', basic: 'basic_window', chart: 'chart_window' };

function stackTop(bytes) {
  let offset = 8;
  const leb = () => {
    let value = 0;
    for (let shift = 0; ; shift += 7) {
      const byte = bytes[offset++];
      value += (byte & 127) * 2 ** shift;
      if (byte < 128) return value;
    }
  };
  while (offset < bytes.length) {
    const id = bytes[offset++];
    const end = leb() + offset;
    if (id === 6 && leb() > 0 && bytes[offset + 2] === 0x41) {
      offset += 3;
      return leb();
    }
    offset = end;
  }
  throw new Error('no __stack_pointer global');
}

let failed = false;
for (const window of layout.windows) {
  const top = stackTop(readFileSync(join(webDirectory, `${modules[window.name]}.wasm`)));
  const fits = top <= window.memoryEnd;
  failed ||= !fits;
  console.log(`${window.name}: window ${window.memoryFirst}..${window.memoryEnd}, used up to ${top}, ${fits ? 'fits' : 'OVERFLOWS'}`);
}
process.exit(failed ? 1 : 0);
