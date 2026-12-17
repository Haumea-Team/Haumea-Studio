# SPDX-License-Identifier: GPL-2.0-or-later
"""Namaka's mark: objects and vehicles flagged as Namaka's (namaka="true" in
the map's XML) are saved with each coordinate's millimetre digit set by a
keyed hash, and --namaka-check finds them. A plain map saves as before."""
import re
import subprocess
import unittest
from pathlib import Path

import qa_uirun

SAVE = """open "$UI_FIXTURES/ui_map.pwn"
wait 5
key Ctrl+S
wait 5
"""
CALLS = re.compile(r'\b(?:CreateDynamicObject|CreateObject|AddStaticVehicleEx|AddStaticVehicle|CreateVehicle)'
                   r'\(\s*-?\d+\s*,\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*([-\d.]+)')


def positions(pwn):
    return [tuple(float(v) for v in m.groups()) for m in CALLS.finditer(Path(pwn).read_text(errors='replace'))]


def check(pwn):
    out = subprocess.run([qa_uirun.ui.BINARY, '--namaka-check', str(pwn)], capture_output=True, text=True,
                         timeout=60).stdout
    m = re.search(r'(\d+) of (\d+) objects and vehicles carry', out)
    assert m, out
    return int(m.group(1)), int(m.group(2))


@unittest.skipUnless(qa_uirun.available(), 'needs the editor and Xvfb')
class NamakaMarkTests(unittest.TestCase):
    def test_marked_on_save_and_kept(self):
        original = positions(qa_uirun.ui.UI / 'fixtures' / 'ui_map.pwn')
        result, work, _ = qa_uirun.run(SAVE)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result))
        pwn, xml = work / 'fixtures' / 'ui_map.pwn', work / 'fixtures' / 'ui_map.pwn.xml'
        # Nothing of Namaka's: the same positions, and no more marks than chance.
        self.assertEqual(positions(pwn), original)
        marked, total = check(pwn)
        self.assertEqual(total, 4)
        self.assertLess(marked, total)

        # Every element flagged as Namaka's, then opened and saved again.
        text = xml.read_text()
        flagged = re.sub(r'<properties\b', '<properties namaka="true"', text)
        self.assertNotEqual(flagged, text)
        xml.write_text(flagged)
        result, work, _ = qa_uirun.run(SAVE, work=work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result))
        self.assertEqual(check(pwn), (total, total))
        self.assertIn('namaka="true"', xml.read_text())
        # Nothing moved more than a millimetre.
        for before, after in zip(original, positions(pwn)):
            for a, b in zip(before, after):
                self.assertLessEqual(abs(a - b), 0.0011)

        # The XML (flags and the editor's own positions) thrown away: the map
        # read back from the Pawn alone and saved again keeps the mark.
        xml.unlink()
        marked_file = pwn.read_text()
        result, work, _ = qa_uirun.run(SAVE, work=work)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result))
        self.assertEqual(check(pwn), (total, total))
        self.assertEqual(positions(pwn), positions_text(marked_file))


def positions_text(text):
    return [tuple(float(v) for v in m.groups()) for m in CALLS.finditer(text)]


if __name__ == '__main__':
    unittest.main()
