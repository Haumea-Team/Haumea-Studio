#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# run_all.sh [--fixture | --quick [--touch path...]] [--update-expected] [--windows]:
# every Haumea test on this machine: unit tests, Pawn round trip vs pawn/expected,
# pawncc against open.mp and SA-MP 0.3.7 includes, open.mp server checks, and
# with --windows the MinGW builds under Wine.
#
# --quick: everything on the synthetic game, then only the real-game tests the
# changed files touch (quick_select.py: `git diff main...HEAD`, uncommitted
# changes, or the --touch paths). Full runs are for release candidates.
#
# UI_JOBS and TEST_JOBS default to CPUs/8 (min 1). LP_NUM_THREADS defaults to 2,
# since Mesa's llvmpipe otherwise starts a thread per CPU in every editor.
#
# Game folder: $HAUMEA_GAME_DIR, else Haumea's saved one, else (or --fixture) a
# synthetic one from fixture/make_game.py, as in CI. Editor: $HAUMEA_BINARY,
# else bin/*/Release/haumea; fails at once if missing or older than a source in
# tools/haumea. --update-expected replaces pawn/expected after an intended change.
set -u
HERE=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH='' cd -- "$HERE/../../.." && pwd)
UPDATE=0
FIXTURE=0
WINDOWS=0
QUICK=0
TOUCH=
TOUCHING=0
for arg in "$@"; do
	if [ "$TOUCHING" = 1 ]; then
		TOUCH="$TOUCH $arg"
		continue
	fi
	case $arg in
	--update-expected) UPDATE=1 ;;
	--fixture) FIXTURE=1 ;;
	--quick) QUICK=1 ;;
	--touch) TOUCHING=1 ;;
	--windows) WINDOWS=1 ;;
	*) echo "usage: run_all.sh [--fixture | --quick [--touch path...]] [--update-expected] [--windows]" >&2; exit 2 ;;
	esac
done
if [ "$TOUCHING" = 1 ] && [ "$QUICK" = 0 ]; then
	echo "--touch goes with --quick" >&2
	exit 2
fi
# Editors (and Wine) only ever open on an Xvfb of this run's own, never the
# user's display, where they'd steal focus and keystrokes.
if [ "$(uname -s)" = Linux ] && [ "${HAUMEA_TEST_XVFB:-}" != 1 ]; then
	if ! command -v xvfb-run > /dev/null; then
		echo "FAIL: xvfb-run is needed: the tests never open the editor on the real display"
		exit 1
	fi
	# Unsetting WAYLAND_DISPLAY isn't enough (libwayland falls back to the default
	# socket): point it nowhere and declare X11.
	RUNTIME=$(mktemp -d)	# 0700: no desktop sockets in the session's runtime folder
	exec env -u DISPLAY -u XAUTHORITY -u WAYLAND_SOCKET WAYLAND_DISPLAY=/nonexistent/haumea-test \
		XDG_SESSION_TYPE=x11 XDG_RUNTIME_DIR="$RUNTIME" HAUMEA_TEST_XVFB=1 \
		xvfb-run -a -s "-screen 0 1600x1000x24" sh "$0" "$@"
fi
status=0
SYNTHETIC=0
# llvmpipe: two render threads per editor, no GL thread.
LP_NUM_THREADS=${LP_NUM_THREADS:-2}
MESA_GLTHREAD=false
GALLIUM_DRIVER=${GALLIUM_DRIVER:-llvmpipe}
export LP_NUM_THREADS MESA_GLTHREAD GALLIUM_DRIVER
# "== name": each part's title, and how long the previous one took.
RUN_START=$(date +%s)
PHASE_START=$RUN_START
PHASE_NAME=
phase() {
	now=$(date +%s)
	[ -n "$PHASE_NAME" ] && echo "   ($PHASE_NAME: $((now - PHASE_START)) s)"
	PHASE_START=$now
	PHASE_NAME=$1
	if [ "$1" = done ]; then
		echo "== total: $((now - RUN_START)) s"
	else
		echo "== $1"
	fi
}

if [ -z "${HAUMEA_GAME_DIR:-}" ] && [ "$FIXTURE" = 0 ]; then
	CFG=${XDG_CONFIG_HOME:-$HOME/.config}/haumea/workspace.cfg
	[ -f "$CFG" ] && HAUMEA_GAME_DIR=$(sed -n 's/^game //p' "$CFG" | head -n 1)
