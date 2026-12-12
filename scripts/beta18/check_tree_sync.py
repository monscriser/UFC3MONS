#!/usr/bin/env python3
"""Refuses a build when a file the build compiles from build-tree/src differs from its copy in source/app/common.

build.py compiles most units from the staged tree build-tree/src and only some from source/app/common (the units it
names as app/common/<name>.cpp|h). A fix made only in source/app/common then never reaches the game: it happened with
ALCANCE (bcd6e14), the offline achievement texts (d6bab7c) and the Save Editor fighter name (0da5ce6).

A differing file is reported when the build-tree copy is reached from a unit compiled from build-tree/src, directly or
through #include "..." (a quoted include looks in the including file's folder first, so units built from source read
the source copies). Line endings are ignored. Set UFC_SKIP_TREE_SYNC=1 to build anyway.

usage: check_tree_sync.py <beta181-lab folder>
"""
import os, pathlib, re, sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else '.').resolve()
tree, source = root / 'build-tree/src', root / 'source/app/common'
build_py = (root / 'source/scripts/beta18/build.py').read_text(encoding='utf-8', errors='replace')
from_source = set(re.findall(r'app/common/(\w+\.(?:cpp|h))', build_py))
units = re.search(r'^REPO_UNITS\s*=.*?for u in \(([^)]*)\)', build_py, re.M)  # the units named only in a tuple
if not units:
    sys.exit('tree sync: REPO_UNITS not found in build.py; update check_tree_sync.py')
from_source |= {u + '.cpp' for u in re.findall(r'"(\w+)"', units.group(1))}


def text(path):
    return path.read_bytes().replace(b'\r\n', b'\n')


include = re.compile(rb'^\s*#\s*include\s+"([^"]+)"', re.M)
reached, stack = set(), [p.name for p in tree.glob('*.cpp') if p.name not in from_source]
while stack:
    name = stack.pop()
    if name in reached or not (tree / name).is_file():
        continue
    reached.add(name)
    stack += [m.decode() for m in include.findall(text(tree / name))]

stale = [name for name in sorted(reached)
         if (source / name).is_file() and text(source / name) != text(tree / name)]
if not stale:
    print(f'tree sync: ok ({len(reached)} build-tree files compiled, none differs from source/app/common)')
    sys.exit(0)
print('tree sync: these files are compiled from build-tree/src but differ from source/app/common:', file=sys.stderr)
for name in stale:
    print(f'  {name}', file=sys.stderr)
print('Copy the right version to both folders (see bcd6e14), or set UFC_SKIP_TREE_SYNC=1.', file=sys.stderr)
sys.exit(0 if os.environ.get('UFC_SKIP_TREE_SYNC') == '1' else 1)
