# SPDX-License-Identifier: GPL-2.0-or-later
"""Autosaves that keep only what changed since the map was last saved.

One editor edits a map with every element kind, waits for the autosave, saves
the map normally, then opens the autosave and saves that: both must hold the
same map. Also a map without an .xml (a whole autosave first) and a missing
base. Needs the editor and xvfb-run on Linux."""
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from test_agent_editor_tools import BINARY, ROOT, XVFB  # noqa: E402
sys.path.insert(0, str(ROOT / 'tools' / 'agent'))
from haumea_test_env import editor_env  # noqa: E402

FIXTURE = HERE / 'fixtures' / 'every_element.pwn'


def scene(path):
    """What the map's .xml holds, by element: not the order, ids or variables."""
    root = ET.parse(str(path) + '.xml').getroot()
    objects = list(root.find('scene'))
    names = {o.get('id'): '%s %s' % (o.get('model'), o.get('position')) for o in objects}
    found = []
    for o in objects:
        if o.get('world') == 'true' and o.get('deleted') == 'false' and o.get('position') == o.get('original') \
                and o.get('hidden') == 'false' and len(o) == 0:
            continue    # an unchanged building something refers to, or one put back
        o.attrib.pop('runtime-handle')
        for ref in ('parent', 'npc-vehicle', 'lod'):
            if ref in o.attrib:
                o.set(ref, names.get(o.get(ref), 'none'))
        o.attrib.pop('id')
        found.append(ET.tostring(o, encoding='unicode').strip())
    lists = {n.tag: ET.tostring(n, encoding='unicode') for n in root if n.tag not in ('scene', 'camera')}
    return sorted(found), lists


