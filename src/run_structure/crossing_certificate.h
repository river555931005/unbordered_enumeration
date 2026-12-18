#pragma once
#include "crossing_adaptive.h"
#include <limits>
namespace crossing_certificate {
// Exact short-block necessary-condition sieve. max_block is 4 or 8 bytes.
void find(std::string_view word, RotationScratch &scratch,
          crossing_adaptive::Profile *profile=nullptr, bool detailed=false,
          unsigned budget_factor=8, unsigned max_block=4);
void witnesses(std::string_view left, std::string_view right, int cap,
               std::vector<std::tuple<int,int,int>> &out,
               unsigned budget_factor=8, unsigned max_block=4,
               crossing_adaptive::Profile *profile=nullptr,
               std::size_t limit=std::numeric_limits<std::size_t>::max());
}
