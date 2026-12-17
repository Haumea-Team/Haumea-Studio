// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <utility>
#include <vector>

bool ParseModelIdQuery(const char *text, std::vector<std::pair<int, int>> *ranges);
// Max relative difference; horizontal axes may swap. proportions ignores
// scale. Infinity: dimensions unavailable.
float ModelDimensionDifference(std::array<float, 3> reference, std::array<float, 3> candidate, bool proportions);
