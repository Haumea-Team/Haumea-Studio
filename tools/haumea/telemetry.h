// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Opt-in daily usage ping. Nothing is sent and no install ID exists until the
// user agrees (start screen; unanswered is no; Preferences > Privacy). Then at
// most once per UTC day, one POST of {uid, version, channel, os} to
// https://telemetry.itsneufox.xyz/haumea/telemetry/ping; 2xx marks the day sent,
// anything else is dropped, not retried. Never in tests, UI scripts, CLI modes,
// agent sessions, CI or with HAUMEA_NO_TELEMETRY; HAUMEA_TELEMETRY_URL points it
// at a test server (loopback may be http) and allows automated runs.
// What it sends and keeps: tools/telemetry/privacy.html, docs/USER_GUIDE.md.

enum TelemetryConsent
{
	TELEMETRY_UNASKED = -1,
	TELEMETRY_NO = 0,
	TELEMETRY_YES = 1,
};

int TelemetryGetConsent(void);
bool TelemetryIsEnabled(void);
// Yes creates the install ID and pings today; no deletes the ID.
void TelemetrySetEnabled(bool enabled);

// At start, when on and allowed (non-blocking).
void TelemetrySendPing(void);
// Every frame: a 2xx marks the day sent.
void TelemetryUpdate(void);

// Drawn while unanswered.
void TelemetryDrawConsent(void);
// Unanswered counts as no.
void TelemetryStartScreenClosed(void);
void TelemetryPreferences(void);

// For crash reports: the install ID while the ping is on (else ""), and the same
// POST (https, or loopback http when testing); returns HTTP status, 0 for none. Blocking.
std::string TelemetryInstallId(void);
int TelemetryPostJson(const std::string &url, const std::string &body);
bool TelemetryUrlAllowed(const std::string &url, bool isTestUrl);
