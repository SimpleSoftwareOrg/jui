#!/usr/bin/env python3
"""tools/guard/tests/names_every_check.py [ROOT]: every file of the tree that a check calls or loads has its place.

It begins with .github (the jobs, and check.sh of .github/factory) and follows what these files write down:
- a path from the root or from the file itself; a variable in it stands for anything;
- a name alone, as in `"$here/x.sh"` or `join(folder, 'x.mjs')`: every file of that name;
- `import` and `from` in JavaScript and Python, `source` in the shell;
- `//folder:target` in scripts and BUCK files: the BUCK file and the C files of that folder, when it is not the product;
- a link: what it points to.
A line that is a comment calls nothing. It does not see a path that a program puts together from parts, nor what a package of another project calls.
Every file it finds has one of three places, or the test is red:
- a row in tools/guard/files.tsv, because it decides about a change of somebody else;
- JUDGED: it is judged and does not judge, with the reason;
- READ: the reader of a change looks at it, with the reason. This does not count for what a program with a sealed row loads.
A test (`*_test.*`) that a job names by itself needs a row too. The rows are held to the form that tools/guard reads, and no file of the
tree may have a name that Buck2 reads beside BUCK and .buckconfig. Exit 0: all of it holds; 1: a line for each fault.
"""
import fnmatch
import os
import re
import subprocess
import sys

PRODUCT = (  # judged and not judging, but for what lies in a tests folder, a script, or a C program with a main of its own
    'core/', 'packages/', 'catalogs/', 'records/', 'render/', 'text/', 'icons/', 'protocol/', 'platform/', 'theme/', 'demo/', 'site/')
JUDGED = {  # a folder or a file: what it is
    '*.md': 'words',
    'LICENSE': 'words',
    '.gitignore': 'names of files that git leaves out',
    'prototypes/': 'trials apart from the product; no check of a pull request',
    'spikes/': 'trials apart from the product; no check of a pull request',
    'scenarios/': 'the scenarios and their pictures: a ticket changes them, and its reader looks at them',
    'tools/fonts/chunks/': 'tables of the fonts, held to the font files by cut.sh --check',
    'tools/fonts/marks.tsv': 'a table of the fonts',
    'catalogs/sdk_short.tsv': 'made by tools/sdk/short.sh and held to it byte by byte by tools/sdk/check.sh, which both have a row',
    'tools/catalog/basic_extensions.json': 'a part of the basic catalog',
    'tools/catalog/basic_functions.json': 'a part of the basic catalog',
    'tools/tokens/*.awk': 'the theme compiler; tools/tokens/tests and reference, which have rows, hold it to limits and values',
    'tools/tokens/*.sh': 'the theme compiler',
    'tools/tokens/flatten.jq': 'the theme compiler',
    'platform/linux/vulkan/tools/': 'makes a header of the product',
    'platform/linux/wayland/tools/': 'makes a header of the product',
    'site/build.sh': 'builds the public site; site/test.sh, which has a row, looks at it',
    'tools/agent_index/': 'makes the index for agents',
}
READ = {
    '*_test.*': 'one test: a ticket changes tests, and its reader looks at them',
    '*_fuzz.c': 'one test',
    'tools/scenario/tests/*.jsonl': 'cases of the self test; the rules that they try have rows',
    'tools/scenario/tests/*.bin': 'cases of the self test',
    'tools/scenario/explore/': 'searches for faults that nobody has listed; they grow with every kind of fault',
    'platform/web/tests/': 'the tests of the web driver',
    'platform/android/tests/': 'the nightly run on a device; no check of a pull request',
}
JOBS = '.github/'
LIST = 'tools/guard/files.tsv'
SELF = 'tools/guard/tests/names_every_check'
KINDS = {'lines_open', 'lines_shut', 'numbers_max', 'numbers_min', 'judge', 'sealed'}
ROWS_MAX = 256
ROW = re.compile(r'(?P<place>[!-~]+)\t(?P<kind>[a-z_]+)')
BUILD = re.compile(r'(^|/)(BUCK\.[^/]*|BUCK_TREE(\.[^/]*)?|TARGETS(\.[^/]*)?|PACKAGE(\.[^/]*)?|\.buck[^/]*)(/|$)')
BUILD_KNOWN = {'.buckconfig', '.buckroot'}  # in the root
PROGRAM = re.compile(r'\.(sh|mjs|js|py|awk|jq|bzl)$')
CODE = re.compile(r'\.[ch]$')
BESIDE = re.compile(r'_(test|fuzz)\.c$')
COMMENT = re.compile(r'^\s*#(?!!).*$', re.M)
COMMENT_OF_C = re.compile(r'^\s*(//|\*|/\*).*$', re.M)
OF_C = re.compile(r'\.(c|h|m?js)$')
PATH = re.compile(r'[A-Za-z0-9_.@${}*/-]+')
TARGET = re.compile(r'(?<![\w:/])(?:jui)?//([a-z0-9_/]+):[A-Za-z0-9_.]+')
LOADS_JS = re.compile(r'''(?:\bfrom|\bimport)\s*\(?\s*['"](\.[^'"]+)['"]''')
LOADS_PYTHON = re.compile(r'^\s*(?:from|import)\s+([a-z_0-9]+)', re.M)
LOADS_SHELL = re.compile(r'^\s*(?:source|\.)\s+"?([^\s";]+)', re.M)


