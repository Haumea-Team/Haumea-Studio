# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the editor from tests with a private config folder, never the user's.

On Linux it only starts inside run_all.sh's Xvfb (HAUMEA_TEST_XVFB=1) or one
the test starts itself (virtual_display=True), never on the real display."""
import os
import sys
import tempfile


NO_WAYLAND = {'WAYLAND_DISPLAY': '/nonexistent/haumea-test', 'XDG_SESSION_TYPE': 'x11'}

# llvmpipe starts a render thread per CPU per editor, hundreds with many editors:
# cap it at two (LP_NUM_THREADS), and always use llvmpipe so runs behave the same.
SOFTWARE_GL = {'MESA_GLTHREAD': 'false', 'GALLIUM_DRIVER': 'llvmpipe'}


def check_virtual_display():
    """Raise unless a new editor would open on a virtual display (DISPLAY decides; Wayland is off)."""
    if not sys.platform.startswith('linux') or os.environ.get('HAUMEA_TEST_XVFB') == '1':
        return
    if os.environ.get('DISPLAY'):
        raise RuntimeError("refusing to open the editor on the real display: run the tests through "
                           "tools/haumea/tests/run_all.sh, which starts its own Xvfb, or under "
                           "xvfb-run with HAUMEA_TEST_XVFB=1")


def editor_env(scratch, virtual_display=False):
    """virtual_display: the caller starts the editor in its own Xvfb (xvfb-run)."""
    if not virtual_display:
        check_virtual_display()
    config = tempfile.mkdtemp(prefix='haumea-config-', dir=scratch)
    env = dict(os.environ)
    # GLFW prefers Wayland even inside xvfb-run, and with WAYLAND_DISPLAY unset
    # libwayland tries the session's default socket: point it nowhere.
    env.update(NO_WAYLAND)
    env.pop('WAYLAND_SOCKET', None)
    # The desktop's sockets live in the session runtime folder.
    env['XDG_RUNTIME_DIR'] = tempfile.mkdtemp(prefix='haumea-runtime-', dir=scratch)	# 0700
    env['XDG_CONFIG_HOME'] = config
    env['APPDATA'] = config
    # Never migrate the user's old <GTA>/haumea_data.
    env['HAUMEA_NO_MIGRATE'] = '1'
    env['HAUMEA_USER_FONTS_DIR'] = os.path.join(config, 'fonts')
    env.update(SOFTWARE_GL)
    env.setdefault('LP_NUM_THREADS', '2')
    env['HAUMEA_NO_UPDATE'] = '1'
    env['HAUMEA_NO_DISCORD'] = '1'
    # The telemetry test sets HAUMEA_TELEMETRY_URL and drops this.
    env['HAUMEA_NO_TELEMETRY'] = '1'
    # A crashing test keeps its report in its own config.
    env['HAUMEA_NO_REPORTS'] = '1'
    if sys.platform == 'darwin':
        env['HOME'] = config
    return env


# The real game takes minutes to load when many editors load it at once, so those
# editors share a few machine-wide slots; every editor gets a hard timeout.

import contextlib
import fcntl
import signal
import subprocess
import time
from pathlib import Path

REAL_GAME_TIMEOUT = 300
FIXTURE_TIMEOUT = 120


def is_real_game(game_dir):
    return bool(game_dir) and not Path(game_dir, 'data', 'maps', 'fixture.ide').is_file()


def real_game_slots():
    try:
        return max(1, int(os.environ.get('HAUMEA_REALGAME_SLOTS', '4')))
    except ValueError:
        return 4


@contextlib.contextmanager
def game_slot(game_dir):
    """Holds a real-game slot (/tmp/ariane-realgame-N.lock) for the block; no-op for the fixture."""
    if not is_real_game(game_dir) or sys.platform == 'win32':
        yield
        return
    while True:
        for n in range(1, real_game_slots() + 1):
            handle = open(f'/tmp/ariane-realgame-{n}.lock', 'a')
            try:
                fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except OSError:
                handle.close()
                continue
            try:
                yield
            finally:
                handle.close()
            return
        time.sleep(1)


class EditorTimeout(AssertionError):
    pass


def run_editor(args, *, timeout=None, stdout=None, **kwargs):
    """subprocess.run for an editor, in a real-game slot if needed and killed after
    timeout seconds (not counting the slot wait), raising EditorTimeout with the output's
    tail. stdout: a file to write to, else stdout and stderr are captured in .stdout."""
    args = [str(a) for a in args]
    env = kwargs.get('env') or os.environ
    game_dir = args[args.index('--game') + 1] if '--game' in args else env.get('HAUMEA_GAME_DIR', '')
    kwargs.pop('capture_output', None)
    if timeout is None:
        timeout = REAL_GAME_TIMEOUT if is_real_game(game_dir) else FIXTURE_TIMEOUT
    capture = stdout is None
    kwargs.setdefault('text', True)
    with game_slot(game_dir):
        process = subprocess.Popen(args, stdout=subprocess.PIPE if capture else stdout,
                                   stderr=subprocess.STDOUT if capture or stdout else None,
                                   start_new_session=True, **kwargs)
        try:
            out, _ = process.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            with contextlib.suppress(OSError):
                os.killpg(process.pid, signal.SIGKILL)
            out, _ = process.communicate()
            if not capture:
                with contextlib.suppress(OSError, AttributeError):
                    stdout.flush()
                    out = Path(stdout.name).read_text(errors='replace')
            tail = '\n'.join((out or '').splitlines()[-15:])
            raise EditorTimeout(f'editor killed after {timeout} s: {" ".join(map(str, args[:6]))}...\n'
                                f'last output:\n{tail}') from None
    return subprocess.CompletedProcess(args, process.returncode, out if capture else None, '' if capture else None)