fi
# --quick: synthetic game first; the real one only for its own part at the end.
REAL_GAME_DIR=
if [ "$QUICK" = 1 ]; then
	REAL_GAME_DIR=${HAUMEA_GAME_DIR:-}
	FIXTURE=1
fi
[ "$FIXTURE" = 1 ] && HAUMEA_GAME_DIR=
if [ -z "${HAUMEA_BINARY:-}" ]; then
	for b in "$ROOT"/bin/*/Release/haumea; do [ -x "$b" ] && HAUMEA_BINARY=$b && break; done
fi
# A missing or stale editor would make tests skip or test old code and still pass.
if [ -z "${HAUMEA_BINARY:-}" ] || [ ! -x "$HAUMEA_BINARY" ]; then
	echo "FAIL: no editor binary: build bin/*/Release/haumea or set HAUMEA_BINARY"
	exit 1
fi
NEWER=$(find "$ROOT/tools/haumea" \( -name '*.cpp' -o -name '*.h' \) -newer "$HAUMEA_BINARY" | head -n 1)
if [ -n "$NEWER" ]; then
	echo "FAIL: $HAUMEA_BINARY is older than $NEWER: rebuild the editor"
	exit 1
fi
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
if [ -z "${HAUMEA_GAME_DIR:-}" ] || [ ! -d "$HAUMEA_GAME_DIR" ]; then
	echo "== synthetic game folder (no GTA files)"
	if python3 "$HERE/fixture/make_game.py" "$WORK/game" > /dev/null; then
		HAUMEA_GAME_DIR=$WORK/game
		SYNTHETIC=1
	else
		echo "could not make the synthetic game folder"
		status=1
	fi
fi
export HAUMEA_GAME_DIR HAUMEA_BINARY
# Never touch the user's settings (~/.config/haumea, %APPDATA%\Haumea).
mkdir -p "$WORK/config"
XDG_CONFIG_HOME=$WORK/config
APPDATA=$WORK/config
HAUMEA_NO_MIGRATE=1
export XDG_CONFIG_HOME APPDATA HAUMEA_NO_MIGRATE

PAWN_TOOLCHAIN=${PAWN_TOOLCHAIN:-$HERE/pawn/.toolchain}
export PAWN_TOOLCHAIN
if "$HERE/pawn/fetch_toolchain.sh" "$PAWN_TOOLCHAIN"; then
	PAWNCC=${PAWNCC:-$PAWN_TOOLCHAIN/bin/pawncc}
	OMP_INCLUDE=${OMP_INCLUDE:-$PAWN_TOOLCHAIN/omp/Server/qawno/include}
	SAMP037_INCLUDE=${SAMP037_INCLUDE:-$PAWN_TOOLCHAIN/samp037}
	export PAWNCC OMP_INCLUDE SAMP037_INCLUDE
fi

# Namaka installer tests need its wheels; cached once so they don't skip unseen.
if [ -z "${NAMAKA_WHEELHOUSE:-}" ]; then
	NAMAKA_WHEELHOUSE=$HERE/.wheelhouse
	if [ ! -f "$NAMAKA_WHEELHOUSE/.complete" ]; then
		rm -rf "$NAMAKA_WHEELHOUSE"
		if sh "$ROOT/tools/release/fetch_wheelhouse.sh" linux "$NAMAKA_WHEELHOUSE" > "$WORK/wheelhouse.log" 2>&1; then
			touch "$NAMAKA_WHEELHOUSE/.complete"
		else
			echo "WARNING: could not fetch Namaka's wheelhouse (needs uv and the network); its tests will skip:"
			tail -n 3 "$WORK/wheelhouse.log"
			NAMAKA_WHEELHOUSE=
		fi
	fi
fi
export NAMAKA_WHEELHOUSE

# The rotation test builds against the editor's librw (from the build's
# makefile) unless LIBRW is set, as in CI.
if [ -z "${LIBRW:-}" ]; then
	for mk in "$ROOT"/build/.claude-haumea.make "$ROOT"/build/haumea.make; do
		[ -f "$mk" ] || continue
		LIBRW=$(sed -n 's#.*-I\([^ ]*\)/skeleton.*#\1#p' "$mk" | head -n 1)
		[ -n "$LIBRW" ] && [ -f "$LIBRW/rw.h" ] && break
		LIBRW=
	done
	[ -n "${LIBRW:-}" ] && export LIBRW
