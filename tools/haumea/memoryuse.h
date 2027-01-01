// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdint.h>

// How much RAM Haumea holds (its resident memory: what a task manager shows)
// and what the computer has, in bytes; 0 where the system doesn't say.
struct MemoryUse
{
	uint64_t used, peak;	// Haumea's, now and at most since it started
	uint64_t total, available;	// the computer's
};

// Read again at most once a second. Main thread.
const MemoryUse &GetMemoryUse(void);
