import { readFileSync } from 'node:fs';

const warmupShare = 0.1;
const [isolatedPath, plainPath] = process.argv.slice(2);

function load(path) {
  return readFileSync(path, 'utf8').split('\n').filter(Boolean).map((line) => JSON.parse(line));
}

function quantile(values, share) {
  const sorted = [...values].sort((left, right) => left - right);
  return sorted[Math.min(sorted.length - 1, Math.floor(share * sorted.length))];
}

function mean(values) {
  return values.reduce((sum, value) => sum + value, 0) / values.length;
}

function fixed(value, digits = 0) {
  return value.toFixed(digits);
}

function pooled(runs, mode, field, size) {
  return runs.flatMap((run) => {
    const bench = run.benches.find((entry) => entry.mode === mode);
    const values = bench ? bench[field][size] : [];
    return values.slice(Math.floor(values.length * warmupShare));
  });
}

function latencyTable(runs) {
  const modes = { 'ring-wait': 'SAB ring, consumer blocked in `Atomics.wait`', 'ring-async': 'SAB ring, consumer in `Atomics.waitAsync`',
    transfer: '`postMessage` + transferred `ArrayBuffer`' };
  const lines = ['| channel | batch | one-way median µs | mean µs | p90 µs | p99 µs | max µs | round trip median µs | samples |',
    '|---|---|---|---|---|---|---|---|---|'];
  for (const [mode, label] of Object.entries(modes)) {
    for (const size of [1, 16, 256]) {
      const oneWay = pooled(runs, mode, 'oneWay', size);
      if (!oneWay.length) continue;
      const roundTrip = pooled(runs, mode, 'roundTrip', size);
      lines.push(`| ${label} | ${size} | ${fixed(quantile(oneWay, 0.5))} | ${fixed(mean(oneWay), 1)} | ${fixed(quantile(oneWay, 0.9))} | ` +
        `${fixed(quantile(oneWay, 0.99))} | ${fixed(Math.max(...oneWay))} | ${fixed(quantile(roundTrip, 0.5))} | ${oneWay.length} |`);
    }
  }
  return lines.join('\n');
}

function coarseSummary(runs) {
  const trips = [1, 16, 256].flatMap((size) => pooled(runs, 'transfer', 'roundTrip', size));
  const within = trips.filter((value) => value <= 100).length;
  return `Only the transfer fallback runs (no SharedArrayBuffer). performance.now() steps by 100 µs here, so one-way ` +
    `times are below resolution: ${within} of ${trips.length} round trips (all batch sizes) read ≤ 100 µs, the largest ` +
    `${fixed(Math.max(...trips))} µs.`;
}

function medianOf(runs, pick) {
  return quantile(runs.map(pick), 0.5);
}

function allOf(runs, pick, digits = 1) {
  return runs.map((run) => fixed(pick(run), digits)).join(', ');
}

