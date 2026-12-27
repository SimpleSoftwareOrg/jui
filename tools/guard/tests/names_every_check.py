#!/usr/bin/env python3
"""tools/guard/tests/names_every_check.py [ROOT]: every file of the tree that a check calls or reads has its place.

It begins with .github (all jobs, and check.sh of .github/factory) and follows each path that a job, a script or a program built for
the checks writes down. A variable in a path stands for anything. Each file it finds is one of three:
- it decides about a change of somebody else: a row in tools/guard/files.tsv, `sealed`, `judge` or `lines_shut` for a program;
- it is judged and does not judge: JUDGED, with its reason;
- the reader of a change looks at it, as at every C test: READ, with its reason.
A new file outside those places is red until it gets one. Exit 0: every file has its place; 1: a line for each that has none.
"""
import fnmatch
import os
import re
import subprocess
import sys

JUDGED = {  # a folder or a file: what it is
    'platform/web/js/': 'the web driver, which the tests of platform/web/tests judge',
    'platform/web/*.js': 'pages of the web driver',
    'platform/web/protocol/transport.js': 'the web driver',
    'demo/': 'the demo agent, whose pages the checks open',
    'prototypes/': 'trials apart from the product, no check of a pull request',
    'tools/tokens/tests/': 'parts of the tests of the theme compiler',
    'tools/tokens/*.awk': 'the theme compiler, judged by tools/tokens/tests',
    'tools/tokens/*.jq': 'the theme compiler, judged by tools/tokens/tests',
    'tools/tokens/*.sh': 'the theme compiler, judged by tools/tokens/tests',
    'tools/tokens/reference/': 'values of other libraries, written into the themes',
    'tools/fonts/chunks/': 'tables of the fonts, held to the font files by tools/fonts/cut.sh --check',
    'tools/fonts/marks.tsv': 'a table of the fonts',
    'tools/catalog/basic_extensions.json': 'a part of the basic catalog',
    'catalogs/*/catalog.json': 'the catalogs',
    'core/sdk/sdk.tsv': 'the table of the SDK, judged by tools/sdk/check.sh',
    'records/records.tsv': 'the table of the records, judged by tools/records/tests',
    'theme/': 'the themes',
    'scenarios/': 'the scenarios and their pictures: a ticket changes them, and its reader looks at them',
    'platform/linux/vulkan/sc/': 'the pipelines of the safety critical trial',
    'tools/guard/files.tsv': 'the list covers itself',
    'platform/linux/*.script': 'steps of a demonstration',
}
READ = {
    '*_test.*': 'one test, as the C tests: a ticket changes tests, and its reader looks at them',
    '*_unit.*': 'one test',
    'tools/scenario/explore/': 'searches for faults that nobody has listed; they grow with every kind of fault',
    'tools/scenario/gestures.tsv': 'what the searches expect; it grows with every component',
    'catalogs/hover.tsv': 'what the searches expect; it grows with every component',
    'catalogs/motion.tsv': 'what the searches expect; it grows with every component',
    'platform/web/tests/': 'the tests of the web driver and what they share; the list of them, run.sh, has a row',
    'platform/linux/atspi/tests/': 'tests of the accessibility tree; smoke.sh, which calls them, has a row',
    'platform/linux/disconnect.sh': 'a test that smoke.sh calls',
    'platform/linux/skeleton.sh': 'a test that smoke.sh calls',
    'platform/android/tests/': 'tests of the nightly run',
    'platform/android/serve.mjs': 'the server of those tests',
    'tools/stub/': 'a server for tests',
    'site/*.js': 'the public site',
    'site/build.sh': 'builds the public site',
    'site/test.mjs': 'the test of the public site; site/test.sh, which calls it, has a row',
    'platform/linux/build.sh': 'builds the Linux driver; build_globs_check.py holds it to the BUCK files',
    'platform/linux/wayland/tools/': 'writes a table of the Linux driver',
    'tools/catalog/': 'writes the protocol tables of the catalogs, which its test compares',
    'tools/fonts/*.py': 'writes the fonts, which cut.sh --check compares',
    'tools/fonts/probe/': 'a program that shows the fonts to their check',
    'tools/records/': 'writes the header of the records, which its test compares',
    'tools/sdk/gen.sh': 'writes the header of the SDK, which check.sh compares',
}
FIRST = '.github/factory/check.sh'  # what it calls by itself needs a row, whatever its name
PROGRAM = re.compile(r'\.(sh|mjs|js|py|awk|jq|bzl)$')
TABLE = re.compile(r'\.(tsv|txt|json|toml|yaml|version|buckconfig)$')
CODE = re.compile(r'\.[ch]$')
BESIDE = re.compile(r'_(test|fuzz)\.c$')
PATH = re.compile(r'[A-Za-z0-9_.@${}*/-]+')
TARGET = re.compile(r'(?<![\w:/])(?:jui)?//((?:tools|conformance)(?:/[a-z0-9_]+)*):[a-z0-9_]+')


