#pragma once
#include "crossing_adaptive.h"

namespace crossing_demand {
// bit 0: demand-driven crossing; bit 1: relevant-period cap n/2.
// Method labels put D first and C second: 00, 01, 10, 11.
// Parsing, source propagation and coverage are identical for all four masks.
using Profile = crossing_adaptive::Profile;
void find(std::string_view word, unsigned mask, RotationScratch &scratch,
          Profile *profile = nullptr, bool detailed = false, unsigned budget_factor = 8);
void witnesses(std::string_view left, std::string_view right, int period_cap,
               std::vector<std::tuple<int,int,int>> &out, unsigned budget_factor = 8,
               Profile *profile = nullptr);
} // namespace crossing_demand