function startupTable(label, runs) {
  const rows = [
    ['navigation → harness script', (run) => run.scriptStart - run.navigationStart],
    ['navigation → workers created (`new Worker` → worker `timeOrigin`)', (run) => run.protocolOrigin - run.navigationStart],
    ['navigation → protocol worker ready (wasm instantiated)', (run) => run.protocolReady - run.navigationStart],
    ['render worker: start → adapter + device', (run) => run.renderReady.device - run.renderReady.started],
    ['navigation → render worker has adapter + device', (run) => run.renderReady.device - run.navigationStart],
    ['navigation → first frame done', (run) => run.cold.done - run.navigationStart],
    ['**first JSON byte → first frame done (cold)**', (run) => run.cold.milliseconds],
    ['first JSON byte → last record written', (run) => run.cold.lastRecord - run.cold.firstByte],
    ['first JSON byte → records read by render worker', (run) => run.cold.read - run.cold.firstByte],
    ['frame submitted → `onSubmittedWorkDone` (cold, includes pipeline compile)', (run) => run.cold.done - run.cold.submitted],
    ['**first JSON byte → frame done (warm update, 16 new components)**', (run) => run.warm.milliseconds],
    ['**pointerdown event → A2UI action JSON in protocol worker**', (run) => run.action.milliseconds],
  ];
  const lines = [`| ${label} | median ms | each run ms |`, '|---|---|---|'];
  for (const [name, pick] of rows) lines.push(`| ${name} | ${fixed(medianOf(runs, pick), 1)} | ${allOf(runs, pick)} |`);
  lines.push(`| rAF ticks in the render worker between first byte and the drawn frame (cold / warm) | ` +
    `${medianOf(runs, (run) => run.cold.rafTicksAfterFirstByte)} / ${medianOf(runs, (run) => run.warm.rafTicksAfterFirstByte)} | ` +
    `${allOf(runs, (run) => run.cold.rafTicksAfterFirstByte, 0)} / ${allOf(runs, (run) => run.warm.rafTicksAfterFirstByte, 0)} |`);
  return lines.join('\n');
}

function checks(label, runs) {
  const lines = [`| ${label} | value |`, '|---|---|'];
  const first = runs[0];
  lines.push(`| browser | ${first.browser} |`);
  lines.push(`| crossOriginIsolated / typeof SharedArrayBuffer / typeof Atomics.waitAsync | ${first.capabilities.crossOriginIsolated} / ` +
    `${first.capabilities.sharedArrayBuffer} / ${first.capabilities.waitAsync} |`);
  lines.push(`| smallest performance.now() step | ${allOf(runs, (run) => run.capabilities.timerProbe)} µs |`);
  lines.push(`| channel used by the page | ${first.capabilities.crossOriginIsolated ? 'SAB rings' : 'MessagePort + transferred ArrayBuffer'} |`);
  lines.push(`| render worker adapter | ${first.renderReady.adapter.vendor} / ${first.renderReady.adapter.architecture}, fallback ${first.renderReady.adapter.fallback}, canvas format ${first.renderReady.format} |`);
  lines.push(`| quads whose centre pixel matches (readback) | ${allOf(runs, (run) => run.verified.matched, 0)} of ${first.verified.count} |`);
  lines.push(`| action JSON carries the clicked component id | ${runs.every((run) => run.action.idMatches)} |`);
  lines.push(`| protocol failures / rejected records | ${runs.reduce((sum, run) => sum + run.cold.failures + run.warm.failures, 0)} / ` +
    `${runs.reduce((sum, run) => sum + run.benches.reduce((total, bench) => total + bench.rejected, 0), 0)} |`);
  lines.push(`| /dev/dri descriptors seen in Chrome processes | ${runs.reduce((sum, run) => sum + run.gpuDeviceFiles.open, 0)} in ` +
    `${runs.reduce((sum, run) => sum + run.gpuDeviceFiles.samples, 0)} samples |`);
  lines.push(`| console messages | ${runs.reduce((sum, run) => sum + run.console.length, 0)} |`);
  return lines.join('\n');
}

function failures(runs) {
  return runs.filter((run) => run.error).map((run) => `- ${run.page}: ${run.error}`).join('\n');
}

const isolated = load(isolatedPath);
const plain = load(plainPath);
const broken = failures([...isolated, ...plain]);
if (broken) { console.log(broken); process.exit(1); }
console.log('### Channel latency, cross-origin isolated page\n');
console.log(latencyTable(isolated));
console.log('\n### Channel latency, page without COOP/COEP\n');
console.log(coarseSummary(plain));
console.log('\n### Startup and end-to-end\n');
console.log(startupTable('isolated page', isolated));
console.log('');
console.log(startupTable('page without COOP/COEP', plain));
console.log('\n### Checks\n');
console.log(checks('isolated page', isolated));
console.log('');
console.log(checks('page without COOP/COEP', plain));