def read(root, name):
    try:
        with open(os.path.join(root, name), encoding='utf8') as file:
            return file.read()
    except (OSError, UnicodeDecodeError):
        return ''


class Tree:
    def __init__(self, root):
        said = subprocess.run(['git', '-C', root, 'ls-files', '-z', '--cached', '--others', '--exclude-standard'], capture_output=True, check=True)
        self.root = root
        self.files = {name for name in said.stdout.decode().split('\0') if name and os.path.isfile(os.path.join(root, name))}
        self.text = {}

    def is_program(self, name):
        if PROGRAM.search(name):
            return True
        return '.' not in os.path.basename(name) and read(self.root, name).startswith('#!')

    def matching(self, path):
        path = os.path.normpath(path)
        if '*' not in path:
            return {path} & self.files
        if not re.search(r'[A-Za-z0-9_]{2,}/', path) or not re.search(r'\.[a-z]+$', path):
            return set()
        depth = path.count('/')
        return {name for name in self.files if name.count('/') == depth and fnmatch.fnmatchcase(name, path)}

    def named_in(self, name):
        text = read(self.root, name)
        found = set()
        for word in PATH.findall(re.sub(r'\$\([^()]*\)', '$x', text)):
            word = re.sub(r'\$\{[^}]*\}|\$\w+', '*', word).strip('.') if '$' in word else word.rstrip('.')
            if '.' not in word and '/' not in word:
                continue
            tail = re.sub(r'^\*+/', '', word)
            found |= self.matching(tail) | self.matching(os.path.join(os.path.dirname(name), tail))
        for folder in TARGET.findall(text):
            found |= {file for file in self.files if file.startswith(folder + '/') and (CODE.search(file) or file.endswith('/BUCK')) and not BESIDE.search(file)}
        return found


def rows_of(text):
    rows = [line.split('\t')[:2] for line in text.split('\n') if line and not line.startswith('#')]
    return [(row[0], row[1].split(' ')[0]) for row in rows if len(row) == 2]


def within(name, places):
    return any(name.startswith(place) if place.endswith('/') else fnmatch.fnmatchcase(name, place) for place in places)


def missing(root):
    tree = Tree(root)
    rows = rows_of(read(root, 'tools/guard/files.tsv'))
    seen = {}
    first = tree.named_in(FIRST)
    waiting = [(name, 'a job') for name in sorted(tree.files) if name.startswith('.github/')]
    while waiting:
        name, caller = waiting.pop()
        if name in seen:
            continue
        seen[name] = caller
        if name.startswith('.github/') or tree.is_program(name):
            waiting += [(other, name) for other in sorted(tree.named_in(name)) if other not in seen]
    for name, caller in sorted(seen.items()):
        program = tree.is_program(name)
        built = name.startswith(('tools/', 'conformance/')) and (CODE.search(name) or name.endswith('/BUCK'))
        if within(name, JUDGED) or not (program or built or TABLE.search(name)):
            continue
        kinds = {kind for place, kind in rows if name == place or name.startswith(place + '/')}
        if program or built:
            kinds &= {'sealed', 'judge', 'lines_shut'}
        if not kinds and (name in first or not within(name, READ)):
            yield f'{name}: no row, called by {caller}'


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..')
    found = list(missing(root))
    for line in found:
        print(line)
    print(f'names_every_check: {len(found)} files without a place' if found else 'names_every_check: every file a check calls has its place')
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
