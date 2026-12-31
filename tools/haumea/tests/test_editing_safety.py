# SPDX-License-Identifier: GPL-2.0-or-later
"""What must never lose work: undo of big steps, the clipboard between maps,
a file that can't be opened, maps whose names are long, damaged collision.

On the synthetic game (fixture/make_game.py), one editor over the agent socket.
"""
from collections import Counter
from pathlib import Path
import glob
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unittest

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(ROOT / 'tools' / 'agent'))
from haumea_test_env import editor_env, run_editor  # noqa: E402

BINARY = os.environ.get('HAUMEA_BINARY') or next(iter(sorted(
    glob.glob(str(ROOT / 'bin' / '*' / 'Release' / 'haumea')))), None)
XVFB = shutil.which('xvfb-run')

MAP = '''#include <open.mp>
#define COLOR_SHOP 0xFF8800FF
#define COLOR_BACK (0x112233FF)

public OnGameModeInit()
{
	CreateObject(1271, 2010.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
	CreateObject(1271, 2020.0, -3000.0, 5.0, 0.0, 0.0, 0.0);
	Create3DTextLabel("Shop", COLOR_SHOP, 2012.0, -3000.0, 6.0, 20.0, 0, false);
	return 1;
}
'''


def many(count):
    lines = ''.join(f'\tCreateObject(1271, {2100 + i % 20 * 5}.0, {-3000 + i // 20 * 5}.0, 5.0, 0.0, 0.0, 0.0);\n'
                    for i in range(count))
    return ('#include <open.mp>\npublic OnPlayerConnect(playerid)\n{\n'
            '\tRemoveBuildingForPlayer(playerid, -1, 500.0, 500.0, 10.0, 25.0);\n\treturn 1;\n}\n'
            'public OnGameModeInit()\n{\n' + lines + '\treturn 1;\n}\n')


