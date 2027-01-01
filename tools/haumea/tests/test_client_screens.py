# SPDX-License-Identifier: GPL-2.0-or-later
"""Client Screens (clientscreens.cpp): one editor run opens seeded dialogs,
menus, game text, messages and bubbles, edits one, and saves their Pawn, which
is checked and compiled with open.mp's and SA-MP 0.3.7's includes.

Needs the editor and Xvfb (as test_ui_scripts); compiling needs the Pawn
toolchain (tests/pawn/fetch_toolchain.sh, PAWN_TOOLCHAIN)."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import subprocess  # noqa: E402

import qa_uirun  # noqa: E402
import test_ui_scripts as ui  # noqa: E402
from test_qa_cam_pawn import OMP_INC, PAWNCC, SAMP_INC  # noqa: E402

RULES = '\\n'.join('Rule %d: be nice, café {FF0000}always{A9C4E4}, and have a lot of fun with the others.' % i
                   for i in range(1, 40))
SEED = r'''screen dialog
name shop
title {FFCC33}Shop
text Weapon\tPrice\n{33AA33}Desert "Eagle"\t$1500 100%\n\nRifle\\\t$1000\nEmpty\t\tcell
style 5
id 12
button1 Buy
button2 Close
screen dialog
name SHOP
title Rules
text ''' + RULES + r'''
style 0
id 99999999
button1 OK
screen menu
name cars
title Vehicles
columns 2
place 200 120 130 90
header1 Model
row 0 Infernus
row2 $90000
row 1 Bullet
row2 
row 0 Sultan
row2 $100
screen gametext
name hi
text ~y~Mission passed!~n~~g~Respect
gamestyle 0
screen gametext
name car
text Infernus
gamestyle 7
screen chat
name welcome
text Welcome to {FF9900}Haumea{FFFFFF}!\nType /help
colour FFFFFFFF
screen bubble
name afk
text This player went away from the keyboard and will be back in a while
colour FFCC33FF
unknown key is skipped
gamestyle 999
'''

SCRIPT = '''open "$UI_FIXTURES/ui_floor.pwn"
click_item '*' 'editor'
wait 3
click_item '*' 'Client Screens'
wait 5
assert item '*' 'client_screen_add_0'
click_item '*' 'SHOP2'
wait 3
click_item '*' 'cars'
wait 3
click_item '*' 'hi'
wait 3
click_item '*' 'car'
wait 3
click_item '*' 'welcome'
wait 3
click_item '*' 'afk'
wait 3
click_item '*' 'Copy Pawn'
wait 2
assert clipboard_contains "stock Bubble_afk_Show(playerid)"
shortcut delete
wait 2
assert no_item '*' 'afk'
shortcut undo
wait 2
assert item '*' 'afk'
click_item '*' 'client_screen_redo'
wait 2
assert no_item '*' 'afk'
click_item '*' 'client_screen_undo'
wait 2
assert item '*' 'afk'
click_item '*' 'afk'
wait 2
click_item '*' 'client_screen_duplicate'
wait 3
assert item '*' 'afk2'
set_item '*' 'Name' "9 lives!" 1 tab
wait 3
assert item '*' 's9lives'
click_item '*' 'client_screen_undo'
wait 2
assert item '*' 'afk2'
shortcut redo
wait 2
assert item '*' 's9lives'
click_item '*' 'client_screen_add_0'
wait 3
assert item '*' 'Button 2'
shortcut undo
wait 2
assert item '*' 's9lives'
click_item '*' 'client_screen_save'
wait 3
set_item '*' '##client_screens_file' "$WORK/all.pwn"
wait 2
click_item '*' 'Save'
wait 3
assert file_contains "$UI_CONFIG_DIR/client_screens.txt" "name s9lives"
click_item '*' 'editor'
wait 3
click_item '*' 'Map'
wait 5
assert no_item '*' 'client_screen_add_0'
'''


@unittest.skipUnless(qa_uirun.available(), 'needs the editor and Xvfb')
class ClientScreensTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        result, cls.work, cls.config = qa_uirun.run(SCRIPT, {'client_screens.txt': SEED})
        cls.returncode, cls.log = result.returncode, qa_uirun.tail(result, 60)
        saved = cls.work / 'all.pwn'
        cls.code = saved.read_bytes().decode('cp1252') if saved.exists() else ''

    @classmethod
    def tearDownClass(cls):
        ui.release_shared()

    def test_script_passes(self):
        self.assertEqual(self.returncode, 0, self.log)

    def test_dialog(self):
        self.assertIn('#define DIALOG_ID_SHOP (12)', self.code)
        self.assertIn(r'strcat(text, "{33AA33}Desert \"Eagle\"\t$1500 100%\n", sizeof(text));', self.code)
        self.assertIn('ShowPlayerDialog(playerid, DIALOG_ID_SHOP, DIALOG_STYLE_TABLIST_HEADERS, "{FFCC33}Shop", text, "Buy", "Close");',
                      self.code)
        # Rows: neither the headers nor the empty line has a listitem, and a
        # comment never ends in a backslash.
        self.assertIn('case 0:\t// Desert "Eagle"\n', self.code)
        self.assertIn('case 1:\t// Rifle\n', self.code)
        self.assertIn('case 2:\t// Empty\n', self.code)
        self.assertNotIn('case 3:', self.code)
        # The same name in capitals would define the same ID.
        self.assertIn('#define DIALOG_ID_SHOP2 (32767)', self.code)
        self.assertIn('café {FF0000}always', self.code)

    def test_menu(self):
        self.assertIn('CreateMenu("Vehicles", 2, 200.0000, 120.0000, 130.0000, 130.0000);', self.code)
        # An empty cell keeps its row, so $100 stays beside Sultan.
        self.assertIn('AddMenuItem(Menu_cars, 1, "$90000");\n\tAddMenuItem(Menu_cars, 1, " ");\n\tAddMenuItem(Menu_cars, 1, "$100");',
                      self.code)
        self.assertIn('DisableMenuRow(Menu_cars, 1);', self.code)

    def test_text(self):
        self.assertIn('GameTextForPlayer(playerid, "~y~Mission passed!~n~~g~Respect", 5000, 0);', self.code)
        self.assertIn('SendClientMessage(playerid, 0xFFFFFFFF, "Type /help");', self.code)
        # Only the GameText+ style asks for its include.
        self.assertEqual(self.code.count('_INC_gametext_plus'), 1)

    @unittest.skipUnless(PAWNCC.exists(), 'needs the Pawn toolchain')
    def test_compiles(self):
        (self.work / 'screens.inc').write_bytes(self.code.encode('cp1252'))
        calls = ''.join('\t%s(playerid);\n' % f for f in (
            'Dialog_shop_Show', 'Dialog_SHOP2_Show', 'Menu_cars_Show', 'Menu_cars_Hide', 'Text_hi_Show',
            'Text_car_Show', 'Chat_welcome_Send', 'Bubble_afk_Show', 'Bubble_s9lives_Show'))
        for header, include in (('open.mp', OMP_INC), ('a_samp', SAMP_INC)):
            for plus in (True, False):
                with self.subTest(header=header, gametext_plus=plus):
                    (self.work / 'gm.pwn').write_text(
                        f'#include <{header}>\n' + ('#define _INC_gametext_plus\n' if plus else '') +
                        '#include "screens.inc"\nmain() {}\n'
                        'public OnGameModeInit() { Menu_cars_Create(); return 1; }\n'
                        'public OnPlayerConnect(playerid)\n{\n' + calls + '\treturn 1;\n}\n'
                        'public OnDialogResponse(playerid, dialogid, response, listitem, inputtext[])\n{\n'
                        '\tif(dialogid == DIALOG_ID_SHOP)\n\t\treturn Dialog_shop_Reply(playerid, response, listitem, inputtext);\n'
                        '\treturn Dialog_SHOP2_Reply(playerid, response, listitem, inputtext);\n}\n')
                    run = subprocess.run([str(PAWNCC), 'gm.pwn', '-ogm.amx', '-;+', '-(+', f'-i{include}'],
                                         cwd=self.work, capture_output=True, text=True)
                    out = run.stdout + run.stderr
                    if plus:
                        self.assertNotRegex(out, r'(error|warning) \d+|user error')
                    else:
                        self.assertIn("Style 7 is GameText+'s", out)


if __name__ == '__main__':
    unittest.main()
