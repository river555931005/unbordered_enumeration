#pragma once

// libstdc++ ships <bits/stdc++.h>; libc++ (llvm-mingw, clang on Windows) does
// not.  The pre-optimization sources at commit 6195eca include it, so the
// Original comparison binary needs this shim to build under the same toolchain
// as the optimized binary.  Rebuilding both with one compiler is the point:
// the v1 Original numbers came from a separately compiled, separately executed
// binary that never shared a measurement protocol with the methods it was
// being compared against.

#include <algorithm>
#include <array>
#include <bitset>
#include <cassert>
#include <cctype>
#include <chrono>
#include <climits>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <istream>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <numeric>
#include <ostream>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
