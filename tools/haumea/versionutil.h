// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Version parsing and comparison (About, title bar, --version, telemetry, updater,
// release tag check). MAJOR.MINOR.PATCH.BUILD, BUILD = commit count from
// haumea_buildinfo.h. Tags are v1.0.0.<build>-<production|beta>; old CI tags
// (-<channel>-<sha>) still parse. No editor headers, so tests can build it alone.

struct HaumeaVersion {
	int part[4];	// major, minor, patch, build; missing parts are 0
};

// "1.0.0", "1.0.0.57", "v1.0.0.57-production", "v1.0.0-beta-abc1234": a leading v
// is skipped and the version ends at the first '-'. False for no digits, a
// non-number part or more than four parts.
bool ParseHaumeaVersion(const char *text, HaumeaVersion *out);
// <0, 0 or >0 over all four parts.
int CompareHaumeaVersion(const HaumeaVersion &a, const HaumeaVersion &b);
// Everything after the first '-', minus a trailing -<7-40 hex digits> (an old
// tag's commit): v1.0.0.57-production -> "production", v1.0.0-beta-abc1234 ->
// "beta". False without a '-'.
bool HaumeaTagChannel(const char *tag, char *out, int size);

// "1.0.0.57" or "1.0.0.57 (abc1234)".
const char *HaumeaFullVersion(void);
const char *HaumeaVersionDisplay(void);
const HaumeaVersion &HaumeaCurrentVersion(void);
int HaumeaBuildNumber(void);
const char *HaumeaCommit(void);	// "abc1234", "abc1234-dirty" or "unknown"
