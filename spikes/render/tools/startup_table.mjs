import { readFileSync } from 'node:fs';

const median = (values) => [...values].sort((first, second) => first - second)[Math.floor(values.length / 2)];
console.log('| page | runs | first frame median ms | min | max | other marks (median ms) |');
console.log('|---|---|---|---|---|---|');
for (const argument of process.argv.slice(2)) {
  const [label, path] = argument.split('=');
  const runs = readFileSync(path, 'utf8').trim().split('\n').map((line) => JSON.parse(line)).filter((run) => run.marks);
  const frames = runs.map((run) => run.marks.firstFrame);
  const keys = Object.keys(runs[0].marks).filter((key) => typeof runs[0].marks[key] === 'number' && key !== 'firstFrame');
  const others = keys.map((key) => `${key} ${median(runs.map((run) => run.marks[key])).toFixed(0)}`).join(', ');
  console.log(`| ${label} | ${runs.length} | ${median(frames).toFixed(0)} | ${Math.min(...frames).toFixed(0)} | ${Math.max(...frames).toFixed(0)} | ${others} |`);
}
