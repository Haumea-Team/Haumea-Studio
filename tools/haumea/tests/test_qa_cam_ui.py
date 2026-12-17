# SPDX-License-Identifier: GPL-2.0-or-later
"""QA: the Camera Path window in the editor (camerapath.cpp): looking through a
view, Preview (linear moves, a cut jumps), Stop, reorder, replace, the time,
persistence in camera_path.txt across a restart, and the saved name.
Also the one-time camera hint's setting across a restart (gui.cpp).

Needs the editor and Xvfb, as test_ui_scripts."""
import re
import shutil
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import qa_uirun  # noqa: E402
import test_ui_scripts as ui  # noqa: E402

OPEN = '''open "$UI_FIXTURES/ui_floor.pwn"
click_item '*' 'Windows'
wait 3
click_item '*' 'Game tools'
wait 3
click_item '*' 'Camera Path'
wait 5
assert window 'Camera Path'
'''

# Three views: east 300 m in 1.5 s (move), then a cut north 300 m, held 1.5 s.
SEED = ('name intro\n'
        'key 0 0 100 0 10 100 1500 0\n'
        'key 300 0 100 300 10 100 1500 1\n'
        'key 300 300 100 300 310 100 3000 0\n')


def keys(config):
    text = (config / 'camera_path.txt').read_text()
    out = []
    for line in text.splitlines():
        if line.startswith('key '):
            v = line.split()[1:]
            out.append(([float(x) for x in v[:6]], int(v[6]), int(v[7])))
    return text, out


@unittest.skipUnless(qa_uirun.available(), 'needs the editor and Xvfb')
class CameraPathUiTests(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        with ui._shared_lock:
            if ui._shared:
                shutil.rmtree(ui._shared['tmp'], ignore_errors=True)
                ui._shared.clear()

    def play(self, script, files=None, work=None, settings=qa_uirun.DEFAULT_SETTINGS, keep_settings=False):
        result, work, config = qa_uirun.run(script, files, work=work, settings=settings, keep_settings=keep_settings)
        self.assertEqual(result.returncode, 0, qa_uirun.tail(result, 60))
        return work, config

    def test_look_through_preview_cut_and_stop(self):
        self.play(OPEN + '''
# A row: the 3D view looks through that view. Clicked in its # column: the
# middle of the row is the time field, which takes the click (rows 1 and 2
# are at y 311 and 373 in the 1280x800 window).
click_item 'Camera Path' '2'
wait 3
assert camera_position.x > 299.9
assert camera_position.y < 0.1
assert camera_target.y > 9.9
click_item 'Camera Path' '1'
wait 3
assert camera_position.x < 0.1
# Preview: a linear move east...
click_item 'Camera Path' 'Preview'
wait 2
assert item 'Camera Path' 'Stop'
wait_until camera_position.x > 30
assert camera_position.x < 280
assert camera_position.y < 0.01
assert camera_position.z > 99.9
assert camera_position.z < 100.1
# ...then the cut: the first frame north of 0 is already at the next view.
wait_until camera_position.y > 0.01
assert camera_position.y > 299.9
assert camera_position.x > 299.9
# It ends on the last view, and the button is Preview again.
wait_until item 'Camera Path' 'Preview'
assert camera_position.y > 299.9
assert camera_target.y > 309.9
# Stop: the camera stays where it is.
click_item 'Camera Path' '1'
wait 3
click_item 'Camera Path' 'Preview'
wait_until camera_position.x > 30
click_item 'Camera Path' 'Stop'
wait 2
mark_camera
wait 30
assert camera_moved < 0.001
assert item 'Camera Path' 'Preview'
''', {'camera_path.txt': SEED})

    def test_reorder_replace_time_and_restart(self):
        work, config = self.play(OPEN + '''
# Later: the first swaps with the second.
click_item 'Camera Path' '##later' 1
wait 3
click_item 'Camera Path' '1'
wait 3
assert camera_position.x > 299.9
# Replace the second with the current view.
camera 11 22 33 44 55 66
wait 3
click_item 'Camera Path' '##take' 2
wait 3
set_item 'Camera Path' 'ms' "1234" 1
wait 3
set_item 'Camera Path' 'Name' "my cam!"
wait 3
''', {'camera_path.txt': SEED})
        text, k = keys(config)
        self.assertIn('name mycam\n', text)
        self.assertEqual(len(k), 3)
        self.assertEqual(k[0], ([300, 0, 100, 300, 10, 100], 1234, 1))
        self.assertEqual([round(v) for v in k[1][0]], [11, 22, 33, 44, 55, 66])
        self.assertEqual(k[1][1:], (1500, 0))
        self.assertEqual(k[2][0], [300, 300, 100, 300, 310, 100])
        # After a restart: the same views and name, in the code too.
        self.play(OPEN + '''
assert item 'Camera Path' '3'
click_item 'Camera Path' 'Copy Pawn'
wait 2
assert clipboard_contains "static const Cam_mycam_Time[3] = { 1234, 1500, 0 };"
assert clipboard_contains "static const Cam_mycam_Cut[3] = { 1, 0, 0 };"
assert clipboard_contains "{ 11.0000, 22.0000, 33.0000 }"
''', work=work)

    def test_add_view_and_clear_list(self):
        work, config = self.play(OPEN + '''
camera 100 200 30 100 230 30
wait 3
click_item 'Camera Path' 'Add current view'
wait 3
assert toast_contains "View 1 added"
click_item 'Camera Path' 'Copy Pawn'
wait 2
assert clipboard_contains "Cam_intro_Play"
click_item 'Camera Path' '##remove' 1
wait 3
assert no_item 'Camera Path' '##remove'
''')
        text, k = keys(config)
        self.assertEqual(k, [])

    def test_name_from_file_is_sanitized(self):
        self.play(OPEN + '''
click_item 'Camera Path' 'Copy Pawn'
wait 2
assert clipboard_contains "Cam_p9badname_Play"
''', {'camera_path.txt': 'name 9bad-name\nkey 1 2 3 4 5 6 1000 0\nkey 1 2 4 4 5 6 1000 0\n'})

    def test_camera_hint_closed_stays_closed(self):
        settings = qa_uirun.DEFAULT_SETTINGS.replace('camera_hint_done 1\n', '')
        work, config = self.play('''open "$UI_FIXTURES/ui_floor.pwn"
wait 5
assert item '*' '##camera_hint_close'
click_item '*' '##camera_hint_close'
wait 3
assert no_item '*' '##camera_hint_close'
assert file_contains "$UI_CONFIG_DIR/savesettings.txt" "camera_hint_done 1"
''', settings=settings)
        self.play('''open "$UI_FIXTURES/ui_floor.pwn"
wait 10
assert no_item '*' '##camera_hint_close'
''', work=work, keep_settings=True)


if __name__ == '__main__':
    unittest.main()
