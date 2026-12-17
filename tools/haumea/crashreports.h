// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Crash and error reports. On a crash, a handler (POSIX signals;
// SetUnhandledExceptionFilter on Windows) writes into a file opened at start,
// using only async-signal-safe calls; the next start turns it into
// <config>/reports/pending/<id>.json: version, commit, channel, OS, graphics,
// stack as module+offset, last log lines, mode and window, with home folder,
// user name, game folder, workspace and map names replaced by placeholders.
// Survivable errors are reported the same way (CrashReportsError), a few per session.
// Sending asks first (banner at next start; Preferences > Privacy: Ask, Always,
// Never), then POSTs JSON (<= 256 KB) to https://reports.itsneufox.xyz/haumea/reports;
// 2xx deletes the report, none is kept past 30 days. Carries the install ID only
// while the daily ping is on. Never sent from tests, UI scripts, CLI modes, agent
// sessions, CI or with HAUMEA_NO_REPORTS; HAUMEA_REPORTS_URL points it at a test
// server (loopback may be http). Schema: tools/telemetry/haumea_telemetry.py's validate_report.

// At start, once the config folder is known.
void CrashReportsInstall(void);
// Once graphics are up: renderer name and libraries loaded since.
void CrashReportsNoteGraphics(void);
// Turns last run's crash into a pending report, prunes old ones, sends if Always.
// --crash-test (with HAUMEA_CRASH_TEST=1) crashes here.
void CrashReportsStartup(void);
void CrashReportsShutdown(void);

// Keeps the last 200 lines for a report.
void CrashReportsLog(const char *text);
// Every frame: the mode and focused window a report names; sending results.
void CrashReportsSetContext(const char *mode, const char *window);
void CrashReportsUpdate(void);
// Non-fatal: one report per kind (stack), a few per session.
void CrashReportsError(const char *where, const char *fmt, ...);

// Shown at start while reports await an answer, plus its viewer.
void CrashReportsDrawBanner(void);
void CrashReportsPreferences(void);
