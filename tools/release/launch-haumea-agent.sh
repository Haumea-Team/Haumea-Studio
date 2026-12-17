#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu

# Starts Haumea with the agent socket. HAUMEA_GAME_DIR and HAUMEA_WORKSPACE
# override the game folder Haumea finds itself.
BUNDLE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
HAUMEA_EXECUTABLE=${HAUMEA_EXECUTABLE:-"$BUNDLE_DIR/haumea"}
HAUMEA_ENGINE_SOCKET=${HAUMEA_ENGINE_SOCKET:-"$HOME/.cache/haumea-agent.sock"}
mkdir -p "$(dirname "$HAUMEA_ENGINE_SOCKET")"
export HAUMEA_EXECUTABLE HAUMEA_ENGINE_SOCKET

# haumea-agent-alpha is Namaka's old folder name.
for companion in namaka haumea-agent-alpha; do
	if [ -x "$BUNDLE_DIR/$companion/run-haumea-agent.sh" ]; then
		exec "$BUNDLE_DIR/$companion/run-haumea-agent.sh" "$@"
	fi
done

set -- --agent-socket "$HAUMEA_ENGINE_SOCKET" "$@"
if [ -n "${HAUMEA_WORKSPACE:-}" ]; then
	set -- --workspace "$HAUMEA_WORKSPACE" "$@"
fi
if [ -n "${HAUMEA_GAME_DIR:-}" ]; then
	set -- --game "$HAUMEA_GAME_DIR" "$@"
fi
exec "$HAUMEA_EXECUTABLE" "$@"
