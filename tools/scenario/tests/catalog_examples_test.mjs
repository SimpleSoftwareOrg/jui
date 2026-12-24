// Every example in a catalog's `instructions` is what an agent copies, so the protocol has to take it: a list of components between backticks is
// sent as a page of the Basic catalog, and nothing may be refused (#1584).
// Usage: node catalog_examples_test.mjs RUNNER
import { spawnSync } from 'node:child_process';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(fileURLToPath(import.meta.url), '../../../..');
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
let examples = 0;
let failures = 0;
for (const name of readdirSync(join(root, 'catalogs'))) {
  let instructions;
  try {
    ({ instructions } = JSON.parse(readFileSync(join(root, 'catalogs', name, 'catalog.json'), 'utf8')));
  } catch (error) {
    if (error.code === 'ENOENT' || error.code === 'ENOTDIR') continue; // core/ and BUCK have none
    throw error;
  }
  for (const [, text] of instructions.matchAll(/`(\[\{.*?\}\])`/g)) {
    examples += 1;
    const message = { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic, components: JSON.parse(text), dataModel: {} } };
    const run = spawnSync(process.argv[2], ['messages'], { input: `${JSON.stringify(message)}\n`, encoding: 'utf8' });
    const said = run.status === 0 ? run.stdout.trim() : `the runner ended with ${run.status}: ${run.stderr.trim()}`;
    if (said) {
      failures += 1;
      console.log(`FAIL ${name}: ${text.slice(0, 80)}...: ${said.slice(0, 300)}`);
    }
  }
}
console.log(`catalog_examples: ${examples} examples, ${failures} refused`);
process.exit(failures > 0 || examples === 0 ? 1 : 0);
