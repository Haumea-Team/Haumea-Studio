// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

// Map check: what breaks or looks wrong in game. Limits come from open.mp's SDK
// (values.hpp, Objects component) and SA-MP 0.3.7's a_samp.inc; the
// workspace's config.json sets open.mp's object limit and NPC player slots.

enum MapCheckSeverity
{
	MAPCHECK_ERROR,	// breaks in game, or is lost
	MAPCHECK_WARNING,	// probably wrong, or needs server-side support
	MAPCHECK_INFO,
};

struct MapCheckItem
{
	int severity;
	const char *category;
	std::string text;
	std::vector<int> instances;	// ObjectInst::m_id, to select or jump to
	int textDraw = -1;	// index in GetTextDraws()
};

struct MapCheckResult
{
	std::vector<MapCheckItem> items;
	int numErrors, numWarnings;
	int pawnFormat;
};

// pawnFormat: PAWN_CODE_NATIVE or PAWN_CODE_STREAMER.
// translated: UI language (Map Check panel); English otherwise (the agent).
void RunMapCheck(int pawnFormat, MapCheckResult *result, bool translated = false);
// Toast line, e.g. "Problems: 2, warnings: 3"; "" when clean (UI language).
std::string MapCheckSummary(const MapCheckResult &result);
const char *MapCheckSeverityName(int severity);