@unittest.skipUnless(BINARY and XVFB and sys.platform.startswith('linux'), 'needs the editor and xvfb-run on Linux')
class EditingSafetyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix='hes-', dir='/tmp'))
        cls.game = cls.tmp / 'game'
        subprocess.run([sys.executable, str(HERE / 'fixture' / 'make_game.py'), str(cls.game)],
                       check=True, capture_output=True)
        cls.map = cls.tmp / 'base.pwn'
        cls.socket = cls.tmp / 'a.sock'
        env = editor_env(str(cls.tmp), virtual_display=True)
        env['HAUMEA_TEST_XVFB'] = '1'
        cls.log = open(cls.tmp / 'out.txt', 'w')
        cls.editor = subprocess.Popen(
            [XVFB, '-a', '-s', '-screen 0 1280x800x24', BINARY, '--game', str(cls.game),
             '--agent-socket', str(cls.socket)],
            cwd=cls.tmp, env=env, stdout=cls.log, stderr=subprocess.STDOUT, start_new_session=True)
        from haumea_ipc import HaumeaClient
        cls.client = HaumeaClient(str(cls.socket))
        end = time.time() + 240
        while time.time() < end and cls.editor.poll() is None:
            try:
                if cls.client.command('ping').get('result') == 'pong':
                    break
            except Exception:
                time.sleep(0.5)
        else:
            raise AssertionError('the editor did not answer')

    @classmethod
    def tearDownClass(cls):
        try:
            os.killpg(cls.editor.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        cls.editor.wait()
        cls.log.close()
        shutil.rmtree(cls.tmp, ignore_errors=True)

    def setUp(self):
        if self.client.command('session_status').get('active'):
            self.client.command('session_rollback')
        self.map.write_text(MAP)
        self.do('map_open', str(self.map), 1)

    def do(self, *command):
        answer = self.client.command(*command)
        self.assertTrue(answer.get('ok', True) and 'error' not in answer, (command, answer))
        return answer

    def refused(self, *command):
        from haumea_ipc import HaumeaError
        with self.assertRaises(HaumeaError) as caught:
            self.client.command(*command)
        return str(caught.exception)

    def status(self):
        return self.do('map_status')['map']

    def items(self):
        return self.do('list')['instances']

    def test_merge_is_one_undo_step(self):
        # More objects than one undo record held (64), and an area removal.
        (self.tmp / 'many.pwn').write_text(many(150))
        before = self.status()
        self.do('session_begin')
        self.do('map_merge', str(self.tmp / 'many.pwn'))
        merged = self.status()
        self.assertEqual(merged['elements'], before['elements'] + 150)
        self.assertNotEqual(merged['area_removals'], before['area_removals'])
        self.do('undo')
        self.assertEqual(self.status()['elements'], before['elements'])
        self.assertEqual(self.status()['area_removals'], before['area_removals'])
        self.do('redo')
        self.assertEqual(self.status()['elements'], merged['elements'])
        self.assertEqual(self.status()['area_removals'], merged['area_removals'])

    def test_clipboard_does_not_reach_another_map(self):
        crate = next(i for i in self.items() if i['model_id'] == 1271)
        self.do('clipboard', 'copy', f"ids={crate['instance_id']}")
        self.do('map_new', 1)
        self.do('session_begin')
        self.assertIn('clipboard is empty', self.refused('clipboard', 'paste'))
        self.assertEqual(self.status()['elements'], 0)

    def test_cut_undo_paste_keeps_both(self):
        crate = next(i for i in self.items() if i['model_id'] == 1271)
        count = self.status()['elements']
        self.do('session_begin')
        self.do('clipboard', 'cut', f"ids={crate['instance_id']}")
        self.do('undo')
        self.do('clipboard', 'paste_in_place')
        self.assertEqual(self.status()['elements'], count + 1)

    def test_interior_is_undone(self):
        crate = next(i for i in self.items() if i['model_id'] == 1271)

        def interior():
            return next(i for i in self.items() if i['instance_id'] == crate['instance_id'])['properties']['interior']
        self.do('session_begin')
        self.do('properties', crate['instance_id'], 'interior=7')
        self.assertEqual(interior(), 7)
        self.do('undo')
        self.assertEqual(interior(), 0)

    def test_failed_open_leaves_no_file_to_overwrite(self):
        # A file that isn't there: the open map stays.
        self.assertIn('could not open', self.refused('map_open', str(self.tmp / 'missing.pwn'), 1))
        self.assertEqual((self.status()['path'], self.status()['elements']), (str(self.map), 3))
        # One that can't be read as a map leaves an empty one, which must not be the last map's file.
        broken = self.tmp / 'broken.db'
        broken.write_bytes(b'not a database')
        self.refused('map_open', str(broken), 1)
        status = self.status()
        self.assertTrue(status['untitled'], status)
        self.assertEqual(status['elements'], 0)
        self.assertEqual(self.map.read_text(), MAP)

    def test_opened_map_is_not_the_agents(self):
        time.sleep(0.3)
        self.assertFalse(self.status()['unsaved_changes'])
        self.do('save')
        self.assertNotIn('namaka=', Path(str(self.map) + '.xml').read_text())

    def test_checkpoint_keeps_attachments(self):
        service = self.service()
        attached = MAP.replace('\tCreateObject(1271, 2010.0', '\tnew base = CreateObject(1271, 2010.0').replace(
            '\tCreateObject(1271, 2020.0', '\tnew top = CreateObject(1271, 2020.0').replace(
            '\treturn 1;', '\tAttachObjectToObject(top, base, 1.5, 0.25, 2.0, 0.0, 0.0, 45.5, true);\n\treturn 1;')
        self.map.write_text(attached)
        self.do('map_open', str(self.map), 1)

        def child():
            items = self.items()
            found = [i for i in items if 'attach_to' in i.get('properties', {})]
            self.assertEqual(len(found), 1, items)
            parent = next(i for i in items if i['instance_id'] == int(found[0]['properties']['attach_to']))
            return [round(v, 2) for v in found[0]['position'] + found[0]['rotation'] + parent['position']]
        before = child()
        self.do('session_begin')
        service.checkpoint_save('first')
        service.checkpoint_restore('first')
        self.assertEqual(self.status()['elements'], 3)
        self.assertEqual(child(), before)
        # One that can't be put back whole leaves the scene as it was.
        real, calls = service.recreate_item, []

        def failing(item):
            calls.append(item)
            if len(calls) == 2:
                raise RuntimeError('no room')
            return real(item)
        service.recreate_item = failing
        with self.assertRaises(RuntimeError):
            service.checkpoint_restore('first')
        self.assertEqual(self.status()['elements'], 3)
        self.assertEqual(child(), before)

    def service(self):
        from service import HaumeaService
        service = HaumeaService(self.socket, self.tmp / 'assets.sqlite3', discovery_dir=self.tmp / 'discoveries',
                                state_dir=Path(tempfile.mkdtemp(dir=self.tmp)))
        # Drawing every model is another test's matter.
        service.probe_asset = lambda model, **kwargs: {'id': model, 'defined': True, 'renderable': True}
        return service

    def test_rollback_after_another_map_opened(self):
        # An agent edits, the user opens another map, the agent rolls back: the new map stays whole.
        from haumea_ipc import HaumeaClient
        self.do('session_begin')
        self.do('place', 1271, 2050.0, -3000.0, 5.0, 0.0, 0)
        document = self.do('session_status')['document']
        other = self.tmp / 'other.pwn'
        other.write_text(many(7))
        user = HaumeaClient(str(self.socket), agent='user')
        self.assertTrue(user.command('map_open', str(other), 1).get('ok', True))
        self.assertNotEqual(self.do('session_status')['document'], document)
        self.assertIn('no scratch session', self.refused('session_rollback'))
        self.assertEqual((self.status()['path'], self.status()['elements']), (str(other), 7))
        self.assertEqual({round(i['position'][0]) for i in self.items()}, {2100 + i * 5 for i in range(7)})

    def test_checkpoint_keeps_everything(self):
        service = self.service()
        self.do('map_new', 1)
        self.do('session_begin')
        # Listed before what they refer to: a crate limited to an area, an NPC in a car.
        crate = service.place_element('object', 2010.0, -3000.0, 5.0, model=1271, snap=False)['instance_id']
        npc = service.place_element('npc', 2020.0, -3000.0, 5.0, model=0, snap=False,
                                    properties={'npc_name': 'Driver', 'move_speed': 0.6})['instance_id']
        car = service.place_element('vehicle', 2020.0, -3000.0, 5.0, model=411, snap=False)['instance_id']
        service.place_element('area', 2012.34, -3000.0, 5.0, snap=False, properties={
            'name': 'shop_area', 'area_shape': 'polygon',
            'points': [[2001.234, -3010.5], [2020.125, -3010.5], [2010.0, -2990.25]], 'height': 20.0})
        service.place_element('label', 2012.0, -3000.0, 6.0, snap=False, properties={'text': 'Caf\u00e9 \u041c\u0438\u0440'})
        for x in (2040.0, 2050.0, 2060.0):
            service.place_element('checkpoint', x, -3000.0, 5.0, snap=False,
                                  properties={'checkpoint_kind': 'race', 'race': 'lap'})
        service.set_element_properties(crate, {'area': 'shop_area'})
        service.set_element_properties(npc, {'vehicle': car, 'seat': 1})
        gates = [i for i in self.items() if i['kind'] == 'checkpoint']
        for gate, order in zip(gates, (2, 0, 1)):
            service.set_element_properties(gate['instance_id'], {'order': order})

        def scene():
            items = self.items()
            cars = {i['instance_id'] for i in items if i['kind'] == 'vehicle'}
            out = []
            for item in items:
                properties = dict(item['properties'])
                if 'vehicle' in properties:
                    self.assertIn(properties['vehicle'], cars, item)
                    properties['vehicle'] = 'the car'
                out.append((item['kind'], item['position'], item['rotation'], sorted(map(str, properties.items()))))
            return out
        before = scene()
        self.assertIn('Caf\u00e9 \u041c\u0438\u0440', str(before))
        self.assertIn('2001.234', str(before))
        service.checkpoint_save('all')
        service.checkpoint_restore('all')
        self.assertEqual(scene(), before)

    def test_placing_with_settings_is_one_undo_step(self):
        service = self.service()
        count = self.status()['elements']
        self.do('session_begin')
        for x in (2030.0, 2040.0):
            service.place_element('object', x, -3000.0, 5.0, model=1271, snap=False,
                                  properties={'world': 3, 'interior': 2, 'draw_distance': 150.0})
        self.do('undo')
        self.assertEqual(self.status()['elements'], count + 1)
        self.do('undo')
        self.assertEqual(self.status()['elements'], count)
        self.do('redo')
        placed = next(i for i in self.items() if round(i['position'][0]) == 2030)
        self.assertEqual([placed['properties'][k] for k in ('world', 'interior', 'draw_distance')], [3, 2, 150])

    def test_groups_keep_tilt_and_materials(self):
        service = self.service()
        self.do('session_begin')
        a, b = [i['instance_id'] for i in self.items() if i['model_id'] == 1271]
        self.do('transform3d', a, 2002.0, -3000.0, 5.0, 20.0, 5.0, 30.0)
        service.set_object_material(a, 0, 1271, 'none', 'none', 0xFF112233)
        service.create_group('pair', [a, b])
        service.transform_group('pair', dz=1.0)
        ramp = service.get_element(a)
        self.assertEqual([round(v, 1) for v in ramp['position'] + ramp['rotation']],
                         [2002.0, -3000.0, 6.0, 20.0, 5.0, 30.0])
        service.clone_group('pair', 'pair2', 'copy', dy=50.0)
        copy = next(i for i in self.items() if i['instance_id'] not in (a, b) and i['model_id'] == 1271
                    and round(i['position'][0]) == 2002)
        self.assertEqual([round(v, 1) for v in copy['position'] + copy['rotation']],
                         [2002.0, -2950.0, 6.0, 20.0, 5.0, 30.0])
        self.assertEqual(copy['materials'], ramp['materials'])

    def test_each_map_has_its_own_project(self):
        service = self.service()
        self.do('map_new', 1)
        service.vibe.update_project({'brief': 'a harbour'})
        first, second = self.tmp / 'harbour.pwn', self.tmp / 'harbour2.pwn'
        service.save_map(str(first))
        self.assertEqual(service.vibe.project()['brief'], 'a harbour')
        service.save_map(str(second))
        self.assertEqual(service.vibe.project()['brief'], 'a harbour')
        service.open_map(str(self.map), discard_changes=True)
        self.assertEqual(service.vibe.project()['brief'], '')
        service.open_map(str(first), discard_changes=True)
        self.assertEqual(service.vibe.project()['brief'], 'a harbour')

    def test_command_line_session(self):
        # Each command is a process: the edit session goes on from one to the next.
        def ctl(*args):
            env = {k: v for k, v in os.environ.items() if k != 'HAUMEA_AGENT_ID'}
            result = subprocess.run([sys.executable, str(ROOT / 'tools' / 'agent' / 'haumeactl.py'), '--socket',
                                     str(self.socket), *map(str, args)], env=env, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        streamer = self.tmp / 'streamer.pwn'
        self.do('save', str(streamer), 'streamer')
        ctl('session', 'begin', 'work')
        ctl('place', 1271, 2030, -3000, 5, 0, '--no-snap')
        ctl('session', 'commit')
        self.assertEqual(self.status()['elements'], 4)
        ctl('save')
        self.assertEqual(self.status()['format'], 'streamer')
        self.assertIn('CreateDynamicObject', streamer.read_text())

    def test_text_escapes_survive(self):
        self.map.write_text(MAP.replace('"Shop"', r'"A\187;B\xBB;C\tD\x07;E"'))
        self.do('map_open', str(self.map), 1)

        def text():
            return next(i for i in self.items() if i['kind'] == 'label')['properties']['text']
        first = text()
        self.assertTrue(first.startswith('A\u00bbB\u00bbC\tD'), ascii(first))
        self.do('save')
        code = self.map.read_bytes()
        self.assertNotIn(b'\x07', code)
        Path(str(self.map) + '.xml').unlink()
        self.do('map_open', str(self.map), 1)
        self.assertEqual(text(), first)
        self.assertIn(b'\\7;', code)

    def test_other_editors_damaged_files(self):
        # Neither may hang or crash: an upgrade list of "-", and a database cut or with wrong counts.
        import sqlite3
        mta = self.tmp / 'odd.map'
        mta.write_text('<map><vehicle id="v" model="411" posX="2000" posY="-3000" posZ="5" rotX="0" rotY="0" '
                       'rotZ="0" upgrades="-"/></map>')
        self.do('map_open', str(mta), 1)
        self.assertEqual(self.status()['elements'], 1)
        good = self.tmp / 'good.db'
        with sqlite3.connect(good) as db:
            db.execute('CREATE TABLE Objects (IndexID INTEGER, ModelID INTEGER, xPos REAL, yPos REAL, zPos REAL)')
            db.executemany('INSERT INTO Objects VALUES (?, 1271, ?, -3000, 5)', [(i, 2000.0 + i) for i in range(500)])
        db.close()
        data = good.read_bytes()
        size = struct.unpack_from('>H', data, 16)[0]
        for name, change in (('cut', lambda d: d[:size + 100]),
                             ('counts', lambda d: d[:size + 3] + b'\xff\xff' + d[size + 5:]),
                             ('loop', lambda d: d[:size] + b'\x05' + d[size + 1:size + 8] + b'\0\0\0\x02' + d[size + 12:])):
            bad = self.tmp / f'{name}.db'
            bad.write_bytes(change(data))
            try:
                self.client.command('map_open', str(bad), 1)
            except Exception:
                pass    # it may be refused
            self.assertEqual(self.do('ping')['result'], 'pong', name)

    def test_quote_character_starts_no_string(self):
        self.map.write_text(MAP.replace('public OnGameModeInit()', """stock Clean(text[])
{
	for(new i; text[i]; i++) if(text[i] == '"') text[i] = ' ';	// one " and no other
	return 1;
}

public OnGameModeInit()"""))
        self.do('map_open', str(self.map), 1)
        self.assertEqual(self.status()['elements'], 3)

    def test_vehicle_edit_is_undone(self):
        self.map.write_text(MAP.replace('\treturn 1;', '\tCreateVehicle(411, 2030.0, -3000.0, 10.0, 0.0, 1, 2, 100);\n\treturn 1;'))
        self.do('map_open', str(self.map), 1)

        def car():
            return next(i for i in self.items() if i['model_id'] == 411)
        before = car()['properties']
        self.do('session_begin')
        self.do('properties', car()['instance_id'], 'plate=HAUMEA')
        self.assertNotEqual(car()['properties'], before)
        self.do('undo')
        self.assertEqual(car()['properties'], before)

    def test_colour_constants_import(self):
        label = next(i for i in self.items() if i.get('kind') == 'label' or i.get('element') == 'label')
        self.assertIn('FF8800', str(label).upper())

    def test_long_name(self):
        # Pawn keeps 31 characters of a name: two functions sharing those don't compile.
        target = self.tmp / 'my_very_long_roleplay_gamemode_map_name_2026.pwn'
        (self.tmp / 'many.pwn').write_text(many(3))
        self.do('session_begin')
        self.do('map_merge', str(self.tmp / 'many.pwn'))
        self.do('session_commit')
        count = self.status()['elements']
        self.do('save', str(target), 'native')
        code = target.read_text()
        names = re.findall(r'^(?:stock|public|forward)?\s*(\w+)\([^;]*\)\s*\n\{', code, re.M)
        self.assertGreater(len(names), 1, code)
        repeated = [n for n, k in Counter(name[:31] for name in names).items() if k > 1]
        self.assertEqual(repeated, [], names)
        # Once each in the editor's own file too: the code was built twice.
        ids = re.findall(r'<(?:object|label)\b[^>]*\bid="(\d+)"', Path(str(target) + '.xml').read_text())
        self.assertEqual(len(ids), len(set(ids)))
        self.assertEqual(len(ids), count, Path(str(target) + '.xml').read_text()[:3000])
        self.do('map_open', str(target), 1)
        self.assertEqual(self.status()['elements'], count)

    def test_damaged_collision(self):
        # Counts and offsets past the end of a model: it is left out, the rest load.
        game = self.tmp / 'damaged'
        shutil.copytree(self.game, game)
        path = game / 'models' / 'fixture.col'
        data = bytearray(path.read_bytes())
        starts, at = [], 0
        while at + 8 <= len(data) and data[at:at + 3] == b'COL':
            starts.append(at)
            at += 8 + struct.unpack_from('<I', data, at + 4)[0]
        self.assertGreater(len(starts), 4)
        counts = 32 + 40
        struct.pack_into('<i', data, starts[0] + counts, 30000)    # spheres
        struct.pack_into('<i', data, starts[1] + counts, -5)
        struct.pack_into('<i', data, starts[2] + counts + 8, 32000)    # boxes
        for start, version in ((starts[3], b'COL2'), (starts[4], b'COL3')):
            # The rest of a COL1 body read as counts and offsets.
            data[start:start + 4] = version
            struct.pack_into('<HHHBBIIIII', data, start + counts, 9000, 9000, 9000, 0, 0, 2,
                             0x7fffff00, 0x60, 0, 0x60)
        path.write_bytes(data)
        # Lines cut short, or with a name longer than any: left out too.
        ide = game / 'data' / 'maps' / 'fixture.ide'
        ide.write_text(ide.read_text() + 'tobj\n17001, short, txd, 9\n17002, short, txd, 2, 100\nend\n'
                       'anim\n17003, short\nend\ntxdp\nalone\nend\nobjs\n17004, ' + 'x' * 300 + ', txd, 100, 0\nend\n')
        out = self.tmp / 'damaged.pwn'
        config = self.tmp / 'c2'
        config.mkdir()
        result = run_editor([XVFB, '-a', BINARY, '--game', str(game), '--pawn-roundtrip', str(self.map), str(out)],
                            cwd=self.tmp, env=editor_env(str(config), virtual_display=True))
        self.assertEqual(result.returncode, 0, result.stdout[-2000:])
        self.assertIn('damaged collision model', result.stdout)
        self.assertIn('CreateObject(1271', out.read_text())


if __name__ == '__main__':
    unittest.main()
