# SPDX-License-Identifier: GPL-2.0-or-later
"""QA: the Camera Path window's Pawn (camerapath.cpp).

One editor run (seeded camera_path.txt) saves the code for several paths: three
views with a cut, name edge cases, a 16+ character name, one view, many views.
Each is compiled in a minimal gamemode with open.mp's includes and SA-MP 0.3.7's
a_samp, and its arrays are checked against the views. With the toolchain's
open.mp server, the code runs with InterpolateCamera* wrapped to log each step
and its time, which must follow the views and their times.

Needs the editor and Xvfb (as test_ui_scripts) and the Pawn toolchain
(tests/pawn/fetch_toolchain.sh, PAWN_TOOLCHAIN)."""
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import qa_uirun  # noqa: E402
import test_ui_scripts as ui  # noqa: E402

HERE = Path(__file__).resolve().parent
TOOLCHAIN = Path(os.environ.get('PAWN_TOOLCHAIN') or HERE / 'pawn' / '.toolchain')
PAWNCC = TOOLCHAIN / 'bin' / 'pawncc'
OMP_INC = TOOLCHAIN / 'omp' / 'Server' / 'qawno' / 'include'
SAMP_INC = TOOLCHAIN / 'samp037'
SERVER = TOOLCHAIN / 'omp' / 'Server'

SEED = ('name intro\n'
        'key 1 2 3 4 5 6 1000 0\n'
        'key 10 20 30 40 50 60 2000 1\n'
        'key -1.5 2 3 4 5 6 500 0\n')

OPEN = '''open "$UI_FIXTURES/ui_floor.pwn"
click_item '*' 'Windows'
wait 3
click_item '*' 'Game tools'
wait 3
click_item '*' 'Camera Path'
wait 5
assert window 'Camera Path'
'''


def save(path):
    return f'''click_item 'Camera Path' 'Save .pwn...'
wait 3
set_item '*' '##camera_path_file' "{path}"
wait 2
click_item '*' 'Save'
wait 3
assert file_contains "{path}" "_Play(playerid)"
'''


def generation_script():
    s = OPEN
    # Copy Pawn: the clipboard has the code.
    s += '''click_item 'Camera Path' 'Copy Pawn'
wait 2
assert clipboard_contains "static const Cam_intro_Time[3] = { 1000, 2000, 0 };"
assert clipboard_contains "static const Cam_intro_Cut[3] = { 0, 1, 0 };"
assert toast_contains "copied"
'''
    # The default place: the workspace's gamemodes, camera_<name>.pwn.
    s += '''click_item 'Camera Path' 'Save .pwn...'
wait 3
click_item '*' 'Save'
wait 3
assert file_contains "$SERVER/gamemodes/camera_intro.pwn" "Cam_intro_Play(playerid)"
'''
    s += save('$WORK/a.pwn')
    # Name edge cases: spaces, punctuation and a leading digit.
    s += '''set_item 'Camera Path' 'Name' "9 lives-x!"
wait 3
'''
    s += save('$WORK/b.pwn')
    # Longer than 16 characters: cut to 16.
    s += '''set_item 'Camera Path' 'Name' "abcdefghijklmnopqrstuvwxyz"
wait 3
'''
    s += save('$WORK/c.pwn')
    # Underscore only.
    s += '''set_item 'Camera Path' 'Name' "_"
wait 3
'''
    s += save('$WORK/u.pwn')
    # One view: remove the second twice (the third moves up; it may be scrolled out).
    s += '''set_item 'Camera Path' 'Name' "one"
wait 3
click_item 'Camera Path' '##remove' 2
wait 3
click_item 'Camera Path' '##remove' 2
wait 3
'''
    s += save('$WORK/d.pwn')
    # Many views, the first with 750 ms and the second with a negative time.
    s += '''set_item 'Camera Path' 'Name' "many"
wait 3
'''
    for i in range(12):
        s += f'''camera {1000 + i * 10} {-500 - i * 5} {40 + i} {1010 + i * 10} {-490 - i * 5} {38 + i}
wait 3
click_item 'Camera Path' 'Add current view'
wait 3
'''
    s += '''set_item 'Camera Path' 'ms' "750" 1
wait 3
set_item 'Camera Path' 'ms' "-5" 2
wait 3
'''
    s += save('$WORK/e.pwn')
    s += 'assert file_contains "$UI_CONFIG_DIR/camera_path.txt" "name many"\n'
    return s


