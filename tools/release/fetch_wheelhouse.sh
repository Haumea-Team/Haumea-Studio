#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Downloads Namaka's dependency wheels for setup-agent's offline install.
#
#   tools/release/fetch_wheelhouse.sh linux|windows|macos <dest>
#
# Binary wheels for CPython 3.14 only (fully offline); pure-Python wheels for
# 3.10-3.14, so other versions download only their binary wheels.
# uv resolves the [mcp] deps per target because pip download evaluates markers
# against its own Python (from Linux it drops pywin32, from 3.12 exceptiongroup,
# which 3.10 needs); pip then fetches exactly those pins.
# Needs uv, and python3 with pip (else uv provides pip).
set -eu

case "${1:-}" in
linux)
	UV_PLATFORM=x86_64-manylinux_2_28
	PIP_PLATFORMS="--platform manylinux_2_28_x86_64 --platform manylinux_2_17_x86_64 --platform manylinux2014_x86_64"
	;;
windows)
	UV_PLATFORM=x86_64-pc-windows-msvc
	PIP_PLATFORMS="--platform win_amd64"
	;;
macos)
	UV_PLATFORM=aarch64-apple-darwin
	# Match pip's Apple Silicon tags.
	MACOSX_DEPLOYMENT_TARGET=11.0
	export MACOSX_DEPLOYMENT_TARGET
	PIP_PLATFORMS="--platform macosx_11_0_arm64 --platform macosx_11_0_universal2"
	# Universal2 wheels may advertise an older Intel deployment target.
	for minor in 16 15 14 13 12 11 10 9 8 7 6 5 4; do
		PIP_PLATFORMS="$PIP_PLATFORMS --platform macosx_10_${minor}_universal2"
	done
	;;
*) echo "usage: $0 linux|windows|macos <dest>" >&2; exit 2 ;;
esac
DEST=${2:?usage: $0 linux|windows|macos <dest>}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
if python3 -m pip --version > /dev/null 2>&1; then
	PIP="python3 -m pip"
else
	PIP="uv run -q --no-project --with pip python -m pip"
fi
mkdir -p "$DEST"
REQS=$(mktemp)

OFFLINE_MINOR=14	# the CPython 3.x whose binary wheels are bundled
PURE=$(mktemp -d)
trap 'rm -f "$REQS"; rm -rf "$PURE"' EXIT
for minor in 10 11 12 13 14; do
	echo "== CPython 3.$minor ($1)$( [ "$minor" = "$OFFLINE_MINOR" ] && echo ', with binary wheels')"
	uv pip compile -q --no-header --no-annotate --extra mcp \
		--python-version "3.$minor" --python-platform "$UV_PLATFORM" \
		"$ROOT/pyproject.toml" -o "$REQS"
	# setup-agent installs with these pins.
	cp "$REQS" "$DEST/constraints-3.$minor.txt"
	target=$DEST
	[ "$minor" = "$OFFLINE_MINOR" ] || target=$PURE
	# shellcheck disable=SC2086
	$PIP download -q --no-deps --only-binary=:all: --dest "$target" \
		--implementation cp --python-version "3.$minor" --abi "cp3$minor" \
		$PIP_PLATFORMS -r "$REQS"
done
# From the other versions, only what any Python can use.
find "$PURE" -name '*-none-any.whl' -exec cp -n {} "$DEST"/ \;
ls "$DEST"
