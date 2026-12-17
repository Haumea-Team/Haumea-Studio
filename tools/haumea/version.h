// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Numbered like open.mp: MAJOR.MINOR.PATCH here; build number (commit count)
// and commit come from tools/release/gen_buildinfo.py (haumea_buildinfo.h).
// Full version is 1.0.0.<build>; see versionutil.h.
#define HAUMEA_VERSION_MAJOR 1
#define HAUMEA_VERSION_MINOR 1
#define HAUMEA_VERSION_PATCH 1

#define HAUMEA_VERSION_STR2(x) #x
#define HAUMEA_VERSION_STR(x) HAUMEA_VERSION_STR2(x)
// "1.0.0", without the build number.
#define HAUMEA_VERSION HAUMEA_VERSION_STR(HAUMEA_VERSION_MAJOR) "." \
	HAUMEA_VERSION_STR(HAUMEA_VERSION_MINOR) "." HAUMEA_VERSION_STR(HAUMEA_VERSION_PATCH)

// Set by the build: production or beta from a release tag
// (v1.0.0.<build>-<channel>); non-release CI builds say dev (pr for pull
// requests), which the updater treats as production.
#ifndef HAUMEA_CHANNEL
#define HAUMEA_CHANNEL "production"
#endif

// Shown next to the version; empty for production. Non-release CI builds are
// unofficial and update to the next official release.
#define HAUMEA_CHANNEL_DISPLAY (strcmp(HAUMEA_CHANNEL, "production") == 0 ? "" : \
	strcmp(HAUMEA_CHANNEL, "beta") == 0 ? "Beta" : strcmp(HAUMEA_CHANNEL, "dev") == 0 ? "Dev build" : \
	strcmp(HAUMEA_CHANNEL, "pr") == 0 ? "PR build" : HAUMEA_CHANNEL)