@unittest.skipUnless(BINARY and XVFB and sys.platform.startswith('linux'), 'needs the editor and xvfb-run on Linux')
class AutosaveChangesTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='has-', dir='/tmp'))
        game = self.tmp / 'game'
        subprocess.run([sys.executable, str(HERE / 'fixture' / 'make_game.py'), str(game)],
                       check=True, capture_output=True)
        env = editor_env(str(self.tmp), virtual_display=True)
        env['HAUMEA_TEST_XVFB'] = '1'
        config = Path(env['XDG_CONFIG_HOME'], 'haumea')
        config.mkdir(parents=True, exist_ok=True)
        (config / 'savesettings.txt').write_text('settings_version 13\nautosave 1\nautosave_interval 30\n')
        self.autosaves = config / 'autosave'
        self.out = open(self.tmp / 'out.txt', 'w')
        self.editor = subprocess.Popen(
            [XVFB, '-a', '-s', '-screen 0 1280x800x24', BINARY, '--game', str(game),
             '--agent-socket', str(self.tmp / 'a.sock')],
            cwd=self.tmp, env=env, stdout=self.out, stderr=subprocess.STDOUT, start_new_session=True)
        self.addCleanup(self.stop)
        from haumea_ipc import HaumeaClient, HaumeaError
        self.error = HaumeaError
        self.client = HaumeaClient(str(self.tmp / 'a.sock'))
        end = time.time() + 120
        while time.time() < end and self.editor.poll() is None:
            try:
                if self.client.command('ping').get('result') == 'pong':
                    return
            except Exception:
                time.sleep(0.5)
        self.fail('the editor did not answer:\n' + self.log())

    def stop(self):
        try:
            os.killpg(self.editor.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        self.editor.wait()
        self.out.close()
        shutil.rmtree(self.tmp, ignore_errors=True)

    def log(self):
        return (self.tmp / 'out.txt').read_text(errors='replace')[-4000:]

    def cmd(self, *args):
        return self.client.command(*args)

    def items(self, model=None):
        return [i for i in self.cmd('list')['instances'] if model is None or i['model_id'] == model]

    def map(self, folder):
        path = self.tmp / folder / 'map.pwn'    # the same name: functions are named after it
        path.parent.mkdir(exist_ok=True)
        return path

    def wait_autosave(self, pattern):
        end = time.time() + 75
        while time.time() < end:
            found = sorted(self.autosaves.glob(pattern)) if self.autosaves.exists() else []
            if found:
                return found[-1]
            time.sleep(0.5)
        self.fail('no autosave:\n' + self.log())

    def test_recovers_every_kind_of_edit(self):
        source = self.map('source')
        source.write_text(FIXTURE.read_text().replace('\tRemoveBuildingForPlayer(', '''\tRemoveBuildingForPlayer(playerid,
\t\t4206, 1479.5547, -1639.6094, 13.648438, 0.25);
\tRemoveBuildingForPlayer(''', 1))
        self.cmd('map_open', str(source))
        self.cmd('save', str(self.map('work')))     # now it has an .xml
        self.cmd('map_open', str(self.map('work')))

        self.cmd('session_begin', 'edits')
        walls = self.items(19353)
        self.assertEqual(len(walls), 2)
        self.cmd('material_clear', walls[0]['instance_id'], 0)
        self.cmd('delete', walls[1]['instance_id'])
        elegy = self.items(562)[0]['instance_id']
        self.cmd('properties', elegy, 'plate=CHANGED', 'paintjob=-1', 'mods=[]', 'engine=1',
                 'car_doors=[1,0,-1,-1]', 'car_windows=[0,-1,-1,-1]', 'health=400', 'damage=[0,4,64,5]')
        self.cmd('delete', self.items(560)[0]['instance_id'])
        label = next(i for i in self.items() if i.get('kind') == 'label')
        self.cmd('properties', label['instance_id'], 'text=Olá')
        crate = next(i for i in self.items(1271) if abs(i['position'][0] - 1616) < 1)
        pickup = next(i for i in self.items() if i.get('kind') == 'pickup')
        self.cmd('transform', pickup['instance_id'], 1601.5, -1901.25, 13.75, 0, 0)
        removed = self.cmd('world', 'removed')['removed']
        self.assertTrue(removed, 'the map removes a building')
        self.cmd('world', 'restore', f'ids={removed[0]["instance_id"]}')
        self.cmd('clipboard', 'copy', f'ids={crate["instance_id"]}')
        self.cmd('clipboard', 'paste_in_place')
        house = self.cmd('world', 'model_instances', 'model=3555')['instances'][0]
        self.cmd('delete', house['instance_id'])
        self.cmd('session_commit')

        changes = self.wait_autosave('*.changes')
        self.assertLess(changes.stat().st_size, 60000)
        self.assertEqual(list(self.autosaves.glob('*.pwn')), [], 'the whole map was written')
        normal = self.map('normal')
        self.cmd('save', str(normal))
        self.cmd('map_open', str(changes))
        self.assertIn('"unsaved_changes": true', json.dumps(self.cmd('map_status')))
        recovered = self.map('recovered')
        self.cmd('save', str(recovered))
        self.maxDiff = 4000
        elements, lists = scene(normal)
        elements2, lists2 = scene(recovered)
        self.assertEqual(elements, elements2)
        self.assertEqual(lists, lists2)
        code, code2 = (sorted(re.sub(r'map_(obj|vehicle|npc|actor|zone)_\d+', r'map_\1', line)
                              for line in p.read_text(encoding='cp1252').splitlines()) for p in (normal, recovered))
        self.assertEqual(code, code2)
        text = normal.read_text(encoding='cp1252')
        self.assertIn('"CHANGED"', text)
        self.assertRegex(text, r'SetVehicleParamsEx\(\w+, 1, -1, -1, -1, -1, -1, -1\);')
        self.assertRegex(text, r'UpdateVehicleDamageStatus\(\w+, VEHICLE_PANEL_STATUS:0x00000000, '
                         r'VEHICLE_DOOR_STATUS:0x00000004, VEHICLE_LIGHT_STATUS:64, VEHICLE_TYRE_STATUS:5\);')

    def test_map_without_xml_and_a_missing_base(self):
        source = self.map('source')
        source.write_text(FIXTURE.read_text())
        self.cmd('map_open', str(source))
        self.cmd('session_begin', 'edits')
        self.cmd('delete', self.items(560)[0]['instance_id'])
        self.cmd('session_commit')
        whole = self.wait_autosave('*.pwn')
        self.assertTrue(Path(str(whole) + '.xml').exists())
        # From here on only what changes after it.
        self.cmd('session_begin', 'more')
        self.cmd('delete', self.items(411)[0]['instance_id'])
        self.cmd('session_commit')
        changes = self.wait_autosave('*.changes')
        bases = list((self.autosaves / 'base').glob('*.pwn'))
        self.assertEqual(len(bases), 1)
        bases[0].rename(bases[0].with_suffix('.away'))
        with self.assertRaises(self.error):
            self.cmd('map_open', str(changes))
        self.assertTrue(changes.exists(), 'an autosave that did not open was removed')
        self.assertNotEqual(self.items(), [], 'the open map was closed')
        bases[0].with_suffix('.away').rename(bases[0])
        self.cmd('map_open', str(changes), 'true')
        self.assertEqual(self.items(411) + self.items(560), [])
        self.assertEqual(len(self.items(562)), 1)


if __name__ == '__main__':
    unittest.main()
