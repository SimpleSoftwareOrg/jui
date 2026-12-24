// tools/scenario/tests/rules_test.mjs: every rule named in the C of tools/scenario/invariants (a string of the form [a-z][a-z0-9_]*; a
// catalog's name has dots) has a file in rules/ and every file is named
// in the C, or in js/<rule>.mjs for a rule that is judged on the messages, so a rule needs no number and no shared list; each file starts
// with the comment that says what the rule asserts, and exports the words for a finding's detail. Exit 0: all of it holds.
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { invariantDetail, invariantRules } from '../js/invariants.mjs';

const invariants = join(dirname(fileURLToPath(import.meta.url)), '../invariants');
const read = (folder) => readdirSync(join(invariants, folder)).filter((name) => /\.(c|mjs)$/.test(name)).map((name) => [name, readFileSync(join(invariants, folder, name), 'utf8')]);
const named = new Set(read('src').flatMap(([, text]) => [...text.replace(/^#include.*$/gm, '').matchAll(/"([a-z][a-z0-9_]*)"/g)].map(([, name]) => name)));
const onMessages = (name) => {
  const judge = join(invariants, '../js', `${name}.mjs`);
  return existsSync(judge) && readFileSync(judge, 'utf8').includes(`rule: '${name}'`);
};
const problems = [
  ...[...named].filter((name) => !invariantRules.includes(name)).map((name) => `src names the rule "${name}", which has no file rules/${name}.mjs`),
  ...invariantRules.filter((name) => !named.has(name) && !onMessages(name)).map((name) => `rules/${name}.mjs is a rule that no source in src names`),
  ...read('rules').filter(([, text]) => !/^\/\/ \S.{20}/.test(text)).map(([name]) => `rules/${name} does not start with what the rule asserts`),
  ...invariantRules.filter((rule) => !/\S/.test(invariantDetail({ rule, detail: 1 }))).map((name) => `rules/${name}.mjs has no words for a detail`),
];
if (!named.size) problems.push('no rule is named in src');
for (const problem of problems) console.error(`rules_test: ${problem}`);
console.log(`rules_test: ${invariantRules.length} rules, ${problems.length} problems`);
process.exit(problems.length ? 1 : 0);