def read(root, name):
    try:
        with open(os.path.join(root, name), encoding='utf8') as file:
            return file.read()
    except (OSError, UnicodeDecodeError):
        return ''


SCRIPT = re.compile(r'\.(sh|py|awk|jq)$')
MAIN = re.compile(r'^(?:int|EXPORT int) main\(', re.M)


def within(name, places):
    return any(name.startswith(place) if place.endswith('/') else fnmatch.fnmatchcase(name, place) for place in places)


class Tree:
    def __init__(self, root):
        said = subprocess.run(['git', '-C', root, 'ls-files', '-z', '--cached', '--others', '--exclude-standard'], capture_output=True, check=True)
        self.root = root
        self.all = [name for name in said.stdout.decode(errors='surrogateescape').split('\0') if name]
        self.files = {name for name in self.all if os.path.isfile(os.path.join(root, name))}
        self.by_name, self.by_depth = {}, {}
        for name in self.files:
            self.by_name.setdefault(os.path.basename(name), set()).add(name)
            self.by_depth.setdefault(name.count('/'), []).append(name)

    def text(self, name):
        return (COMMENT_OF_C if OF_C.search(name) else COMMENT).sub('', read(self.root, name))

    def is_judged(self, name):
        if not name.startswith(PRODUCT):
            return within(name, JUDGED)
        if '/tests/' in name or SCRIPT.search(name) or within(name, JUDGED):
            return within(name, JUDGED)
        return not (name.endswith('.c') and MAIN.search(read(self.root, name)))

    def is_program(self, name):
        if PROGRAM.search(name) or name.startswith(JOBS):
            return True
        return '.' not in os.path.basename(name) and read(self.root, name).startswith('#!')

    def matching(self, path):
        path = os.path.normpath(path)
        if '*' not in path:
            return {path} & self.files
        if not re.search(r'[A-Za-z0-9_]{2,}/', path) or not re.search(r'\.[a-z]+$', path):
            return set()
        pattern = re.compile(re.escape(path).replace(r'\*', '[^/]*'))
        return {name for name in self.by_depth.get(path.count('/'), ()) if pattern.fullmatch(name)}

    def word(self, word, folder):
        word = re.sub(r'\$\{[^}]*\}|\$\w+', '*', word).strip('.') if '$' in word else word.rstrip('.')
        tail = re.sub(r'^\*+/', '', word)
        found = self.matching(tail) | self.matching(os.path.join(folder, tail))
        while tail != word and os.path.dirname(folder):
            folder = os.path.dirname(folder)
            found |= self.matching(os.path.join(folder, tail))
        base = os.path.basename(tail)
        if not found and PROGRAM.search(base) and '*' not in base:
            found = {name for name in self.by_name.get(base, ()) if not self.is_judged(name)}
        return found

    def package(self, folder):
        own = {name for name in self.files if name.startswith(folder + '/') and (CODE.search(name) or os.path.basename(name) == 'BUCK')}
        return {name for name in own if not BESIDE.search(name)}

    def names(self, name):
        text = self.text(name)
        found = set()
        for word in set(PATH.findall(re.sub(r'\$\([^()]*\)', '$x', text))):
            if '.' in word or '/' in word:
                found |= self.word(word, os.path.dirname(name))
        for folder in set(TARGET.findall(text)):
            found |= self.package(folder) if not (folder + '/').startswith(PRODUCT) else set()
        full = os.path.join(self.root, name)
        if os.path.islink(full):
            found |= self.matching(os.path.join(os.path.dirname(name), os.readlink(full)))
        return found - {name}

    def loads(self, name):
        text, folder = self.text(name), os.path.dirname(name)
        found = set()
        if re.search(r'\.m?js$', name):
            found = {os.path.normpath(os.path.join(folder, path)) for path in LOADS_JS.findall(text)}
        elif name.endswith('.py'):
            found = {os.path.join(folder, module + '.py') for module in LOADS_PYTHON.findall(text)}
        elif name.endswith('.sh') or '.' not in os.path.basename(name):
            found = set().union(*(self.word(path, folder) for path in LOADS_SHELL.findall(text)))
        return (found & self.files) - {name}


