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
                if text.startswith('-> '):
                    os.symlink(text[3:], os.path.join(root, name))
                    continue
                with open(os.path.join(root, name), 'w', encoding='utf8') as file:
                    file.write(text)
            done = subprocess.run([sys.executable, '-I', PROGRAM, root], capture_output=True, text=True, check=False)
        self.assertEqual(done.stderr, '')
        lines = done.stdout.splitlines()[:-3 if done.returncode else -1]
        self.assertEqual(done.returncode, 1 if lines else 0)
        return [line.split(':')[0] for line in lines]

    def without(self, name):
        return ''.join(line + '\n' for line in ROWS.splitlines() if not line.startswith(name + '\t'))

    def test_a_list_with_every_file(self):
        self.assertEqual(self.said(), [])

    def test_each_row_is_needed(self):
        self.assertEqual(self.said(self.without('.github')), ['.github/factory/check.sh', '.github/workflows/ci.yml'])
        self.assertEqual(self.said(self.without('tools/check.sh')), ['tools/check.sh'])
        self.assertEqual(self.said(self.without('tools/count.py')), ['tools/count.py'])
        self.assertEqual(self.said(self.without('tools/limits.tsv')), ['tools/limits.tsv'])
        self.assertEqual(self.said(self.without('tools/play')), ['tools/play/play.mjs', 'tools/play/run.mjs'])

    def test_a_new_call(self):
        self.assertEqual(self.said(files={'tools/check.sh': 'python3 tools/count.py\ntools/unused.sh\n'}), ['tools/unused.sh'])
        self.assertEqual(self.said(files={'.github/ci/new.sh': 'exec "$(dirname "$0")/../../tools/unused.sh"\n'}), ['tools/unused.sh'])

    def test_a_comment_calls_nothing(self):
        self.assertEqual(self.said(files={'tools/check.sh': '# tools/unused.sh does more\npython3 tools/count.py limits.tsv\n'}), [])
        self.assertEqual(self.said(files={'tools/play/run.mjs': "import './play.mjs';\n// tools/unused.sh\n * tools/unused.sh\n"}), [])

    def test_a_line_of_the_shell_that_looks_like_a_comment(self):
        for line in ('case x in\n  *) tools/unused.sh ;;\nesac\n', 'run \\\n  // tools/unused.sh\n'):
            self.assertEqual(self.said(files={'tools/check.sh': 'python3 tools/count.py\n' + line}), ['tools/unused.sh'])

    def test_a_link_is_what_it_points_to(self):
        self.assertEqual(self.said(files={'tools/check.sh': 'tools/play/link.sh\npython3 tools/count.py\n',
                                          'tools/play/link.sh': '-> ../unused.sh'}), ['tools/unused.sh'])

    def test_what_a_sealed_program_loads_is_sealed(self):
        files = {'tools/play/run.mjs': "import { look } from '../scenario/explore/look.mjs';\n", 'tools/scenario/explore/look.mjs': "import './far.mjs';\n",
                 'tools/scenario/explore/far.mjs': ''}
        self.assertEqual(self.said(files=files), ['tools/scenario/explore/far.mjs', 'tools/scenario/explore/look.mjs'])
        files['tools/play/run.mjs'] = "run('node', ['tools/scenario/explore/look.mjs']);\n"
        self.assertEqual(self.said(files=files), [])
        files = {'tools/count.py': 'import sums\n', 'tools/sums.py': '',
                 'tools/check.sh': 'python3 tools/count.py\nsource tools/unused.sh\n'}
        self.assertEqual(self.said(files=files), ['tools/sums.py', 'tools/unused.sh'])
        files = {'tools/check.sh': 'python3 tools/count.py\n. "$here/scenario/explore/words.sh"\n', 'tools/scenario/explore/words.sh': ''}
        self.assertEqual(self.said(files=files), ['tools/scenario/explore/words.sh'])

    def test_a_list_that_the_guard_cannot_read(self):
        for line in ('tools/unused.sh\tseald', 'tools/unused.sh sealed', 'tools/unused.sh\tsealed because', 'tools/unused.sh',
                     'tools/gone.sh\tsealed', 'tools/unus\tsealed', 'tools/unused.sh\tsealed numbers=1', 'tools/unused.sh\tjudge words=1',
                     'tools/unused.sh\tnumbers_max except=a', 'tools/unused.sh\tlines_open numbers=x', 'tools/unused.sh\ttoml_lists a=b',
                     'tools/unused.sh\tsealed ', 'tools/unused.sh\tsealed\r', '\r', ' ', 'tools/unused.sh\t\tsealed', 'tools//unused.sh\tsealed'):
            self.assertEqual(self.said(ROWS + line + '\n'), ['tools/guard/files.tsv'], line)
        self.assertEqual(self.said(ROWS + 'tools/unused.sh\tnumbers_max\n'), [])
        self.assertEqual(self.said(ROWS + 'tools/unused.sh\tsealed'), ['tools/guard/files.tsv'])
        more = 256 - sum(1 for line in ROWS.splitlines() if not line.startswith('#'))
        self.assertEqual(self.said(ROWS + 'tools/unused.sh\tsealed\n' * more), [])
        self.assertEqual(self.said(ROWS + 'tools/unused.sh\tsealed\n' * (more + 1)), ['tools/guard/files.tsv'])

    def test_a_file_that_buck2_would_read(self):
        for name in ('tools/play/BUCK.v2', 'tools/TARGETS', 'core/PACKAGE', 'docs/BUCK_TREE', '.buckconfig.local', '.buckconfig.d/more',
                     'tools/.buckconfig', 'docs/BUCK.d/words'):
            self.assertEqual(self.said(files={name: ''}), [name], name)
        self.assertEqual(self.said(files={'.buckconfig': '', '.buckroot': '', 'tools/play/BUCK': '', 'docs/MYBUCK.md': ''}), [])

    def test_a_variable_stands_for_anything(self):
        files = {'tools/check.sh': 'for part in one two; do "$root/tools/parts/$part.sh"; done\n', 'tools/parts/one.sh': '', 'tools/parts/two.sh': ''}
        self.assertEqual(self.said(files=files), ['tools/parts/one.sh', 'tools/parts/two.sh'])
        files = {'tools/play/tests/deep/run.sh': 'cat "$tools/reference/values-$1.tsv"\n', 'tools/play/reference/values-a.tsv': ''}
        rows = ROWS.replace('tools/play\t', 'tools/play/tests\t').replace('.github\t', 'tools/play/play.mjs\tsealed\ntools/play/run.mjs\tsealed\n.github\t')
        files['tools/check.sh'] = 'python3 tools/count.py\ntools/play/tests/deep/run.sh a\n'
        self.assertEqual(self.said(rows, files=files), ['tools/play/reference/values-a.tsv'])

    def test_a_program_that_is_built(self):
        files = {'tools/check.sh': 'buck2 build //tools/player:player\n', 'tools/player/BUCK': '', 'tools/player/src/main.c': '', 'tools/player/tests/main_test.c': ''}
        self.assertEqual(self.said(files=files), ['tools/player/BUCK', 'tools/player/src/main.c'])

    def test_a_build_file_names_others(self):
        files = {'tools/check.sh': 'buck2 build //tools/play:play\n', 'tools/play/BUCK': 'deps = ["//tools/looks:looks", "//core:core"]\n', 'tools/looks/BUCK': '',
                 'tools/looks/limit.h': '', 'core/BUCK': '', 'core/src/core.c': ''}
        self.assertEqual(self.said(files=files), ['tools/looks/BUCK', 'tools/looks/limit.h'])

    def test_a_judge_among_the_product(self):
        files = {'tools/check.sh': 'cc platform/linux/src/host.c platform/linux/tests/golden.c platform/linux/play.c platform/linux/build.sh\n',
                 'platform/linux/src/host.c': 'int host(void) {}\n', 'platform/linux/tests/golden.c': '', 'platform/linux/play.c': 'int main(void) {}\n',
                 'platform/linux/build.sh': ''}
        self.assertEqual(self.said(files=files), ['platform/linux/build.sh', 'platform/linux/play.c', 'platform/linux/tests/golden.c'])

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
        self.assertEqual(self.said(self.without('tools/play') + 'tools/pla\tsealed\n', files={'tools/pla/file': ''}), ['tools/play/play.mjs', 'tools/play/run.mjs'])

    def test_the_product_needs_no_row(self):
        files = {'tools/check.sh': 'node platform/web/js/main.js scenarios/basic/list.tsv\n', 'platform/web/js/main.js': '', 'scenarios/basic/list.tsv': ''}
        self.assertEqual(self.said(files=files), [])


if __name__ == '__main__':
    unittest.main()
