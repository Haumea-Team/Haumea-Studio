// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Main-thread control primitives for local visual agent loops. The engine owns
// scene safety and rendering; CLI/MCP stays out-of-process.
void AgentBridgeUpdate(void);
bool AgentBridgeWorkerResting(void);	// --background, idle: this frame draws nothing
// begin_edit_session until commit or rollback.
bool AgentBridgeSessionActive(void);
void AgentBridgeCaptureAfterWorldRender(void);
void AgentBridgeCaptureAfterUiRender(void);	// capture_screen: with the panels
// "" when not listening or on TCP.
const char *AgentBridgeSocketPath(void);
// Another process answered on the socket, so this one isn't listening.
bool AgentBridgeSocketBusy(void);
// On a socket or loopback TCP.
bool AgentBridgeListening(void);