def compile_gm(folder, inc, target, prefix, flags=('-;+', '-(+')):
    folder.mkdir(parents=True, exist_ok=True)
    header = '#include <open.mp>' if target == 'omp' else '#include <a_samp>'
    include_dir = OMP_INC if target == 'omp' else SAMP_INC
    gm = folder / f'gm_{target}.pwn'
    shutil.copy(inc, folder / 'cam.inc')
    gm.write_text(f'''{header}
#include "cam.inc"

main() {{}}

public OnPlayerConnect(playerid)
{{
	{prefix}_Play(playerid);
	return 1;
}}

public OnPlayerDisconnect(playerid, reason)
{{
	{prefix}_Stop(playerid);
	return 1;
}}
''')
    run = subprocess.run([str(PAWNCC), gm.name, f'-o{gm.stem}.amx', '-d3', *flags, f'-i{include_dir}'],
                         cwd=folder, capture_output=True, text=True)
    out = run.stdout + run.stderr
    errors = [l for l in out.splitlines() if re.search(r': (fatal )?error \d+', l)]
    warnings = [l for l in out.splitlines() if re.search(r': warning \d+', l)]
    return (folder / f'{gm.stem}.amx').exists() and not errors, errors, warnings, out


def array(code, name):
    m = re.search(r'static const (?:Float:)?' + re.escape(name) + r'\[(\d+)\](?:\[3\])? = \{(.*?)\};', code, re.S)
    assert m, f'{name} not in the code'
    nums = [float(x) for x in re.findall(r'-?\d+(?:\.\d+)?', m.group(2))]
    return int(m.group(1)), nums


