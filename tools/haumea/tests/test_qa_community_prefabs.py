# SPDX-License-Identifier: GPL-2.0-or-later
"""QA: community prefabs (communityprefabs.cpp, the Prefabs tab's "Get community
prefabs" and "Share with the community...").

A local http server (HAUMEA_UPDATE_URL, HAUMEA_PREFABS_URL) serves an index with
good prefabs, a wrong checksum, a non-prefab, one too big and unsafe paths.
Then a second refresh with one prefab dropped and one unchanged (not fetched
again), a refresh with the server down and one with a broken index. Sharing
sends to the same server (HAUMEA_PREFABS_SUBMIT_URL), and its GitHub way
goes through a stand-in xdg-open that writes the address it gets.

Needs the editor and Xvfb, as test_ui_scripts."""
import hashlib
import http.server
import json
import os
import shutil
import socket
import sys
import threading
import unittest
import urllib.parse
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import qa_uirun  # noqa: E402
import test_ui_scripts as ui  # noqa: E402

BROWSER = '''open "$UI_FIXTURES/ui_floor.pwn"
wait 5
shortcut window_browser
wait 5
assert window "Asset Browser"
click_item 'Asset Browser' '##browser_source'
wait 3
click_item '*' 'Prefabs'
wait 5
click_item 'Asset Browser' '##browser_source'
wait 3
click_item '*' 'Objects'
wait 3
click_item 'Asset Browser' '##browser_view' right
wait 3
click_item '*' 'List'
close_popup
click_item 'Asset Browser' '##browser_source'
wait 3
click_item '*' 'Prefabs'
wait 3
'''

FETCH = '''click_item 'Asset Browser' 'Get community prefabs'
wait 3
wait_until no_item 'Asset Browser' 'Getting community prefabs...'
wait 5
'''


def search(text):
    return f'''click_item 'Asset Browser' '##search_prefabs'
key Ctrl+A
key Backspace
type "{text}"
wait 5
'''


def prefab(count, tags='qa, test', model=1271, extra=''):
    lines = [f'HAUMEA_PREFAB 4', 'game 3', f'tags {tags}', f'count {count}']
    for i in range(count):
        lines.append(f'{model}, gunbox, {i}.000000, 0.000000, 0.500000, 0.0, 0.0, 0.0, 1.0, 0, -1')
    return ('\n'.join(lines) + '\n' + extra).encode()


def sha(data):
    return hashlib.sha256(data).hexdigest()


class Server:
    """http.server on a folder, in a thread, keeping the paths asked for."""
    def __init__(self, root):
        self.root = root
        self.requests = []
        self.posts = []	# (path, JSON) of each POST
        self.answers = []	# the status for each POST, then 202
        outer = self

        class Handler(http.server.SimpleHTTPRequestHandler):
            def __init__(self, *a, **k):
                super().__init__(*a, directory=str(root), **k)

            def log_message(self, *a):
                pass

            def do_GET(self):
                outer.requests.append(urllib.parse.unquote(self.path))
                return super().do_GET()

            def do_POST(self):
                body = self.rfile.read(int(self.headers['Content-Length']))
                outer.posts.append((self.path, json.loads(body)))
                self.send_response(outer.answers.pop(0) if outer.answers else 202)
                self.send_header('Content-Length', '0')
                self.end_headers()

        self.httpd = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
        self.port = self.httpd.server_address[1]
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def env(self):
        base = f'http://127.0.0.1:{self.port}'
        return {'HAUMEA_UPDATE_URL': base, 'HAUMEA_PREFABS_URL': base + '/prefabs/'}

    def stop(self):
        self.httpd.shutdown()
        self.httpd.server_close()


def closed_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


