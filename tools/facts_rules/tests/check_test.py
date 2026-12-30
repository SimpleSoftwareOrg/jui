#!/usr/bin/env python3
"""tools/facts_rules/tests/check_test.py: what check.py calls green and red, with made up facts and stand-ins for Buck2 and the judge. That the
real judge names the real plants is what check.py itself asks for in every build for linux. Exit 0: every case holds."""
import json
import os
import subprocess
import sys
import tempfile
import unittest

PROGRAM = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'check.py')
PLANTS = '//tools/facts_rules/plants:'
JUDGE = 'jui//tools/facts_rules:judge'
STAGES = ('semantic-suppressions', 'symbols')
MODULES = ['//core:core', '//core:core_test'] + [PLANTS + name for name in ('faults', 'kit', 'reaches', 'thread_test', 'alone_test')]
SCRIPT = '#!/usr/bin/env python3\nimport json, os, sys\nplace = os.path.dirname(os.path.abspath(__file__))\n'
BUCK2 = SCRIPT + '''print(open(f"{place}/{sys.argv[1]}").read(), end="")\n'''
RIGOR = SCRIPT + '''
stage, result = sys.argv[2], sys.argv[sys.argv.index("--out") + 1]
given = json.load(open(sys.argv[sys.argv.index("--inputs") + 1]))["inputs"]
assert "[module.\\"//core:core\\"]\\nexports = []" in open(given["policy"]).read()
answer = json.load(open(f"{place}/../{stage}"))
if answer["text"] is not None:
    open(result, "w").write(answer["text"])
sys.exit(answer["code"])
'''


def rows():
    with open(os.path.join(os.path.dirname(PROGRAM), 'blocks.tsv')) as lines:
        return [line.split('\t') for line in lines if not line.startswith('#')]


def finding(rule, target, **more):
    return {'rule': rule, 'severity': 'error', 'target': target} | more


class Check(unittest.TestCase):
    def setUp(self):
        place = tempfile.TemporaryDirectory()
        self.addCleanup(place.cleanup)
        self.place = place.name
        self.listing = {}
        for label in MODULES:
            self.facts(label)
        self.write('libc', 'free\n', 'toolchains//:libc_symbols')
        os.mkdir(f'{self.place}/programs')
        self.program('programs/rigor', RIGOR)
        self.listing[JUDGE] = f'{self.place}/programs'
        self.program('buck2', BUCK2)
        self.write('cquery', ''.join(f'jui{label}_facts (toolchains//:linux_release#1)\n' for label in MODULES))
        self.write('uquery', json.dumps({'jui//core:core_test_results': {'test': 'jui//core:core_test', 'threads': False}}))
        self.answers = {stage: {'status': 'FAIL', 'metadata': {'targets': 11, 'units': 10},
                                'findings': [finding(rule, PLANTS + plant) for of, rule, plant, _ in rows() if of == stage]} for stage in STAGES}

    def write(self, name, text, target=None):
        with open(f'{self.place}/{name}', 'w') as file:
            file.write(text)
        if target:
            self.listing[target] = f'{self.place}/{name}'

    def program(self, name, text, target=None):
        self.write(name, text, target)
        os.chmod(f'{self.place}/{name}', 0o755)

    def facts(self, label):
        self.write(label.strip('/').replace('/', '_') + '.json', json.dumps({'label': label, 'kind': 'c_library', 'deps': [], 'units': [{}]}), f'jui{label}_facts')

    def answer(self, stage, text, code):
        self.write(stage, json.dumps({'text': text, 'code': code}))

    def ends(self, code, words):
        for stage, answer in self.answers.items():
            if not os.path.exists(f'{self.place}/{stage}'):
                self.answer(stage, json.dumps(answer), 1 if answer['status'] == 'FAIL' else 0)
        self.write('listing', ''.join(f'{target} {path}\n' for target, path in self.listing.items()))
        environment = {key: value for key, value in os.environ.items() if key != 'GITHUB_STEP_SUMMARY'} | {'BUCK2': f'{self.place}/buck2'}
        done = subprocess.run([sys.executable, '-I', PROGRAM, f'{self.place}/listing', f'{self.place}/out'], env=environment, capture_output=True, text=True)
        self.assertIn(words, done.stdout + done.stderr)
        self.assertEqual(done.returncode, code, done.stdout + done.stderr)

    def test_the_plants_alone_are_green(self):
        self.ends(0, 'every one of them sees its plant')

    def test_a_rule_that_blocks_is_red_and_named_with_its_place(self):
        self.answers['semantic-suppressions']['findings'].append(finding('goto', '//core:core', file='core/src/a.c', line=7))
        self.ends(1, 'FAIL goto\t//core:core\tcore/src/a.c:7')

    def test_another_rule_is_counted_and_not_red(self):
        self.answers['symbols']['findings'].append(finding('mutable-data', '//core:core', symbol='seen'))
        self.ends(0, 'only counted: mutable-data 1')

    def test_each_rule_that_misses_its_plant_is_red(self):
        for stage, rule, plant, _ in rows():
            with self.subTest(rule):
                self.setUp()
                self.answers[stage]['findings'] = [one for one in self.answers[stage]['findings'] if one['rule'] != rule]
                self.ends(1, f'{rule}: does not name the planted fault {PLANTS}{plant}')

    def test_no_answer_of_the_judge_is_red(self):
        for name, text, code in (('none', None, 1), ('empty', '', 0), ('cut short', '{"status": "PASS", "find', 0), ('without findings', '{"status": "PASS"}', 0),
                                 ('an internal error', json.dumps({'status': 'FAIL', 'findings': [], 'metadata': {'targets': 11, 'units': 10}}), 2),
                                 ('green that ended red', json.dumps({'status': 'PASS', 'findings': [], 'metadata': {'targets': 11, 'units': 10}}), 1)):
            for stage in STAGES:
                with self.subTest(name, stage=stage):
                    self.setUp()
                    self.answer(stage, text, code)
                    self.ends(1, f'FAIL {stage}: ')

    def test_an_answer_about_fewer_files_is_red(self):
        self.answers['symbols']['metadata']['units'] = 9
        self.ends(1, 'symbols: judged 11 targets and 9 files of 11 and 10')

    def test_a_module_without_facts_is_red(self):
        del self.listing['jui//core:core_facts']
        self.ends(1, 'the build left no facts of 1 of 7 modules: //core:core')

    def test_no_module_at_all_is_red(self):
        self.write('cquery', '')
        self.ends(1, 'the build left no facts of 0 of 0 modules')

    def test_empty_or_foreign_facts_are_red(self):
        for text in ('', '{}', '[]', json.dumps({'label': '//core:other', 'units': []})):
            with self.subTest(text):
                self.setUp()
                self.write('core:core.json', text, 'jui//core:core_facts')
                self.ends(1, 'FAIL //core:core: ')

    def test_what_the_judge_needs_beside_the_facts_is_red_when_missing(self):
        for target in ('toolchains//:libc_symbols', JUDGE):
            with self.subTest(target):
                self.setUp()
                del self.listing[target]
                self.ends(1, f'the build left no {target}')

    def test_a_folder_of_programs_without_the_judge_is_red(self):
        os.remove(f'{self.place}/programs/rigor')
        self.ends(1, f'the build left no {JUDGE}')

    def test_a_query_that_fails_is_red(self):
        self.program('buck2', '#!/bin/sh\necho broken >&2\nexit 3\n')
        self.ends(1, 'broken')


if __name__ == '__main__':
    unittest.main()
