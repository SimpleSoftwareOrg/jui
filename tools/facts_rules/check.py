#!/usr/bin/env python3
"""tools/facts_rules/check.py LISTING OUT: two stages of the gate, semantic-suppressions and symbols, over the facts that the release build left.

LISTING is Buck2's --show-full-output of `build //... EXTRA`, EXTRA being the targets that `check.py --extra` prints. Nothing is compiled here:
the facts of every module are read from the listing, and `rigor judge` decides (gate/docs/judges.md). OUT is a folder for its files.

A rule of blocks.tsv blocks: a finding of it in a target of JUI is red. Every other rule is counted and printed, and never red.
Each rule of blocks.tsv must also name its planted fault (plants/, and MADE below). A rule that does not see its plant does not look, and that is red.
No answer is no green: a module without facts, empty or foreign facts, a judge that fails or leaves nothing, and an answer about fewer targets or
files than it was given are red. Exit 0: green; 1: red; 2: the check could not run.
"""
import collections
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PLANTS = '//tools/facts_rules/plants:'
LIBC, JUDGE = 'toolchains//:libc_symbols', 'jui//tools/facts_rules:judge'  # the second is a folder with the program rigor
PLATFORM = 'toolchains//:linux_release'
MADE = {  # facts made from those of a plant, for what no BUCK file of JUI can say: a label, what it is made from, and what is other
    'fuzzer': ('reaches', {'kind': 'c_fuzz', 'deps': [PLANTS + 'faults']}),  # what makes the hook of faults.c count, without a fuzz run in CI
    'borrower': ('reaches', {'deps': ['gate//third_party/tls_peer:tls_peer']}),
    'orphan': ('reaches', {'deps': [PLANTS + 'nobody']}),
}
CTEST = {'schema': 1, 'kind': 'c_library', 'label': 'gate//ctest:ctest', 'deps': [], 'system_libs': [], 'units': []}  # the gate builds its facts only in a
# project of its own, not in a product; policy.toml trusts it, so no rule judges it. Its functions are unknown here: undeclared-symbol counts them
LIBRARY = {'schema': 1, 'kind': 'c_third_party', 'label': 'gate//third_party/tls_peer:tls_peer', 'deps': [], 'units': []}
CODES = {'PASS': 0, 'FAIL': 1}


class Red(Exception):
    pass


def buck2(*words):
    command = [os.environ.get('BUCK2', 'gate/tools/buck2'), *words]
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if done.returncode != 0:
        raise Red(f'no answer from {" ".join(words)}: {done.stderr[-2000:]}')
    return done.stdout


def short(label):
    """jui//a:b (platform) is //a:b in the facts"""
    return re.sub(r'^jui//', '//', label.split(' ')[0])


def expected():
    """every module that the release build must leave facts of; Buck2 leaves out what linux cannot build"""
    config = ('--config-file', '.github/ci/local.buckconfig')
    text = buck2('cquery', *config, '--target-platforms', PLATFORM, 'kind("^c_facts$", //...)')
    return {short(line)[:-len('_facts')] for line in text.splitlines() if line}


def threads():
    """{test: whether its BUCK file says that it starts threads}"""
    text = buck2('uquery', '--config-file', '.github/ci/local.buckconfig', '--output-attribute', '^(test|threads)$', 'kind("^ctest_results$", //...)')
    return {short(node['test']): bool(node.get('threads')) for node in json.loads(text).values()}


def outputs(listing):
    with open(listing) as lines:
        return dict(line.rstrip('\n').split(' ', 1) for line in lines if ' ' in line)


def facts_of(path, label):
    try:
        with open(path) as file:
            facts = json.load(file)
    except (OSError, ValueError) as error:
        raise Red(f'{label}: no facts: {error}') from None
    if not isinstance(facts, dict) or facts.get('label') != label or not isinstance(facts.get('units'), list):
        raise Red(f'{label}: the file holds no facts of it')
    return facts


def gather(built, modules):
    """{label: facts} of all modules and of what is made here"""
    missing = sorted(label for label in modules if f'jui{label}_facts' not in built)
    if not modules or missing:
        raise Red(f'the build left no facts of {len(missing)} of {len(modules)} modules: {" ".join(missing[:9])}')
    facts = {label: facts_of(built[f'jui{label}_facts'], label) for label in modules}
    for name, (source, other) in MADE.items():
        if PLANTS + source not in facts:
            raise Red(f'the plant {source} has no facts')
        facts[PLANTS + name] = facts[PLANTS + source] | other | {'label': PLANTS + name}
    return facts | {one['label']: one for one in (CTEST, LIBRARY)}


def policy(labels):
    """policy.toml, and for each target that it does not name an entry that permits nothing: without an entry a rule of exports does not look"""
    with open(f'{HERE}/policy.toml') as file:
        text = file.read()
    named = set(re.findall(r'^\[module\."([^"]+)"\]', text, re.M))
    return text + ''.join(f'\n[module."{label}"]\nexports = []\n' for label in sorted(labels) if label.startswith('//') and label not in named)


