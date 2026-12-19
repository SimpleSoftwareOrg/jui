import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { parseSession } from '../js/from_replay.mjs';
import { loadTable } from '../js/records.mjs';

const [path, wanted] = process.argv.slice(2);
const root = join(import.meta.dirname, '../../..');
const bytes = new Uint8Array(readFileSync(path));
const frameKind = 3;
const frames = parseSession(loadTable(join(root, 'records/records.tsv')), bytes).entries.filter((entry) => entry.kind === frameKind);
frames[Number(wanted)].body[0] ^= 1;
process.stdout.write(bytes);
