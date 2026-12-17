#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Cross-compiles haumea.exe for Windows x64 with MinGW-w64, on Linux.
#
#   tools/release/build-windows-mingw.sh [gl3|d3d9]
#
# Needs x86_64-w64-mingw32-g++ and python3, the librw submodule and, for gl3,
# GLFW's Windows binaries (downloaded into $WORK, default build/windows-mingw).
# Output: $WORK/win-amd64-<gfx>/haumea.exe, fully static. Source lists come from
# build/librwgta.make and build/haumea.make (premake5 makes them if missing).
# d3d9 uses ImGui's Win32/DX9 backends and the fork's releaseDeviceResources hook.
#
# Under Wine, with its own prefix and config folder (Wine sets APPDATA itself):
#   WINEPREFIX=/tmp/haumea-wine HAUMEA_CONFIG_DIR='Z:\tmp\haumea-cfg' \
#     wine build/windows-mingw/win-amd64-gl3/haumea.exe --game 'Z:\path\to\GTA San Andreas'
set -eu

GFX=${1:-gl3}
case "$GFX" in gl3|d3d9) ;; *) echo "usage: $0 [gl3|d3d9]" >&2; exit 2 ;; esac
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=${WORK:-$ROOT/build/windows-mingw}
GLFW_ZIP_URL=https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.bin.WIN64.zip
GLFW_ZIP_SHA256=54efa829400f2a0537f742b2b3bdd74e437bb4f2f048e4b7d3c5557d11a611e6
CHANNEL=${HAUMEA_CHANNEL:-production}
JOBS=${JOBS:-$(nproc)}
CC=${CC:-x86_64-w64-mingw32-gcc}
CXX=${CXX:-x86_64-w64-mingw32-g++}
AR=${AR:-x86_64-w64-mingw32-ar}
OUT=$WORK/win-amd64-$GFX
mkdir -p "$WORK" "$OUT"

# A new librw commit makes objects built against its old headers stale.
LIBRW=$ROOT/librw
if [ ! -f "$LIBRW/rw.h" ]; then
	echo "librw is missing: run git submodule update --init" >&2
	exit 1
fi
LIBRW_REV=$(git -C "$LIBRW" rev-parse HEAD)
if [ "$(cat "$WORK/.librw-rev" 2>/dev/null)" != "$LIBRW_REV" ]; then
	rm -rf "$WORK"/win-amd64-*/obj
	echo "$LIBRW_REV" > "$WORK/.librw-rev"
fi

GLFW=$WORK/glfw-3.4.bin.WIN64
if [ "$GFX" = gl3 ] && [ ! -d "$GLFW" ]; then
	curl -sSL -o "$WORK/glfw.zip" "$GLFW_ZIP_URL"
	echo "$GLFW_ZIP_SHA256  $WORK/glfw.zip" | sha256sum -c -
	python3 -I -c "import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$WORK/glfw.zip" "$WORK"
fi

if [ "$GFX" = gl3 ]; then
	GFXDEFS="-DRW_GL3 -DLIBRW_GLFW"
	GFXINC="-I$GLFW/include"
	GFXLIBS="$GLFW/lib-mingw-w64/libglfw3.a -lopengl32"
else
	GFXDEFS="-DRW_D3D9"
	GFXINC="-I$LIBRW/skeleton/imgui"
	GFXLIBS="-ld3d9 -ldwmapi"
fi
COMMON="-O2 -DNDEBUG $GFXDEFS -DLODEPNG_NO_COMPILE_CPP $GFXINC"