@unittest.skipUnless(qa_uirun.available() and PAWNCC.exists(), 'needs the editor, Xvfb and the Pawn toolchain')
class CameraPathPawnTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        result, work, config = qa_uirun.run(generation_script(), {'camera_path.txt': SEED})
        cls.result, cls.work, cls.config = result, work, config
        cls.log = qa_uirun.tail(result, 80)
        cls.files = {n: (work / f'{n}.pwn') for n in 'abcdue'}

    @classmethod
    def tearDownClass(cls):
        with ui._shared_lock:
            if ui._shared:
                shutil.rmtree(ui._shared['tmp'], ignore_errors=True)
                ui._shared.clear()

    def code(self, n):
        p = self.files[n]
        self.assertTrue(p.exists(), f'{p} not saved:\n{self.log}')
        return p.read_text()

    def test_script_passes(self):
        self.assertEqual(self.result.returncode, 0, self.log)

    def test_names(self):
        self.assertIn('Cam_intro_Play(playerid)', self.code('a'))
        # "9 lives-x!" -> letters/digits/_ kept, a leading digit gets a "p".
        self.assertIn('stock Cam_p9livesx_Play(playerid)', self.code('b'))
        # At most 16 characters.
        self.assertIn('stock Cam_abcdefghijklmnop_Play(playerid)', self.code('c'))
        self.assertIn('stock Cam___Play(playerid)', self.code('u'))
        self.assertIn('stock Cam_one_Play(playerid)', self.code('d'))
        self.assertIn('stock Cam_many_Play(playerid)', self.code('e'))

    def test_arrays_follow_the_views(self):
        code = self.code('a')
        n, pos = array(code, 'Cam_intro_Pos')
        self.assertEqual((n, pos), (3, [1, 2, 3, 10, 20, 30, -1.5, 2, 3]))
        n, look = array(code, 'Cam_intro_Look')
        self.assertEqual((n, look), (3, [4, 5, 6, 40, 50, 60, 4, 5, 6]))
        self.assertEqual(array(code, 'Cam_intro_Time'), (3, [1000, 2000, 0]))
        self.assertEqual(array(code, 'Cam_intro_Cut'), (3, [0, 1, 0]))
        # One view: no move at all, Play only sets it.
        code = self.code('d')
        self.assertEqual(array(code, 'Cam_one_Pos'), (1, [1, 2, 3]))
        self.assertEqual(array(code, 'Cam_one_Time'), (1, [0]))
        # Thirteen views; 750 ms for the first, a negative time is 0 and written as 1.
        code = self.code('e')
        n, pos = array(code, 'Cam_many_Pos')
        self.assertEqual(n, 13)
        self.assertEqual(pos[3:6], [1000, -500, 40])
        self.assertEqual(pos[-3:], [1110, -555, 51])
        n, times = array(code, 'Cam_many_Time')
        self.assertEqual(times[:3], [750, 1, 3000])
        self.assertEqual(times[-1], 0)

    def test_logic_shape(self):
        code = self.code('a')
        # From view i to i+1 over Time[i], then a timer of Time[i] for the next.
        self.assertRegex(code, r'InterpolateCameraPos\(playerid, Cam_intro_Pos\[i\]\[0\], Cam_intro_Pos\[i\]\[1\], '
                         r'Cam_intro_Pos\[i\]\[2\],\s+Cam_intro_Pos\[i \+ 1\]\[0\], Cam_intro_Pos\[i \+ 1\]\[1\], '
                         r'Cam_intro_Pos\[i \+ 1\]\[2\], Cam_intro_Time\[i\], ')
        self.assertIn('SetTimerEx("Cam_intro_Next", Cam_intro_Time[i], false, "i", playerid)', code)
        self.assertIn('KillTimer(Cam_intro_Timer[playerid])', code)
        self.assertIn('SetPlayerCameraPos(playerid, Cam_intro_Pos[0][0], Cam_intro_Pos[0][1], Cam_intro_Pos[0][2]);', code)

    def test_compiles_without_errors(self):
        prefixes = {'a': 'Cam_intro', 'b': 'Cam_p9livesx', 'c': 'Cam_abcdefghijklmnop', 'u': 'Cam__',
                    'd': 'Cam_one', 'e': 'Cam_many'}
        for n, prefix in prefixes.items():
            for target in ('omp', 'samp'):
                with self.subTest(path=n, target=target):
                    ok, errors, _, out = compile_gm(self.work / f'cc_{n}_{target}', self.files[n], target, prefix)
                    self.assertTrue(ok, out)

    def test_compiles_with_default_compiler_options(self):
        for target in ('omp', 'samp'):
            ok, _, _, out = compile_gm(self.work / f'cc_default_{target}', self.files['a'], target, 'Cam_intro', flags=())
            self.assertTrue(ok, out)

    def test_samp_includes_no_warnings(self):
        for n, prefix in (('a', 'Cam_intro'), ('d', 'Cam_one'), ('e', 'Cam_many')):
            _, _, warnings, _ = compile_gm(self.work / f'cw_{n}_samp', self.files[n], 'samp', prefix)
            self.assertEqual(warnings, [])

    def test_openmp_includes_no_warnings(self):
        _, _, warnings, _ = compile_gm(self.work / 'cw_a_omp', self.files['a'], 'omp', 'Cam_intro')
        self.assertEqual(warnings, [])

    def test_inline_mode_would_compile_cleanly(self):
        # The suggested fix: the ternary as the argument itself (no untagged variable).
        code = self.code('a').replace('\tnew mode = Cam_intro_Cut[i] ? CAMERA_CUT : CAMERA_MOVE;\n', '')
        code = code.replace(', mode);', ', Cam_intro_Cut[i] ? CAMERA_CUT : CAMERA_MOVE);')
        fixed = self.work / 'fixed.pwn'
        fixed.write_text(code)
        for target in ('omp', 'samp'):
            ok, _, warnings, out = compile_gm(self.work / f'fix_{target}', fixed, target, 'Cam_intro')
            self.assertTrue(ok, out)
            self.assertEqual(warnings, [], out)

    def test_two_paths_in_one_gamemode(self):
        # Two saved paths with different names live side by side.
        folder = self.work / 'two'
        folder.mkdir()
        shutil.copy(self.files['a'], folder / 'a.inc')
        shutil.copy(self.files['e'], folder / 'e.inc')
        (folder / 'gm.pwn').write_text('#include <open.mp>\n#include "a.inc"\n#include "e.inc"\nmain() {}\n'
                                       'public OnPlayerConnect(playerid) { Cam_intro_Play(playerid); Cam_many_Play(playerid); return 1; }\n')
        run = subprocess.run([str(PAWNCC), 'gm.pwn', '-ogm.amx', f'-i{OMP_INC}'], cwd=folder, capture_output=True, text=True)
        self.assertNotRegex(run.stdout + run.stderr, r'error \d+')

    @unittest.skipUnless((SERVER / 'omp-server').exists(), "needs the toolchain's open.mp server")
    def test_runs_on_the_server(self):
        log = run_on_server(self.work / 'srv', self.files['a'], 'Cam_intro')
        steps = [l.split('[cam] ', 1)[1] for l in log if '[cam] ' in l]
        self.assertTrue(any(s.startswith('done') for s in steps), '\n'.join(log[-40:]))
        calls = [s for s in steps if s.startswith(('pos', 'look', 'setpos', 'setlook')) and s.split()[1] == '0']
        p1 = [s for s in steps if s.startswith(('pos', 'look', 'setpos', 'setlook')) and s.split()[1] == '1']
        # Play: the first view, then 0 -> 1 over 1000 ms (glide), then at 1000 ms a
        # jump cut to view 2, held for 2000 ms.
        self.assertRegex(calls[0], r'^setpos 0 1\.00 2\.00 3\.00 @\d+$')
        self.assertEqual(calls[1], 'setlook 0 4.00 5.00 6.00')
        self.assertRegex(calls[2], r'^pos 0 1\.00 2\.00 3\.00 -> 10\.00 20\.00 30\.00 1000 1 @\d+$')
        self.assertRegex(calls[3], r'^look 0 4\.00 5\.00 6\.00 -> 40\.00 50\.00 60\.00 1000 1 @\d+$')
        self.assertRegex(calls[4], r'^setpos 0 -1\.50 2\.00 3\.00 @\d+$')
        self.assertEqual(calls[5], 'setlook 0 4.00 5.00 6.00')
        # Player 1 is stopped after 300 ms: it never gets the second step.
        self.assertEqual(len([c for c in p1 if c.startswith('pos')]), 1, p1)
        self.assertEqual(len(calls), 6, calls)
        t = [int(calls[i].rsplit('@', 1)[1]) for i in (2, 4)]
        self.assertGreaterEqual(t[1] - t[0], 950)
        self.assertLess(t[1] - t[0], 1400)
        self.assertFalse([l for l in log if '[Error]' in l or '[Warning]' in l])


