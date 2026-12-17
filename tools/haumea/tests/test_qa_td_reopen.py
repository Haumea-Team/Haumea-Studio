# SPDX-License-Identifier: GPL-2.0-or-later
"""A textdraw file is never opened as a map, and TextDraw mode reopens the last one once.

Each test launches the editor several times with one config folder, one UI script per launch."""
from pathlib import Path
import os
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from haumea_test_env import EditorTimeout, editor_env, run_editor
from test_ui_scripts import BINARY, XVFB, UI, shared, start_xvfb


TD_MODE = """click_item '*' '##editor'
wait 2
click_item '*' 'TextDraws'
wait 10
"""
MAP_MODE = """click_item '*' '##editor'
wait 2
click_item '*' 'Map'
wait 5
"""
# Saves one textdraw as $TD (no dialog: Enter saves).
SAVE_ONE_AS = """click_item 'TextDraws' 'Text'
wait 5
click_item 'TextDraws' 'td_file_options'
wait 3
click_item '*' 'Save As...'
wait 5
set_item '*' '###Path' "$TD"
wait 10
"""


class Session:
    """One work folder and config shared by several launches."""

    def __init__(self, test):
        self.test = test
        tmp, self.game = shared()
        self.work = Path(tempfile.mkdtemp(dir=tmp))
        self.env = editor_env(str(self.work), virtual_display=True)
        self.config = Path(self.env['XDG_CONFIG_HOME'], 'haumea')
        self.config.mkdir(parents=True, exist_ok=True)
        self.settings = self.config / 'savesettings.txt'
        self.settings.write_text('settings_version 13\nshow_browser_window 0\nshow_instance_window 0\n'
                                 'show_map_objects_window 0\n')
        shutil.copytree(UI / 'fixtures', self.work / 'fixtures')
        self.fixtures = self.work / 'fixtures'
        self.server = self.work / 'server'
        (self.server / 'gamemodes').mkdir(parents=True)
        (self.server / 'models').mkdir()
        self.env['UI_FIXTURES'] = str(self.fixtures)
        self.env['TD'] = str(self.fixtures / 'qa_reopen_td.pwn')
        self.env['TD2'] = str(self.fixtures / 'qa_reopen_td2.pwn')
        self.env['MAP'] = str(self.fixtures / 'ui_map.pwn')
        self.runs = 0

    def run(self, script, args=(), env=None, expect_ok=True):
        self.runs += 1
        path = self.work / f'run{self.runs}.uis'
        path.write_text(script)
        full = dict(self.env, **(env or {}))
        xvfb, full['DISPLAY'] = start_xvfb()
        full.pop('XAUTHORITY', None)
        try:
            result = run_editor([BINARY, '--game', self.game, '--workspace', str(self.server),
                                 '--ui-script', str(path), *args], cwd=str(self.work), env=full, timeout=300)
        except EditorTimeout as error:
            result = subprocess.CompletedProcess([], -9, str(error), '')
        finally:
            xvfb.terminate()
            try:
                xvfb.wait(10)
            except subprocess.TimeoutExpired:
                xvfb.kill()
                xvfb.wait()
        log = '\n'.join(line for line in result.stdout.splitlines() if line.startswith('[ui-script]'))
        if expect_ok:
            self.test.assertEqual(result.returncode, 0, f'launch {self.runs}:\n' +
                                  (log or result.stdout[-3000:] + result.stderr[-2000:]))
        return result.returncode, log

    def recent_maps(self):
        return [line for line in self.settings.read_text().splitlines() if line.startswith('recent_map ')]

    def save_textdraw_files(self):
        """$TD2 (two textdraws) then $TD (one), so $TD is the most recent."""
        self.run(TD_MODE + """click_item 'TextDraws' 'Text'
wait 5
click_item 'TextDraws' 'Text'
wait 5
click_item 'TextDraws' 'td_file_options'
wait 3
click_item '*' 'Save As...'
wait 5
set_item '*' '###Path' "$TD2"
wait 10
assert toast_contains "Saved qa_reopen_td2.pwn"
click_item 'TextDraws' 'td_new'
wait 5
""" + SAVE_ONE_AS + """assert toast_contains "Saved qa_reopen_td.pwn"
""")
        self.test.assertTrue(Path(self.env['TD']).is_file())
        self.test.assertIn('recent_textdraws', self.settings.read_text())