compile() {
	objdir=$1; flags=$2; shift 2
	cppstd=c++14
	case "$objdir" in */haumea) cppstd=c++17 ;; esac
	stampflags="$flags -std=$cppstd"
	# Objects built with other flags are stale.
	if [ "$(cat "$objdir/.flags" 2>/dev/null)" != "$stampflags" ]; then
		rm -rf "$objdir"
	fi
	mkdir -p "$objdir"
	printf '%s' "$stampflags" > "$objdir/.flags"
	for src in "$@"; do
		# Folder in the name: librw's skeleton has a camera.cpp too.
		obj="$objdir/$(echo "$src" | sed 's|\.[^.]*$||; s|.*/\([^/]*/[^/]*\)$|\1|; s|/|_|g').o"
		if [ ! -f "$obj" ] || [ "$src" -nt "$obj" ]; then
			echo "$src|$obj"
		fi
	done | xargs -r -P "$JOBS" -I{} sh -c '
		src=${1%%|*}; obj=${1#*|}
		case "$src" in *.c) comp="$2" ;; *) comp="$3 -std=$5" ;; esac
		echo "  $(basename "$src")"
		$comp $4 -c "$src" -o "$obj"' _ {} "$CC" "$CXX" "$flags" "$cppstd"
	# Drop objects of sources no longer listed, or the *.o globs would link them.
	keep=$(for src in "$@"; do
		echo "$objdir/$(echo "$src" | sed 's|\.[^.]*$||; s|.*/\([^/]*/[^/]*\)$|\1|; s|/|_|g').o"
	done)
	for obj in "$objdir"/*.o; do
		[ -e "$obj" ] || continue
		printf '%s\n' "$keep" | grep -qxF "$obj" || rm -f "$obj"
	done
}

make_sources() {
	python3 -I -c '
import re, sys
s = open(sys.argv[1]).read()
# Only C/C++ prerequisites are sources (not generated headers).
for src in re.findall(r"^\$\(OBJDIR\)/\S+\.o: (\S+\.(?:c|cc|cpp))$", s, re.M):
    src = src.replace("/opt/librw", sys.argv[2])
    print(src if src.startswith("/") else sys.argv[3] + "/build/" + src)
' "$1" "$LIBRW" "$ROOT"
}

if [ ! -f "$ROOT/build/haumea.make" ] || [ ! -f "$ROOT/build/librwgta.make" ]; then
	if ! command -v premake5 >/dev/null; then
		echo "build-windows-mingw.sh: needs premake5 for build/haumea.make (or run premake5 gmake2 first)" >&2
		exit 1
	fi
	(cd "$ROOT" && LIBRW="$LIBRW" premake5 gmake2 >/dev/null)
fi

echo "librw ($GFX)"
compile "$OUT/obj/librw" "$COMMON -I$LIBRW/src" \
	$(find "$LIBRW/src" -name '*.cpp' -o -name '*.c' | sort)
$AR rcs "$OUT/librw.a" "$OUT"/obj/librw/*.o

echo "librwgta"
compile "$OUT/obj/librwgta" "$COMMON -I$LIBRW -I$ROOT/src" $(make_sources "$ROOT/build/librwgta.make")
$AR rcs "$OUT/librwgta.a" "$OUT"/obj/librwgta/*.o

echo "haumea"
HAUMEA_SOURCES=$(make_sources "$ROOT/build/haumea.make")
# haumea.make's non-graphics defines (e.g. ImGui test engine hooks for --ui-script).
HAUMEA_DEFINES=$(python3 -I -c '
import re, sys
s = open(sys.argv[1]).read()
m = re.search(r"^DEFINES \+= (.*)$", s, re.M)
skip = ("-DNDEBUG", "-DDEBUG", "-DRW_GL3", "-DRW_D3D9", "-DLIBRW_GLFW")
print(" ".join(d for d in m.group(1).split() if d not in skip and not d.startswith("-DHAUMEA_CHANNEL")))
' "$ROOT/build/haumea.make")
if [ "$GFX" = d3d9 ]; then
	# As premake5.lua does: ImGui's own Win32/DX9 backends for d3d9.
	HAUMEA_SOURCES=$(echo "$HAUMEA_SOURCES" | grep -v 'imgui_impl_rw.cpp')
	HAUMEA_SOURCES="$HAUMEA_SOURCES $LIBRW/skeleton/imgui/backends/imgui_impl_win32.cpp $LIBRW/skeleton/imgui/backends/imgui_impl_dx9.cpp"
fi
python3 "$ROOT/tools/release/gen_buildinfo.py" --header "$ROOT/tools/haumea/haumea_buildinfo.h"
# compile() tracks sources, not headers: a new build number rebuilds versionutil.
[ "$ROOT/tools/haumea/haumea_buildinfo.h" -nt "$OUT/obj/haumea/haumea_versionutil.o" ] &&
	rm -f "$OUT/obj/haumea/haumea_versionutil.o"
compile "$OUT/obj/haumea" "$COMMON -I$LIBRW -I$ROOT/src -I$LIBRW/skeleton -I$ROOT -I$ROOT/tools/haumea -I$ROOT/vendor/imgui-texteditor -I$ROOT/vendor/libvterm/include -I$LIBRW/skeleton/imgui -DHAUMEA_CHANNEL=\"$CHANNEL\" -D_MBCS $HAUMEA_DEFINES" \
	$HAUMEA_SOURCES "$ROOT/tools/haumea/minilzo/minilzo.c" "$ROOT/tools/haumea/monocypher/monocypher.c"
# Embed the manifest (UTF-8 code page), as MSVC does, and haumea.rc's version info.
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
# Full path: a relative include could find an old haumea.rc in $OUT first.
printf '1 24 "%s"\n#include "%s"\n' "$ROOT/tools/haumea/haumea.exe.manifest" "$ROOT/tools/haumea/haumea.rc" \
	> "$OUT/haumea_res.rc"
$WINDRES -I "$ROOT/tools/haumea" "$OUT/haumea_res.rc" -O coff -o "$OUT/haumea_res.o"
$CXX -o "$OUT/haumea.exe" "$OUT"/obj/haumea/*.o "$OUT/haumea_res.o" "$OUT/librwgta.a" "$OUT/librw.a" \
	$GFXLIBS -lwinhttp -lws2_32 -lgdi32 -lcomdlg32 -lshell32 -lole32 -luuid -lpsapi -ldwmapi -lshlwapi \
	-static -static-libgcc -static-libstdc++ -mwindows -Wl,--stack,8388608
echo "built $OUT/haumea.exe"