def judge(rigor, stage, inputs, out):
    """the findings of one stage; whatever is not a whole answer about all of the facts is red"""
    manifest, result = f'{out}/{stage}.json', f'{out}/{stage}.result.json'
    with open(manifest, 'w') as file:
        json.dump({'schema': 1, 'gate': stage, 'inputs': inputs}, file)
    if os.path.exists(result):
        os.remove(result)
    done = subprocess.run([rigor, 'judge', stage, '--inputs', manifest, '--out', result], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        with open(result) as file:
            answer = json.load(file)
        findings, status = answer['findings'], answer['status']
        seen = answer['metadata']['targets'], answer['metadata']['units']
    except (OSError, ValueError, KeyError, TypeError) as error:
        raise Red(f'{stage}: no judgement (exit {done.returncode}, {type(error).__name__} {error}): {done.stdout[-2000:]}') from None
    if CODES.get(status) != done.returncode or not isinstance(findings, list):
        raise Red(f'{stage}: exit {done.returncode} and status {status} are no judgement: {json.dumps(findings)[:2000]}')
    return findings, seen


def blocks():
    """[(stage, rule, planted target)]"""
    with open(f'{HERE}/blocks.tsv') as lines:
        rows = [line.rstrip('\n').split('\t') for line in lines if line.strip() and not line.startswith('#')]
    if not rows or any(len(row) != 4 for row in rows) or len({row[1] for row in rows}) != len(rows):
        raise Red('blocks.tsv: a row is not stage, rule, planted target and words, or a rule stands twice, or it is empty')
    return [tuple(row[:3]) for row in rows]


def where(finding):
    return finding.get('target') or finding.get('module') or ''


def said(finding):
    """one finding on one line, whatever its rule adds"""
    place = f"{finding['file']}:{finding.get('line', '')}" if finding.get('file') else ''
    rest = ' '.join(f'{key}={value}' for key, value in finding.items() if key not in ('rule', 'severity', 'target', 'module', 'file', 'line'))
    return f"{finding['rule']}\t{where(finding)}\t{place}\t{rest}"[:400]


def verdict(stage, findings, rows):
    """(what is red, the other rules counted)"""
    mine = {rule: plant for of, rule, plant in rows if of == stage}
    planted = {(finding['rule'], where(finding)) for finding in findings}
    red = [f'{rule}: does not name the planted fault {PLANTS}{plant}, so it does not look' for rule, plant in mine.items() if (rule, PLANTS + plant) not in planted]
    real = [finding for finding in findings if not where(finding).startswith(PLANTS)]
    red += [said(finding) for finding in real if finding['rule'] in mine]
    others = collections.Counter(finding['rule'] for finding in real if finding['rule'] not in mine and finding.get('severity') != 'info')
    return red, others


def tell(stage, targets, units, blocking, red, others):
    counted = ', '.join(f'{rule} {count}' for rule, count in others.most_common()) or 'none'
    line = f'{stage}: {targets} targets and {units} files judged; {blocking} rules block, {len(red)} lines red; only counted: {counted}'
    print(line)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a') as file:
            file.write(f'- {line}\n')


def run(listing, out):
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(f'{out}/facts')
    out, built, rows = os.path.abspath(out), outputs(listing), blocks()
    libc, rigor = built.get(LIBC, ''), os.path.join(built.get(JUDGE, ''), 'rigor')
    for label, path in ((LIBC, libc), (JUDGE, rigor)):
        if not os.path.isfile(path):
            raise Red(f'the build left no {label}')
    facts, declared = gather(built, expected()), threads()
    for number, (label, one) in enumerate(facts.items()):
        path = f'{out}/facts/{number:05d}.json'
        if f'jui{label}_facts' in built:
            shutil.copyfile(built[f'jui{label}_facts'], path)
        else:
            with open(path, 'w') as file:
                file.write(json.dumps(one))
    with open(f'{out}/policy.toml', 'w') as file:
        file.write(policy(facts))
    with open(f'{out}/threads.json', 'w') as file:
        json.dump({'declared': declared}, file)
    inputs = {'facts': f'{out}/facts', 'policy': f'{out}/policy.toml', 'third_party': os.path.abspath('gate/third_party')}
    more = {'libc': libc, 'libc_android': None, 'ram_budget': None, 'scopes': None, 'threads': f'{out}/threads.json'}
    products = [one for one in facts.values() if one is not LIBRARY]
    whole = len(products), sum(len(one['units']) for one in products)
    everything = []
    for stage, roles in (('semantic-suppressions', inputs), ('symbols', inputs | more)):
        findings, seen = judge(rigor, stage, roles, out)
        red, others = verdict(stage, findings, rows)
        if seen != whole:
            red.append(f'{stage}: judged {seen[0]} targets and {seen[1]} files of {whole[0]} and {whole[1]}')
        tell(stage, *seen, sum(row[0] == stage for row in rows), red, others)
        everything += red
    return everything


def main(words):
    if words == ['--extra']:
        print('\n'.join((LIBC, JUDGE)))
        return 0
    if len(words) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        red = run(*words)
    except Red as error:
        red = [str(error)]
    for line in red:
        print(f'FAIL {line}')
    print(f'facts_rules: {len(red)} red' if red else 'facts_rules: no finding of a rule that blocks, and every one of them sees its plant')
    return 1 if red else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