@unittest.skipUnless(BINARY and XVFB, 'needs the editor and Xvfb')
class TextDrawFileReopenTests(unittest.TestCase):
    def test_textdraw_mode_reopens_the_last_file(self):
        s = Session(self)
        s.save_textdraw_files()
        s.run(TD_MODE + """assert textdraws == 1
assert toast_contains "Opened qa_reopen_td.pwn"
assert objects == 0
""")

    def test_no_reopen_when_the_last_file_is_gone(self):
        s = Session(self)
        s.save_textdraw_files()
        os.remove(s.env['TD'])
        s.run(TD_MODE + """assert textdraws == 0
assert item '*' 'td_open'
""")

    def test_no_reopen_when_the_last_file_is_no_textdraw_file(self):
        s = Session(self)
        s.save_textdraw_files()
        shutil.copy(s.env['MAP'], s.env['TD'])
        os.remove(s.env['TD'] + '.xml')
        s.run(TD_MODE + """assert textdraws == 0
assert file_contains "$TD" "CreateObject(19353"
""")

    def test_reopen_only_the_first_time(self):
        # After New, re-entering the mode must not reopen the last file.
        s = Session(self)
        s.save_textdraw_files()
        s.run(TD_MODE + """assert textdraws == 1
click_item 'TextDraws' 'td_new'
wait 5
assert textdraws == 0
""" + MAP_MODE + TD_MODE + """assert textdraws == 0
""")

    def test_open_argument_opens_textdraws_in_their_editor(self):
        s = Session(self)
        s.save_textdraw_files()
        # The named file, not the last one ($TD).
        s.run("""wait 20
assert item '*' 'td_open'
assert textdraws == 2
assert toast_contains "Opened qa_reopen_td2.pwn"
assert objects == 0
assert pawn_lacks "TextDrawCreate("
""", args=['--open', s.env['TD2']])
        self.assertFalse(any('qa_reopen_td2' in line for line in s.recent_maps()), s.recent_maps())

    def test_reopen_last_map_skips_a_textdraw_file(self):
        s = Session(self)
        s.save_textdraw_files()
        # Older versions put textdraw files in the recent maps.
        text = s.settings.read_text()
        text = '\n'.join(l for l in text.splitlines() if not l.startswith('recent_map '))
        text += f'\nrecent_map "{s.env["TD"]}"\nrecent_map "{s.env["MAP"]}"\nreopen_last_map 1\n'
        s.settings.write_text(text)
        s.run("""wait 20
assert objects == 4
assert toast_contains "Opened ui_map.pwn"
assert pawn_lacks "TextDrawCreate("
""")
        self.assertFalse(any('qa_reopen_td' in line for line in s.recent_maps()), s.recent_maps())
        self.assertTrue(any('ui_map.pwn' in line for line in s.recent_maps()), s.recent_maps())

    def test_open_recent_map_entry_that_is_a_textdraw_file(self):
        s = Session(self)
        s.save_textdraw_files()
        text = s.settings.read_text()
        text = '\n'.join(l for l in text.splitlines() if not l.startswith('recent_map ') and
                         not l.startswith('reopen_last_map'))
        text += f'\nrecent_map "{s.env["TD2"]}"\nrecent_map "{s.env["MAP"]}"\nreopen_last_map 0\n'
        s.settings.write_text(text)
        # With an unsaved map change: no Unsaved changes prompt, the map stays.
        s.run("""open "$MAP"
wait 5
click_object model=1634
wait 3
key Delete
wait 5
assert objects == 3
click_item '*' 'File'
wait 3
click_item '*' 'Open Recent'
wait 3
click_item '*' 'qa_reopen_td2.pwn'
wait 10
assert no_window "Unsaved changes"
assert item '*' 'td_open'
assert textdraws == 2
assert toast_contains "Opened qa_reopen_td2.pwn"
assert objects == 3
assert pawn_lacks "TextDrawCreate("
""")
        self.assertFalse(any('qa_reopen_td2' in line for line in s.recent_maps()), s.recent_maps())

    def test_open_map_dialog_picking_a_textdraw_file(self):
        # A fake zenity stands in for the file dialog.
        s = Session(self)
        s.save_textdraw_files()
        bin_dir = s.work / 'fakebin'
        bin_dir.mkdir()
        zenity = bin_dir / 'zenity'
        zenity.write_text('#!/bin/sh\necho "$QA_PICK"\n')
        zenity.chmod(zenity.stat().st_mode | stat.S_IEXEC)
        env = {'PATH': f'{bin_dir}:{os.environ.get("PATH", "")}', 'QA_PICK': s.env['TD2']}
        s.run("""open "$MAP"
wait 5
click_item '*' 'File'
wait 3
click_item '*' 'Open Map...'
wait 20
assert item '*' 'td_open'
assert textdraws == 2
assert toast_contains "Opened qa_reopen_td2.pwn"
assert objects == 4
assert pawn_lacks "TextDrawCreate("
""", env=env)
        self.assertFalse(any('qa_reopen_td2' in line for line in s.recent_maps()), s.recent_maps())

    def test_start_screen_at_launch_lists_and_opens_a_textdraw_file(self):
        s = Session(self)
        s.save_textdraw_files()
        s.run("""wait 30
assert window "Welcome to Haumea Studio"
click_item 'Welcome to Haumea Studio' 'New workspace'
wait 3
set_item 'Welcome to Haumea Studio' '##parent' "."
wait 3
set_item 'Welcome to Haumea Studio' '##name' "fixtures"
wait 3
click_item 'Welcome to Haumea Studio' 'Create workspace'
wait 60
click_item 'Welcome to Haumea Studio' '##qa_reopen_td2.pwn'
click_item 'Welcome to Haumea Studio' '##qa_reopen_td2.pwn'
wait 10
assert no_window "Welcome to Haumea Studio"
assert item '*' 'td_open'
assert textdraws == 2
assert toast_contains "Opened qa_reopen_td2.pwn"
assert objects == 0
""", env={'HAUMEA_START_SCREEN': '1'})


if __name__ == '__main__':
    unittest.main()