fi
phase "unit tests"
{ (cd "$HERE" && python3 -m unittest discover -v --durations 8 -p "test_*.py") 2>&1; echo $? > "$WORK/unit.status"; } |
	tee "$WORK/unit.log"
[ "$(cat "$WORK/unit.status")" = 0 ] || status=1
# Expected skips: real-game scripts and models, the rotation test's librw, and
# MCP-level agent tests without the mcp package (HaumeaService covers those).
# Any other skip means the run tested less than it claims.
KNOWN="set LIBRW to a built librw|needs the mcp package"	# librw: only when no built librw is found
[ "$SYNTHETIC" = 1 ] && KNOWN="$KNOWN|needs the real game|synthetic fixture"
SKIPPED=$(grep -c " skipped '" "$WORK/unit.log")
echo "$SKIPPED test(s) skipped"
UNEXPECTED=$(grep " skipped '" "$WORK/unit.log" | grep -v -E "$KNOWN")
if [ -n "$UNEXPECTED" ]; then
	echo "WARNING: $(echo "$UNEXPECTED" | wc -l) test(s) skipped for a reason this mode doesn't expect:"
	echo "$UNEXPECTED"
fi

phase "Pawn exporter round trip"
GENERATED=$HERE/pawn/expected
if [ -z "${HAUMEA_GAME_DIR:-}" ] || [ ! -d "$HAUMEA_GAME_DIR" ] || [ -z "${HAUMEA_BINARY:-}" ]; then
	echo "skipped: needs the game folder (HAUMEA_GAME_DIR) and a built editor; compiling pawn/expected instead"
else
	python3 "$HERE/pawn/roundtrip_all.py" "$HERE/pawn/maps" "$WORK" $([ "$UPDATE" = 1 ] && echo --update) || status=1
	GENERATED=$WORK/v1
fi

phase "Pawn compile"
"$HERE/pawn/check_pawn.sh" "$GENERATED" || status=1

phase "Pawn on the server (an NPC as the player)"
python3 "$HERE/pawn/server_check.py" "$GENERATED" "$HERE/showcase"
case $? in
	0) ;;
	2) ;;	# no server package: the script said why
	*) status=1 ;;
esac

if [ "$QUICK" = 1 ]; then
	phase "real game: only what the changes touch"
	SELECT=$(python3 "$HERE/quick_select.py" $TOUCH)
	echo "$SELECT" | grep '^#' | sed 's/^# /   /'
	UI_ONLY=; ROUNDTRIP=0; SHOWCASE=0
	eval "$(echo "$SELECT" | grep -v '^#')"
	if [ -z "$REAL_GAME_DIR" ] || [ ! -d "$REAL_GAME_DIR" ]; then
		echo "skipped: no real game folder (HAUMEA_GAME_DIR, or the one Haumea has saved)"
	else
		echo "   selected: UI scripts: ${UI_ONLY:-none}; round trip: $([ "$ROUNDTRIP" = 1 ] && echo yes || echo no); showcase: $([ "$SHOWCASE" = 1 ] && echo yes || echo no)"
		if [ -n "$UI_ONLY" ]; then
			(cd "$HERE" && HAUMEA_GAME_DIR=$REAL_GAME_DIR UI_ONLY=$UI_ONLY \
				python3 -m unittest -v test_ui_scripts) > "$WORK/real-ui.log" 2>&1 || status=1
			grep -E ' \.\.\. |^UI scripts:|^Ran |^OK|^FAILED|^FAIL:|^ERROR:|ui-script\].*FAIL' "$WORK/real-ui.log"
		fi
		if [ "$SHOWCASE" = 1 ]; then
			(cd "$HERE" && HAUMEA_GAME_DIR=$REAL_GAME_DIR python3 -m unittest test_showcase 2>&1) || status=1
		fi
		if [ "$ROUNDTRIP" = 1 ]; then
			HAUMEA_GAME_DIR=$REAL_GAME_DIR python3 "$HERE/pawn/roundtrip_all.py" "$HERE/pawn/maps" "$WORK/real" || status=1
			"$HERE/pawn/check_pawn.sh" "$WORK/real/v1" || status=1
		fi
	fi
fi

if [ "$WINDOWS" = 1 ]; then
	phase "Windows build under Wine"
	python3 "$HERE/windows_check.py"
	case $? in
		0) ;;
		2) ;;	# no MinGW-w64 or Wine: the script said why
		*) status=1 ;;
	esac
fi

phase done
[ "$status" = 0 ] && echo "All tests passed." || echo "Some tests failed."
exit $status