def rows_of(tree, faults):
    rows = []
    with open(os.path.join(tree.root, LIST), 'rb') as file:
        text = file.read().decode('latin-1')
    lines = text.split('\n')
    if lines.pop() != '':
        faults.append(f'{LIST}: the last line has no end')
    if sum(1 for line in lines if line and not line.startswith('#')) > ROWS_MAX:
        faults.append(f'{LIST}: more than {ROWS_MAX} rows, tools/guard reads no more')
    for number, line in enumerate(lines, 1):
        if not line or line.startswith('#'):
            continue
        row = ROW.fullmatch(line)
        if row is None or row['kind'] not in KINDS:
            faults.append(f'{LIST}:{number}: tools/guard cannot read this line, and then every change asks the owner. '
                          f'PLACE, a tab, and one of: {", ".join(sorted(KINDS))}')
        elif not any(name == row['place'] or name.startswith(row['place'] + '/') for name in tree.all):
            faults.append(f'{LIST}:{number}: {row["place"]} is not in the tree')
        else:
            rows.append((row['place'], row['kind']))
    return rows


def walk(tree):
    calls, waiting = {}, [(name, 'the jobs') for name in sorted(tree.files) if name.startswith(JOBS)]
    while waiting:
        name, caller = waiting.pop()
        if name in calls:
            continue
        calls[name] = caller
        if not name.startswith(SELF) and tree.is_program(name) or os.path.basename(name) == 'BUCK' and not tree.is_judged(name):
            waiting += [(other, name) for other in sorted(tree.names(name) | tree.loads(name)) if other not in calls]
    return calls


def faults_of(root):
    tree, faults = Tree(root), []
    for name in tree.all:
        if BUILD.search(name) and name not in BUILD_KNOWN:
            faults.append(f'{name}: Buck2 reads a file of this name by itself; give it another name')
    rows = rows_of(tree, faults)
    kinds = {}

    def kinds_of(name):
        if name not in kinds:
            kinds[name] = {kind for place, kind in rows if name == place or name.startswith(place + '/')}
        return kinds[name]
    calls = walk(tree)
    named = {name for job in tree.files if job.startswith(JOBS) for name in tree.names(job)}
    loaded = {}
    waiting = [name for name in calls if tree.is_program(name) and kinds_of(name) & {'sealed', 'judge'}]
    while waiting:
        name = waiting.pop()
        for other in tree.loads(name):
            if other not in loaded:
                loaded[other] = name
                waiting.append(other)
    for name, caller in sorted(calls.items()):
        own = kinds_of(name)
        if own & {'sealed', 'judge'} or name in (LIST, 'gate'):
            continue
        if name in loaded and tree.is_program(name) and not tree.is_judged(name):
            faults.append(f'{name}: no sealed row, and {loaded[name]}, which has one, loads it')
        elif own and (not tree.is_program(name) or 'lines_shut' in own):
            continue
        elif name in named and fnmatch.fnmatchcase(name, '*_test.*'):
            faults.append(f'{name}: no row, and a job calls it by itself')
        elif not tree.is_judged(name) and not within(name, READ):
            faults.append(f'{name}: no place; {caller} names it')
    return faults


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../..')
    faults = faults_of(root)
    for fault in faults:
        print(fault.encode('utf8', 'backslashreplace').decode())
    if faults:
        print(f'names_every_check: {len(faults)} faults. A file that judges the changes of others needs its own line in {LIST}: its path, a tab, sealed.')
        print('An agent does not write that line, does not rename the file for this test and does not change the tables above: it names the line in its result')
        print('(open_questions), and the change waits for a second reader or the owner. brief.md says the same.')
        return 1
    print('names_every_check: every file that a check calls has its place')
    return 0


if __name__ == '__main__':
    sys.exit(main())
