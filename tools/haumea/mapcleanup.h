// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
void MapCleanupPanel();
int MapCleanupDuplicateCount();
// Duplicate scan for Namaka: copies at the same place (within tolerance metres)
// and rotation; strict also needs same settings and materials. select selects,
// remove deletes (one undo step). Returns the copy count. protectedCount:
// objects others depend on, never touched. groups and protectedCount optional.
int MapCleanupDuplicates(float tolerance, bool onlySelected, bool strict, bool remove,
	int *groupCount = nullptr, int *protectedOut = nullptr);
