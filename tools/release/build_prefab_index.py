#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Write index.json for the community prefabs repository (Haumea-Team/prefabs).

The editor's Prefabs tab (Get community prefabs) reads index.json and fetches
each file it lists. Run this in a checkout of that repository after merging a
reviewed prefab:

    python3 build_prefab_index.py path/to/prefabs [--author "file.haumea=name" ...]

Every .haumea file under the folder is listed with its SHA-256, so the editor
keeps the copy it already has when nothing changed. Authors already in the old
index stay; --author sets or changes one. A file that isn't a Haumea prefab, or
whose path the editor would refuse, stops the run.
"""
import argparse
import hashlib
import json
import os
import re
import sys

SAFE = re.compile(r'^[A-Za-z0-9_ ./-]+\.haumea$')
MAX_BYTES = 512 * 1024


def describe(path):
    """The prefab's tags and instance count, from its header lines."""
    tags, count = '', 0
    with open(path, encoding='utf-8', errors='replace') as f:
        first = f.readline()
        if not first.startswith('HAUMEA_PREFAB'):
            raise ValueError('not a Haumea prefab')
        for line in f:
            if line.startswith('tags '):
                tags = line[5:].strip()
            elif line.startswith('count '):
                parts = line.split()
                if len(parts) < 2 or not parts[1].isdigit():
                    raise ValueError('bad count line')
                count = int(parts[1])
                break
    return tags, count


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('root', help='the prefabs repository checkout')
    ap.add_argument('--author', action='append', default=[], metavar='FILE=NAME',
                    help='who made a prefab (its path in the index)')
    args = ap.parse_args()

    index_path = os.path.join(args.root, 'index.json')
    authors = {}
    if os.path.exists(index_path):
        with open(index_path, encoding='utf-8') as f:
            for item in json.load(f).get('prefabs', []):
                if item.get('author'):
                    authors[item['file']] = item['author']
    for pair in args.author:
        file, _, name = pair.partition('=')
        authors[file] = name

    prefabs = []
    for folder, dirs, files in os.walk(args.root):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        for name in sorted(files):
            if not name.endswith('.haumea'):
                continue
            full = os.path.join(folder, name)
            rel = os.path.relpath(full, args.root).replace(os.sep, '/')
            if (not SAFE.match(rel) or '..' in rel or len(rel) > 200 or
                    any(part == '' or part.startswith('.') for part in rel.split('/'))):
                sys.exit(f'{rel}: the editor refuses this path (letters, digits, _ - . / and spaces only)')
            data = open(full, 'rb').read()
            if len(data) > MAX_BYTES:
                sys.exit(f'{rel}: larger than {MAX_BYTES} bytes')
            try:
                tags, count = describe(full)
            except ValueError as e:
                sys.exit(f'{rel}: {e}')
            prefabs.append({
                'file': rel,
                'name': os.path.splitext(name)[0],
                'author': authors.get(rel, ''),
                'tags': tags,
                'instances': count,
                'sha256': hashlib.sha256(data).hexdigest(),
            })

    with open(index_path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump({'version': 1, 'prefabs': prefabs}, f, indent=1, ensure_ascii=False)
        f.write('\n')
    print(f'wrote {index_path}: {len(prefabs)} prefab(s)')


if __name__ == '__main__':
    main()
