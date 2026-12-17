# SPDX-License-Identifier: GPL-2.0-or-later
"""QA: tools/release/build_prefab_index.py, the community prefabs' index.json."""
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / 'release' / 'build_prefab_index.py'


def prefab(count, tags=None):
    head = 'HAUMEA_PREFAB 4\ngame 3\n' + (f'tags {tags}\n' if tags is not None else '') + f'count {count}\n'
    return (head + '1271, gunbox, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 1.0, 0, -1\n' * count).encode()


class BuildPrefabIndexTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def put(self, rel, data):
        p = self.root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return data

    def build(self, *args):
        return subprocess.run([sys.executable, str(SCRIPT), str(self.root), *args], capture_output=True, text=True)

    def index(self):
        return {p['file']: p for p in json.loads((self.root / 'index.json').read_text())['prefabs']}

    def test_lists_every_prefab_with_its_checksum_tags_and_count(self):
        a = self.put('Street/Bus stop.haumea', prefab(3, 'bus, street'))
        b = self.put('Park/bench_2.haumea', prefab(1))
        self.put('Park/readme.txt', b'not listed')
        self.put('.git/hidden.haumea', prefab(1))
        run = self.build()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn('2 prefab(s)', run.stdout)
        data = json.loads((self.root / 'index.json').read_text())
        self.assertEqual(data['version'], 1)
        idx = self.index()
        self.assertEqual(set(idx), {'Street/Bus stop.haumea', 'Park/bench_2.haumea'})
        bus = idx['Street/Bus stop.haumea']
        self.assertEqual(bus['sha256'], hashlib.sha256(a).hexdigest())
        self.assertEqual(bus['tags'], 'bus, street')
        self.assertEqual(bus['instances'], 3)
        self.assertEqual(bus['name'], 'Bus stop')
        self.assertEqual(bus['author'], '')
        self.assertEqual(idx['Park/bench_2.haumea']['tags'], '')
        self.assertEqual(idx['Park/bench_2.haumea']['sha256'], hashlib.sha256(b).hexdigest())

    def test_keeps_and_sets_authors(self):
        self.put('a.haumea', prefab(1))
        self.put('b.haumea', prefab(2))
        self.assertEqual(self.build('--author', 'a.haumea=Alice', '--author', 'b.haumea=Bob').returncode, 0)
        # A second run keeps them; --author changes one; a removed file's goes.
        (self.root / 'b.haumea').unlink()
        self.put('c.haumea', prefab(1))
        run = self.build('--author', 'c.haumea=Carol = the second')
        self.assertEqual(run.returncode, 0, run.stderr)
        idx = self.index()
        self.assertEqual(idx['a.haumea']['author'], 'Alice')
        self.assertEqual(idx['c.haumea']['author'], 'Carol = the second')
        self.assertNotIn('b.haumea', idx)

    def test_refuses_what_the_editor_refuses(self):
        for rel in ('bad+name.haumea', 'a..b.haumea', 'ção.haumea', 'semi;colon.haumea'):
            with self.subTest(rel=rel):
                self.tearDown()
                self.setUp()
                self.put(rel, prefab(1))
                run = self.build()
                self.assertNotEqual(run.returncode, 0)
                self.assertIn('refuses', run.stderr)
                self.assertFalse((self.root / 'index.json').exists())

    def test_refuses_a_long_path(self):
        self.put('d' * 100 + '/' + 'e' * 100 + '.haumea', prefab(1))
        run = self.build()
        self.assertNotEqual(run.returncode, 0)

    def test_refuses_non_prefabs_and_big_files(self):
        self.put('fake.haumea', b'hello\n')
        run = self.build()
        self.assertNotEqual(run.returncode, 0)
        self.assertIn('not a Haumea prefab', run.stderr)
        (self.root / 'fake.haumea').unlink()
        self.put('big.haumea', prefab(1) + b'#' * (512 * 1024))
        run = self.build()
        self.assertNotEqual(run.returncode, 0)
        self.assertIn('larger than', run.stderr)

    def test_exactly_the_limit_is_accepted(self):
        data = prefab(1)
        self.put('edge.haumea', data + b'#' * (512 * 1024 - len(data)))
        self.assertEqual(self.build().returncode, 0)

    def test_malformed_count_is_a_clean_error(self):
        self.put('x.haumea', b'HAUMEA_PREFAB 4\ncount \n')
        run = self.build()
        self.assertNotEqual(run.returncode, 0)
        self.assertNotIn('Traceback', run.stderr)

    def test_paths_the_editor_downloads_but_never_lists_are_refused(self):
        self.put('.dotfile.haumea', prefab(1))
        run = self.build()
        self.assertNotEqual(run.returncode, 0)


if __name__ == '__main__':
    unittest.main()
