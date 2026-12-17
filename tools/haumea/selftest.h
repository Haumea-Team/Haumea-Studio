// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>

// Developer self-tests on the opened map, run from the command line by gui.cpp.
// Return the number of failed checks.
//   --undo-selftest <map.pwn> <report>: every edit kind is one undo step, and
//     undo/redo restore the exported Pawn byte for byte.
//   --profile <map.pwn> <report>: timings for open, save, Map check, selection
//     and player view, plus frame times once open.
int RunUndoSelfTest(FILE *report);
int RunProfile(FILE *report, double openSeconds);