@unittest.skipUnless(qa_uirun.available(), 'needs the editor and Xvfb')
class CommunityPrefabTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import tempfile
        cls.tmp = Path(tempfile.mkdtemp(prefix='qa-community-'))
        site = cls.tmp / 'site'
        pre = site / 'prefabs'
        (pre / 'sub').mkdir(parents=True)
        cls.files = {
            'good.haumea': prefab(2),
            'sub/nested.haumea': prefab(3),
            'nosha.haumea': prefab(1),
            'unsummed.haumea': prefab(7),
            'With space.haumea': prefab(4),
            'badsha.haumea': prefab(5),
            'notprefab.haumea': b'hello, not a prefab\n',
            'big.haumea': prefab(1) + b'#' * (600 * 1024),
        }
        for name, data in cls.files.items():
            (pre / name).write_bytes(data)
        # Where the unsafe paths would lead if they were fetched.
        (site / 'escape.haumea').write_bytes(prefab(1))
        (site / 'up.haumea').write_bytes(prefab(1))
        (pre / 'evil.txt').write_bytes(prefab(1))
        items = [
            {'file': 'good.haumea', 'name': 'good', 'author': 'Alice', 'tags': 'qa', 'instances': 2,
             'sha256': sha(cls.files['good.haumea'])},
            {'file': 'sub/nested.haumea', 'name': 'nested', 'author': '', 'tags': 'qa', 'instances': 3,
             'sha256': sha(cls.files['sub/nested.haumea'])},
            {'file': 'nosha.haumea', 'name': 'nosha', 'author': 'Bob', 'sha256': sha(cls.files['nosha.haumea'])},
            # No checksum: nothing says it's the file reviewed, so it's skipped.
            {'file': 'unsummed.haumea', 'name': 'unsummed', 'author': 'Eve'},
            {'file': 'With space.haumea', 'name': 'With space', 'author': 'Carol', 'instances': 4,
             'sha256': sha(cls.files['With space.haumea'])},
            {'file': 'badsha.haumea', 'sha256': '0' * 64},
            {'file': 'notprefab.haumea', 'sha256': sha(cls.files['notprefab.haumea'])},
            {'file': 'big.haumea', 'sha256': sha(cls.files['big.haumea'])},
        ]
        for bad in ('../escape.haumea', '/abs.haumea', 'a\\b.haumea', 'C:x.haumea', 'evil.txt',
                    'sub/../../up.haumea', '.haumea', '', 'x' * 300 + '.haumea'):
            items.append({'file': bad, 'sha256': sha(prefab(1))})
        (pre / 'index.json').write_text(json.dumps({'version': 1, 'prefabs': items}))
        cls.site = site
        cls.server = Server(site)
        script = BROWSER + FETCH + search('qa') + '''
assert item 'Asset Browser' 'good  (2)'
assert item 'Asset Browser' 'nested  (3)'
assert item 'Asset Browser' 'nosha  (1)'
assert no_item 'Asset Browser' 'badsha  (5)'
assert no_item 'Asset Browser' 'big  (1)'
assert no_item 'Asset Browser' 'unsummed  (7)'
assert no_item 'Getting community prefabs...'
click_item 'Asset Browser' 'good  (2)'
wait 5
grab "$WORK/community_good.png" 'Asset Browser'
assert no_item 'Asset Browser' 'Share with the community...'
'''
        cls.result1, cls.work, cls.config = qa_uirun.run(script, env_extra=cls.server.env())
        cls.requests1 = list(cls.server.requests)
        cls.dir = cls.config / 'community_prefabs'
        cls.after1 = sorted(str(p.relative_to(cls.dir)) for p in cls.dir.rglob('*') if p.is_file())

    @classmethod
    def tearDownClass(cls):
        cls.server.stop()
        shutil.rmtree(cls.tmp, ignore_errors=True)
        ui.release_shared()

    def test_1_fetch_script(self):
        self.assertEqual(self.result1.returncode, 0, qa_uirun.tail(self.result1, 60))

    def test_1_files_fetched(self):
        files = self.dir / 'files'
        self.assertEqual((files / 'good.haumea').read_bytes(), self.files['good.haumea'])
        self.assertEqual((files / 'sub' / 'nested.haumea').read_bytes(), self.files['sub/nested.haumea'])
        self.assertEqual((files / 'nosha.haumea').read_bytes(), self.files['nosha.haumea'])
        self.assertTrue((self.dir / 'index.json').exists())

    def test_1_bad_ones_skipped(self):
        files = self.dir / 'files'
        for name in ('badsha.haumea', 'notprefab.haumea', 'big.haumea', 'unsummed.haumea'):
            self.assertFalse((files / name).exists(), name)
        self.assertFalse([p for p in self.after1 if p.endswith('.part')], self.after1)

    def test_1_unsafe_paths_never_fetched_nor_written(self):
        self.assertNotIn('/escape.haumea', self.requests1)
        self.assertNotIn('/up.haumea', self.requests1)
        self.assertNotIn('/prefabs/evil.txt', self.requests1)
        self.assertFalse([r for r in self.requests1 if '/abs' in r or 'x.haumea' in r.split('/')[-1][:8] or '\\' in r],
                         self.requests1)
        allowed = {'index.json', 'files/good.haumea', 'files/sub/nested.haumea', 'files/nosha.haumea',
                   'files/With space.haumea'}
        self.assertFalse(set(self.after1) - allowed, self.after1)
        # Nothing next to the community folder either.
        self.assertFalse((self.config / 'escape.haumea').exists())
        self.assertFalse((self.dir / 'escape.haumea').exists())
        self.assertFalse((self.config / 'up.haumea').exists())

    def test_1_name_with_a_space(self):
        self.assertTrue((self.dir / 'files' / 'With space.haumea').exists(), self.after1)

    def test_2_refresh_drops_removed_and_keeps_unchanged(self):
        pre = self.site / 'prefabs'
        index = json.loads((pre / 'index.json').read_text())
        index['prefabs'] = [p for p in index['prefabs'] if p['file'] != 'sub/nested.haumea']
        # nosha changes: fetched again.
        changed = prefab(6)
        (pre / 'nosha.haumea').write_bytes(changed)
        for p in index['prefabs']:
            if p['file'] == 'nosha.haumea':
                p['sha256'] = sha(changed)
        (pre / 'index.json').write_text(json.dumps(index))
        # A file of the user's own in there goes too (only what the index lists stays).
        (self.dir / 'files' / 'stray.haumea').write_bytes(prefab(1))
        self.server.requests.clear()
        result, _, _ = qa_uirun.run(BROWSER + FETCH + search('qa') + '''
assert item 'Asset Browser' 'good  (2)'
assert item 'Asset Browser' 'nosha  (6)'
assert no_item 'Asset Browser' 'nested  (3)'
assert no_item 'Asset Browser' 'stray  (1)'
''', env_extra=self.server.env(), work=self.work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        self.assertNotIn('/prefabs/good.haumea', self.server.requests)
        self.assertIn('/prefabs/nosha.haumea', self.server.requests)
        self.assertFalse((self.dir / 'files' / 'sub' / 'nested.haumea').exists())
        self.assertFalse((self.dir / 'files' / 'stray.haumea').exists())
        self.assertEqual((self.dir / 'files' / 'nosha.haumea').read_bytes(), changed)

        # 3: the server down: a message, the button back, the files kept.
        port = closed_port()
        base = f'http://127.0.0.1:{port}'
        result, _, _ = qa_uirun.run(BROWSER + FETCH + '''
assert no_item 'Asset Browser' 'Getting community prefabs...'
assert item 'Asset Browser' 'Get community prefabs'
''' + search('qa') + '''
assert item 'Asset Browser' 'good  (2)'
grab "$WORK/community_down.png" 'Asset Browser'
''', env_extra={'HAUMEA_UPDATE_URL': base, 'HAUMEA_PREFABS_URL': base + '/prefabs/'}, work=self.work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        self.assertTrue((self.dir / 'files' / 'good.haumea').exists())

        # 4: a broken index: nothing removed.
        (pre / 'index.json').write_text('{"version": 1, "prefabs": ')
        result, _, _ = qa_uirun.run(BROWSER + FETCH + search('qa') + '''
assert item 'Asset Browser' 'good  (2)'
''', env_extra=self.server.env(), work=self.work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        self.assertTrue((self.dir / 'files' / 'good.haumea').exists())
        self.assertTrue((self.dir / 'files' / 'nosha.haumea').exists())

        # 5: plain http that isn't the updater's test server is refused.
        self.server.requests.clear()
        result, _, _ = qa_uirun.run(BROWSER + FETCH + search('qa') + '''
assert item 'Asset Browser' 'good  (2)'
''', env_extra={'HAUMEA_UPDATE_URL': 'http://127.0.0.1:1', 'HAUMEA_PREFABS_URL':
                f'http://127.0.0.1:{self.server.port}/prefabs/'}, work=self.work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        self.assertEqual(self.server.requests, [])


@unittest.skipUnless(qa_uirun.available(), 'needs the editor and Xvfb')
class CommunityShareTests(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        ui.release_shared()

    def test_share(self):
        import tempfile
        bindir = Path(tempfile.mkdtemp(prefix='qa-bin-'))
        opener = bindir / 'xdg-open'
        opener.write_text('#!/bin/sh\nprintf "%s\\n" "$1" >> "$WORK/opened.txt"\n')
        opener.chmod(0o755)
        server = Server(bindir)
        server.answers = [202, 503]
        big = prefab(60)	# about 4 KB: more than 6000 characters encoded
        files = {
            'prefabs/share ok.haumea': prefab(2, tags='a & b?'),
            'prefabs/custom model.haumea': prefab(1, model=-1000),
            'prefabs/custom material.haumea': prefab(1, extra='material 0 0 -1001 1 0x00000000 "x" "y"\n'),
            'prefabs/zz big.haumea': big,
        }

        def share(name, count):
            return search(name) + f'''
click_item 'Asset Browser' '{name}  ({count})'
wait 3
scroll_until 'Asset Browser' 'Share with the community...'
click_item 'Asset Browser' 'Share with the community...'
wait 3
'''
        script = (BROWSER + share('custom model', 1) + '''assert toast_contains "custom models"
assert no_window 'Share with the Community'
''' + share('custom material', 1) + '''assert toast_contains "custom models"
''' + share('share ok', 2) + '''assert window 'Share with the Community'
click_item '*' 'Where it fits'
type "a small park"
click_item '*' 'Your name'
type "neu"
click_item '*' 'Send'
wait 10
assert toast_contains "Sent for review"
''' + share('zz big', 60) + '''click_item '*' 'Send'
wait 10
assert toast_contains "tomorrow"
''' + share('share ok', 2) + '''click_item '*' 'Use GitHub Instead'
wait 5
assert clipboard_contains "tags a & b?"
assert toast_contains "clipboard"
''' + share('zz big', 60) + '''click_item '*' 'Use GitHub Instead'
wait 5
assert clipboard_contains "count 60"
''')
        env = {'PATH': f'{bindir}:{os.environ["PATH"]}',
               'HAUMEA_PREFABS_SUBMIT_URL': f'http://127.0.0.1:{server.port}/haumea/prefabs'}
        result, work, config = qa_uirun.run(script, files, env_extra=env)
        server.stop()
        shutil.rmtree(bindir, ignore_errors=True)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        # Sent: what the form said, the file, and nothing else (no install ID).
        self.assertEqual(len(server.posts), 2, server.posts)
        path, sent = server.posts[0]
        self.assertEqual(path, '/haumea/prefabs')
        self.assertLessEqual(set(sent), {'name', 'place', 'tags', 'author', 'version', 'prefab'})
        self.assertEqual(sent['name'], 'share ok')
        self.assertEqual(sent['place'], 'a small park')
        self.assertEqual(sent['author'], 'neu')
        self.assertEqual(sent['tags'], 'a & b?')
        self.assertEqual(sent['prefab'], files['prefabs/share ok.haumea'].decode())
        self.assertEqual(server.posts[1][1]['author'], 'neu')	# the name is kept for the next one
        # The GitHub way: the issue page, with the prefab in it or on the clipboard.
        urls = (work / 'opened.txt').read_text().splitlines()
        self.assertEqual(len(urls), 2, urls)
        for url in urls:
            parts = urllib.parse.urlsplit(url)
            self.assertEqual(parts.scheme + '://' + parts.netloc + parts.path,
                             'https://github.com/Haumea-Team/prefabs/issues/new')
            # Every reserved character is encoded: nothing but these in the query.
            self.assertRegex(parts.query, r'^[A-Za-z0-9%&=._~-]+$')
            self.assertLess(len(url), 8000)
        small = urllib.parse.parse_qs(urllib.parse.urlsplit(urls[0]).query)
        self.assertEqual(small['labels'], ['prefab'])
        self.assertEqual(small['title'], ['Prefab: share ok'])
        self.assertIn('```\n' + files['prefabs/share ok.haumea'].decode() + '```\n', small['body'][0])
        large = urllib.parse.parse_qs(urllib.parse.urlsplit(urls[1]).query)
        self.assertEqual(large['title'], ['Prefab: zz big'])
        self.assertIn('paste it below', large['body'][0])
        self.assertNotIn('gunbox', large['body'][0])

    def test_starter_prefabs_have_no_share_button(self):
        result, _, _ = qa_uirun.run(BROWSER + search('Crate stack') + '''
click_item 'Asset Browser' 'Crate stack  (5)'
wait 3
scroll_until 'Asset Browser' 'As a group'
scroll_until 'Asset Browser' 'Share with the community...'
''')
        self.assertNotIn("never found 'As a group'", result.stdout)	# the details are there
        self.assertIn("never found 'Share with the community...'", result.stdout, qa_uirun.tail(result, 30))


if __name__ == '__main__':
    unittest.main()
