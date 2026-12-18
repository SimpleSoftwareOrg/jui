import { pathToFileURL } from "node:url";
const { Hct } = await import(pathToFileURL(process.argv[2]).href);
const out = [];
for (let hue = 0; hue < 360; hue += 30) for (const chroma of [0, 6, 16, 36, 84, 120, 200]) for (const tone of [0, 4, 10, 20, 30, 40, 49.5, 60, 70.2, 80, 90, 95, 99, 100])
  out.push([hue, chroma, tone, Hct.from(hue, chroma, tone).toInt().toString(16)].join("\t"));
console.log(out.join("\n"));
