#pragma once

// The pre-optimization sources include <divsufsort.h> but call nothing from it
// (verified: no divsufsort or saidx symbol appears anywhere under
// .worktrees/original/src).  Suffix arrays already went through libsais on both
// sides, so this empty shim lets the Original binary build under llvm-mingw
// without pulling in a library that would not have affected its behaviour.
