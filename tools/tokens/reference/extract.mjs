import { createRequire } from "node:module";
import { readFileSync } from "node:fs";

const [, , modulesDirectory, slotsPath] = process.argv;
const require = createRequire(modulesDirectory + "/");
const seed = require("antd/lib/theme/themes/seed").default;
const defaultAlgorithm = require("antd/lib/theme/themes/default").default;
const darkAlgorithm = require("antd/lib/theme/themes/dark").default;
const compactAlgorithm = require("antd/lib/theme/themes/compact").default;
const formatToken = require("antd/lib/theme/util/alias").default;

const hexByte = (number) => Math.max(0, Math.min(255, number)).toString(16).padStart(2, "0");
const alphaByte = (alpha) => hexByte(Math.round(alpha * 255));

const fullHex = (digits) => (digits.length === 3 ? [...digits].map((digit) => digit + digit).join("") : digits);

function parseColour(text) {
  if (text === "transparent") return "00000000";
  if (text.startsWith("#")) return fullHex(text.slice(1)) + "ff";
  const numbers = text.match(/[\d.]+/g).map(Number);
  const alpha = numbers.length > 3 ? numbers[3] : 1;
  return hexByte(numbers[0]) + hexByte(numbers[1]) + hexByte(numbers[2]) + alphaByte(alpha);
}

function parseShadow(text, count) {
  const layers = text.trim().split(/,\s*(?=-?\d+(?:px)?\s)/);
  if (layers.length !== count) throw new Error("shadow layers " + text);
  return layers.map((layer) => {
    const [x, y, blur, spread, ...colour] = layer.trim().split(/\s+/);
    return [x, y, blur, spread].map((number) => parseInt(number, 10)).concat(parseColour(colour.join(" ")));
  });
}

function lines(token, slotLines) {
  const out = [];
  for (const line of slotLines) {
    const [kind, name, scale] = line.split(/\s+/);
    if (!(name in token)) continue;
    if (kind === "colour") out.push(["colour", name, parseColour(String(token[name]))].join("\t"));
    if (kind === "metric") {
      const raw = String(token[name]);
      const number = raw.endsWith("s") ? parseFloat(raw) : Number(raw);
      out.push(["metric", name, Math.round(number * Number(scale))].join("\t"));
    }
    if (kind === "shadow") {
      parseShadow(token[name], 3).forEach((layer, index) => out.push(["shadow", name, index, ...layer].join("\t")));
    }
  }
  return out;
}

const slotLines = readFileSync(slotsPath, "utf8").split("\n").filter((line) => line.length > 0);
const algorithm = process.env.MODE === "dark" ? darkAlgorithm : defaultAlgorithm;
const compact = process.env.DENSITY === "compact";
const percent = Number(process.env.SCALE || "100");
const overrides = JSON.parse(process.env.SEED || "{}");
const base = { ...seed, ...overrides };
const scaledFont = Math.round((base.fontSize * percent) / 100);
const scaled = { ...base, fontSize: scaledFont, controlHeight: base.controlHeight + scaledFont - base.fontSize };
const derive = (token) => (compact ? compactAlgorithm(token, algorithm(token)) : algorithm(token));
console.log(lines(formatToken(derive(scaled)), slotLines).join("\n"));