HOOKS = r'''
new QA_start;
stock QA_ICP(playerid, Float:fx, Float:fy, Float:fz, Float:tx, Float:ty, Float:tz, time, CAM_MOVE:cut = CAMERA_CUT)
	printf("[cam] pos %d %.2f %.2f %.2f -> %.2f %.2f %.2f %d %d @%d", playerid, fx, fy, fz, tx, ty, tz, time, _:cut, GetTickCount() - QA_start);
stock QA_ICL(playerid, Float:fx, Float:fy, Float:fz, Float:tx, Float:ty, Float:tz, time, CAM_MOVE:cut = CAMERA_CUT)
	printf("[cam] look %d %.2f %.2f %.2f -> %.2f %.2f %.2f %d %d @%d", playerid, fx, fy, fz, tx, ty, tz, time, _:cut, GetTickCount() - QA_start);
stock QA_SCP(playerid, Float:x, Float:y, Float:z)
	printf("[cam] setpos %d %.2f %.2f %.2f @%d", playerid, x, y, z, GetTickCount() - QA_start);
stock QA_SCL(playerid, Float:x, Float:y, Float:z, CAM_MOVE:cut = CAMERA_CUT)
{
	#pragma unused cut
	printf("[cam] setlook %d %.2f %.2f %.2f", playerid, x, y, z);
}
#define InterpolateCameraPos QA_ICP
#define InterpolateCameraLookAt QA_ICL
#define SetPlayerCameraPos QA_SCP
#define SetPlayerCameraLookAt QA_SCL
'''


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def run_on_server(folder, inc, prefix):
    folder.mkdir(parents=True)
    for item in ('omp-server', 'components'):
        (folder / item).symlink_to(SERVER / item)
    (folder / 'gamemodes').mkdir()
    (folder / 'scriptfiles').mkdir()
    shutil.copy(inc, folder / 'gamemodes' / 'cam.inc')
    (folder / 'gamemodes' / 'check.pwn').write_text('#include <open.mp>\n' + HOOKS + f'''
#include "cam.inc"

main() {{}}

forward QA_StopOne();
public QA_StopOne() {{ {prefix}_Stop(1); }}

forward QA_Done();
public QA_Done()
{{
	print("[cam] done");
	SendRconCommand("exit");
}}

public OnGameModeInit()
{{
	QA_start = GetTickCount();
	{prefix}_Play(0);
	{prefix}_Play(1);
	SetTimer("QA_StopOne", 300, false);
	SetTimer("QA_Done", 4500, false);
	return 1;
}}
''')
    port = free_port()
    config = {
        'announce': False, 'max_players': 10, 'name': 'qa cam',
        'artwork': {'enable': False, 'port': port, 'web_server_bind': '127.0.0.1'},
        'logging': {'enable': True, 'file': 'log.txt'},
        'network': {'port': port, 'bind': '127.0.0.1', 'public_addr': '127.0.0.1'},
        'pawn': {'legacy_plugins': [], 'main_scripts': ['check 1'], 'side_scripts': []},
        'rcon': {'enable': False, 'password': ''},
    }
    (folder / 'config.json').write_text(json.dumps(config))
    cc = subprocess.run([str(PAWNCC), 'check.pwn', '-ocheck.amx', f'-i{OMP_INC}', '-;+', '-(+'],
                        cwd=folder / 'gamemodes', capture_output=True, text=True)
    if not (folder / 'gamemodes' / 'check.amx').exists():
        return ['compile failed: ' + cc.stdout + cc.stderr]
    try:
        subprocess.run(['./omp-server'], cwd=folder, capture_output=True, text=True, timeout=60)
    except subprocess.TimeoutExpired:
        pass
    log = folder / 'log.txt'
    return log.read_text(errors='replace').splitlines() if log.exists() else []


if __name__ == '__main__':
    unittest.main()
