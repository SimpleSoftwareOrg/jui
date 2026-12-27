#!/usr/bin/env python3
"""tools/guard/tests/names_every_check_test.py: names_every_check.py on small trees. Exit 0: every case holds."""
import os
import subprocess
import sys
import tempfile
import unittest

PROGRAM = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'names_every_check.py')
TREE = {
    '.github/workflows/ci.yml': 'run: |\n  tools/check.sh "$RUNNER_TEMP/out"\n',
    '.github/factory/check.sh': '"$root/tools/play/run.mjs"\n',
    'tools/check.sh': 'python3 tools/count.py limits.tsv\n',
    'tools/count.py': '',
    'tools/limits.tsv': 'a\t1\n',
    'tools/play/run.mjs': "import { play } from './play.mjs';\n",
    'tools/play/play.mjs': '',
    'tools/unused.sh': '',
    'docs/words.md': '',
}
ROWS = '.github\tsealed\ntools/check.sh\tsealed\ntools/count.py\tsealed\ntools/limits.tsv\tlines_open\ntools/play\tsealed\n'


class NamesEveryCheck(unittest.TestCase):
    def said(self, rows=ROWS, **more):
        files = {**TREE, 'tools/guard/files.tsv': '# a list\n' + rows, **more.get('files', {})}
        with tempfile.TemporaryDirectory() as root:
            subprocess.run(['git', 'init', '-q', root], check=True)
            for name, text in files.items():
                os.makedirs(os.path.dirname(os.path.join(root, name)), exist_ok=True)
                with open(os.path.join(root, name), 'w', encoding='utf8') as file:
                    file.write(text)
            done = subprocess.run([sys.executable, '-I', PROGRAM, root], capture_output=True, text=True, check=False)
        self.assertEqual(done.stderr, '')
        lines = done.stdout.splitlines()[:-1]
        self.assertEqual(done.returncode, 1 if lines else 0)
        return [line.split(':')[0] for line in lines]

    def without(self, name):
        return ''.join(line + '\n' for line in ROWS.splitlines() if not line.startswith(name + '\t'))

    def test_a_list_with_every_file(self):
        self.assertEqual(self.said(), [])

    def test_each_row_is_needed(self):
        self.assertEqual(self.said(self.without('.github')), ['.github/factory/check.sh'])
        self.assertEqual(self.said(self.without('tools/check.sh')), ['tools/check.sh'])
        self.assertEqual(self.said(self.without('tools/count.py')), ['tools/count.py'])
        self.assertEqual(self.said(self.without('tools/limits.tsv')), ['tools/limits.tsv'])
        self.assertEqual(self.said(self.without('tools/play')), ['tools/play/play.mjs', 'tools/play/run.mjs'])

    def test_a_new_call(self):
        self.assertEqual(self.said(files={'tools/check.sh': 'python3 tools/count.py\ntools/unused.sh\n'}), ['tools/unused.sh'])
        self.assertEqual(self.said(files={'.github/ci/new.sh': 'exec "$(dirname "$0")/../../tools/unused.sh"\n'}), ['tools/unused.sh'])

    def test_a_variable_stands_for_anything(self):
        files = {'tools/check.sh': 'for part in one two; do "$root/tools/parts/$part.sh"; done\n', 'tools/parts/one.sh': '', 'tools/parts/two.sh': ''}
        self.assertEqual(self.said(files=files), ['tools/parts/one.sh', 'tools/parts/two.sh'])

    def test_a_program_that_is_built(self):
        files = {'tools/check.sh': 'buck2 build //tools/player:player\n', 'tools/player/BUCK': '', 'tools/player/src/main.c': '', 'tools/player/tests/main_test.c': ''}
        self.assertEqual(self.said(files=files), ['tools/player/BUCK', 'tools/player/src/main.c'])

    def test_a_row_that_lets_a_program_grow_looser_is_none(self):
        self.assertEqual(self.said(ROWS.replace('tools/count.py\tsealed', 'tools/count.py\tlines_open')), ['tools/count.py'])
        self.assertEqual(self.said(ROWS.replace('tools/count.py\tsealed', 'tools/count.py\tjudge')), [])
        self.assertEqual(self.said(ROWS.replace('tools/count.py\tsealed', 'tools/count.py\tlines_shut')), [])

    def test_a_test_is_for_the_reader_and_what_it_calls_is_not(self):
        files = {'tools/check.sh': 'python3 tools/count_test.py\n', 'tools/count_test.py': 'tools/unused.sh\n'}
        self.assertEqual(self.said(files=files), ['tools/unused.sh'])
        files = {'.github/factory/check.sh': 'tools/whole_test.sh\n', 'tools/whole_test.sh': ''}
        self.assertEqual(self.said(files=files), ['tools/whole_test.sh'])

    def test_a_name_that_begins_alike_is_no_folder(self):
        self.assertEqual(self.said(ROWS.replace('tools/play\t', 'tools/pla\t')), ['tools/play/play.mjs', 'tools/play/run.mjs'])

    def test_the_product_needs_no_row(self):
        files = {'tools/check.sh': 'node platform/web/js/main.js scenarios/basic/list.tsv\n', 'platform/web/js/main.js': '', 'scenarios/basic/list.tsv': ''}
        self.assertEqual(self.said(files=files), [])


if __name__ == '__main__':
    unittest.main()
