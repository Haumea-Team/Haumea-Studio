# SPDX-License-Identifier: GPL-2.0-or-later
"""File > Export > Map as Texture Studio .db.

Texture Studio (github.com/Pottus/Texture-Studio) loads a map with SELECT *
and reads every column by its position, so the tables must be its own, column
for column. Its arrays (textures, colours, vehicle parts) are SQLitei's
DB::TYPE_ARRAY, read back as a string: no 0 byte may come before the padding.

fixtures/tstudio_export.pwn is exported with --pawn-roundtrip (a .db output is
a Texture Studio map), read here with sqlite3, then imported again.

The editor parts need a built editor, a game folder (HAUMEA_GAME_DIR; run_all.sh
sets one) and a display, like the other tests that open the editor.
"""
from pathlib import Path
import glob
import os
import re
import sqlite3
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from haumea_test_env import editor_env  # noqa: E402

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MAP = HERE / 'fixtures' / 'tstudio_export.pwn'
BUNDLED = HERE.parent / 'tstudio_textures.h'
GAME_DIR = os.environ.get('HAUMEA_GAME_DIR')
BINARY = os.environ.get('HAUMEA_BINARY') or next(iter(sorted(
    glob.glob(str(ROOT / 'bin' / '*' / 'Release' / 'haumea')))), None)
HAVE_DISPLAY = bool(os.environ.get('DISPLAY') or os.environ.get('WAYLAND_DISPLAY'))

# Texture Studio 1.9d's tables (tsmain.pwn, vehicles.pwn), in column order.
COLUMNS = {
    'Objects': ['IndexID', 'ModelID', 'xPos', 'yPos', 'zPos', 'rxRot', 'ryRot', 'rzRot',
                'TextureIndex', 'ColorIndex', 'usetext', 'FontFace', 'FontSize', 'FontBold',
                'FontColor', 'BackColor', 'Alignment', 'TextFontSize', 'ObjectText', 'GroupID',
                'Note', 'DrawDistance'],
    'RemovedBuildings': ['ModelID', 'xPos', 'yPos', 'zPos', 'Range'],
    'Vehicles': ['IndexID', 'CarModel', 'CarColor1', 'CarColor2', 'CarPaintJob', 'CarSpawnX',
                 'CarSpawnY', 'CarSpawnZ', 'CarSpawnFA', 'CarComponents', 'CarObjectRef', 'COX',
                 'COY', 'COZ', 'CORX', 'CORY', 'CORZ', 'CarSiren'],
    'Settings': ['Version', 'LastTime', 'Author', 'SpawnX', 'SpawnY', 'SpawnZ', 'Interior',
                 'VirtualWorld'],
}


def signed(v):
    return v - (1 << 32) if v & 0x80000000 else v


def decompress(blob):
    """SQLitei's DB::DecompressArray, as Texture Studio reads it: a C string.

    Returns the values, after checking that no byte of the array is 0 (the
    string would end there) and that the length header holds the size."""
    length = ((blob[0] & 0x7F) << 21) | ((blob[1] & 0x7F) << 14) | ((blob[2] & 0x7F) << 7) | (blob[3] & 0x7F)
    assert all(b & 0x80 for b in blob[:4]), blob[:4]
    assert 0 not in blob[:length], blob
    assert len(blob) == (length + 3) // 4 * 4 and not any(blob[length:]), blob
    out, i = [], 4
    while i < length:
        b = blob[i]
        if b & 0x80:
            out.append(-(b & 0x3F) if b & 0x40 else b & 0x3F)
        else:
            v = b & 0x3F
            while True:
                i += 1
                v = (v << 6) | (blob[i] & 0x3F)
                if blob[i] & 0x80:
                    break
            out.append(signed(v & 0xFFFFFFFF))
        i += 1
    return out


def bundled_index(model, txd, texture):
    rows = re.findall(r'\{ (-?\d+), "([^"]*)", "([^"]*)" \}', BUNDLED.read_text())
    for i, (m, t, x) in enumerate(rows):
        if i and int(m) == model and t.lower() == txd.lower() and x.lower() == texture.lower():
            return i
    raise KeyError((model, txd, texture))


class DecompressTests(unittest.TestCase):
    def test_reads_texture_studios_own_bytes(self):
        # DB::CompressArray of { 3, -5, 0xFF808080 }: one byte, one negative
        # byte, and six bytes (2 bits, then 5 groups of 6) for the colour.
        blob = bytes([0x80, 0x80, 0x80, 0x8C, 0x83, 0xC5,
                      0x43, 0x7F, 0x60, 0x48, 0x42, 0xC0])
        self.assertEqual(decompress(blob), [3, -5, signed(0xFF808080)])


@unittest.skipUnless(GAME_DIR and BINARY and HAVE_DISPLAY,
                     'set HAUMEA_GAME_DIR and build the editor to run')
class TStudioExportTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        tmp = Path(cls.tmp.name)
        cls.db = tmp / 'tstudio_export.db'
        cls.back = tmp / 'back.pwn'
        result = subprocess.run([BINARY, '--game', GAME_DIR, '--pawn-roundtrip', str(MAP), str(cls.db),
                                 str(cls.db), str(cls.back)],
                                capture_output=True, text=True, timeout=600, env=editor_env(str(tmp)))
        cls.output = result.stdout + result.stderr
        assert cls.db.exists(), cls.output[-3000:]
        con = sqlite3.connect(cls.db)
        cls.tables = {name: [c[1] for c in con.execute('PRAGMA table_info(`%s`)' % name)]
                      for (name,) in con.execute("SELECT name FROM sqlite_master WHERE type='table'")}
        cls.rows = {name: con.execute('SELECT * FROM `%s`' % name).fetchall() for name in COLUMNS}
        con.close()

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_tables_are_texture_studios(self):
        self.assertEqual(self.tables, COLUMNS)

    def test_report(self):
        line = next(l for l in self.output.splitlines() if l.startswith('tstudio-export:'))
        self.assertIn(': 3 object(s), 1 vehicle(s), 1 removal(s)', line)
        self.assertIn('left out: 1 texture(s), 1 text slot(s), 1 other element(s), 0 over limits', line)

    def test_settings(self):
        (row,) = self.rows['Settings']
        self.assertEqual(row[0], 0x00010904)	# 1.9d: Texture Studio runs no upgrades on it
        self.assertEqual(row[2], 'Haumea')
        self.assertEqual(row[6:], (-1, -1))

    def test_objects(self):
        objects = self.rows['Objects']
        self.assertEqual([r[0] for r in objects], [0, 1, 2])
        self.assertEqual([r[1] for r in objects], [19353, 1271, 1634])
        wall, box, ramp = objects
        self.assertEqual(wall[2:5], (2000.0, -3000.0, 5.0))
        self.assertAlmostEqual(wall[7], 90.0, places=3)
        self.assertAlmostEqual(abs(ramp[7]), 180.0, places=3)
        self.assertEqual((wall[21], box[21], ramp[21]), (300.0, 300.0, 150.0))

    def test_textures_and_colours(self):
        wall = self.rows['Objects'][0]
        textures, colours = decompress(wall[8]), decompress(wall[9])
        self.assertEqual(len(textures), 16)
        self.assertEqual(len(colours), 16)
        self.assertEqual(textures[:3], [bundled_index(10101, '2notherbuildsfe', 'ferry_build14'), 0, 0])
        # Slot 2's texture isn't in Texture Studio's list: the whole slot is left out.
        self.assertEqual(colours[:3], [signed(0xFF808080), signed(0xFFFF0000), 0])
        self.assertEqual(textures[3:] + colours[3:], [0] * 26)

    def test_text(self):
        wall, box, ramp = self.rows['Objects']
        self.assertEqual((wall[10], box[10], ramp[10]), (0, 1, 0))
        self.assertEqual(box[18], 'Hello\\nWorld')	# Texture Studio's FixText makes it a line break
        self.assertEqual(box[11], 0)	# Arial
        self.assertEqual(box[12], 8)	# FontSizes[8] is OBJECT_MATERIAL_SIZE_256x128
        self.assertEqual(box[13:18], (1, -1, signed(0xFF000000), 1, 24))
        # Material 1's text has no place in Texture Studio, nor a texture there.
        self.assertEqual(decompress(box[8]), [0] * 16)

    def test_groups_and_notes(self):
        wall, box, ramp = self.rows['Objects']
        self.assertEqual((wall[19], box[19], ramp[19]), (3, 1, 0))
        self.assertEqual((wall[20], box[20], ramp[20]), ('north wall', '', ''))

    def test_vehicle(self):
        (car,) = self.rows['Vehicles']
        self.assertEqual(car[:5], (0, 411, 1, 2, 1))
        self.assertEqual(car[5:8], (2050.0, -3000.0, 5.0))
        self.assertAlmostEqual(car[8], 90.0, places=3)
        components = decompress(car[9])
        self.assertEqual(len(components), 14)
        self.assertIn(1010, components)
        self.assertEqual(decompress(car[10]), [-1] * 30)
        for column in car[11:17]:
            self.assertEqual(decompress(column), [0] * 30)
        self.assertEqual(car[17], 0)

    def test_area_removal(self):
        self.assertEqual(self.rows['RemovedBuildings'], [(-1, 2100.0, -3100.0, 10.0, 25.0)])

    def test_imports_again(self):
        self.assertTrue(self.back.exists(), self.output[-3000:])
        back = self.back.read_text(errors='replace')
        self.assertIn('"2notherbuildsfe", "ferry_build14", 0xFF808080', back)
        self.assertIn('"none", "none", 0xFFFF0000', back)
        self.assertIn('"Hello\\nWorld"', back)
        self.assertIn('411, 2050.0, -3000.0, 5.0', back)
        # Groups and notes live in the map's companion XML.
        xml = Path(str(self.back) + '.xml').read_text(errors='replace')
        self.assertIn('group="Group 3"', xml)
        self.assertIn('comment="north wall"', xml)
        self.assertIn('RemoveBuildingForPlayer(playerid, -1, 2100.0, -3100.0, 10.0, 25.0)', back)


if __name__ == '__main__':
    unittest.main()
