# SPDX-License-Identifier: GPL-2.0-or-later
"""QA helper for test_qa_cam*.py and test_qa_community*.py: plays a UI script
with files seeded in the editor's config folder and extra env vars."""
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from haumea_test_env import EditorTimeout, editor_env, run_editor
import test_ui_scripts as ui

DEFAULT_SETTINGS = ('settings_version 13\nshow_browser_window 0\nshow_instance_window 0\n'
                    'show_map_objects_window 0\ncamera_hint_done 1\n')


def available():
    return bool(ui.BINARY and ui.XVFB)


def run(script, config_files=None, env_extra=None, work=None, settings=DEFAULT_SETTINGS, timeout=None,
        keep_settings=False):
    """Returns (CompletedProcess, work folder, config folder).
    config_files: {relative name: text} written into the config folder first.
    work: an earlier run's folder, for restarts; its savesettings.txt is rewritten unless keep_settings."""
    tmp, game = ui.shared()
    first = work is None
    if first:
        work = tempfile.mkdtemp(dir=tmp, prefix='qa-')
        env = editor_env(work, virtual_display=True)
        config_home = env['XDG_CONFIG_HOME']
        Path(work, 'config_home').write_text(config_home)
    else:
        env = editor_env(work, virtual_display=True)
        config_home = Path(work, 'config_home').read_text()
        env['XDG_CONFIG_HOME'] = env['APPDATA'] = config_home
    config = Path(config_home, 'haumea')
    config.mkdir(parents=True, exist_ok=True)
    if settings is not None and (first or not keep_settings):
        (config / 'savesettings.txt').write_text(settings)
    for name, text in (config_files or {}).items():
        p = config / name
        p.parent.mkdir(parents=True, exist_ok=True)
        if isinstance(text, bytes):
            p.write_bytes(text)
        else:
            p.write_text(text)
    if not Path(work, 'fixtures').exists():
        shutil.copytree(ui.UI / 'fixtures', Path(work, 'fixtures'))
    env['UI_FIXTURES'] = str(Path(work, 'fixtures'))
    server = Path(work, 'server')
    (server / 'gamemodes').mkdir(parents=True, exist_ok=True)
    (server / 'models').mkdir(exist_ok=True)
    env['SERVER'] = str(server)
    env['WORK'] = str(work)
    env.update(env_extra or {})
    script_path = Path(work, 'qa_script.uis')
    script_path.write_text(script)
    args = [ui.BINARY, '--game', game, '--workspace', str(server), '--ui-script', str(script_path)]
    xvfb, env['DISPLAY'] = ui.start_xvfb()
    env.pop('XAUTHORITY', None)
    try:
        result = run_editor(args, cwd=work, env=env, timeout=timeout or 600)
    except EditorTimeout as error:
        result = subprocess.CompletedProcess(args, -9, str(error), '')
    finally:
        xvfb.terminate()
        try:
            xvfb.wait(10)
        except subprocess.TimeoutExpired:
            xvfb.kill()
            xvfb.wait()
    return result, Path(work), config


def tail(result, n=60):
    return '\n'.join((result.stdout or '').splitlines()[-n:])
