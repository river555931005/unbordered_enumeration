#include "run_structure/crossing_experimental.h"
#include <iostream>
#if defined(_WIN32)
#include <windows.h>
#endif

// Diagnostic only: compile with libc++ debug hardening, not for timing.
int main(int argc, char **argv) {
#if defined(_WIN32)
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
#endif
    std::vector<int> out(4), pattern(1);
    KMP_LS_pattern(pattern,"a");
    if (argc > 1 && std::string(argv[1]) == "original") {
        KMP_LS_text_preprocessed(out,"a","abbbb",pattern);
        const std::string backing(24,'a');
        const std::string_view view(backing.data(),2);
        out.resize(6);
        pattern.resize(2);
        KMP_LP_pattern(pattern,view);
        KMP_LP_text_preprocessed(out,view,std::string_view(backing).substr(0,8),pattern);
        pattern.resize(8);
        KMP_LS_pattern(pattern,std::string_view(backing).substr(5,8));
    } else {
        crossing_experimental::ls_text(out,4,"a","abbbb",pattern);
        const std::string backing(24,'a');
        const std::string_view view(backing.data(),2);
        out.resize(6);
        pattern.resize(2);
        KMP_LP_pattern(pattern,view);
        crossing_experimental::lp_text(out,6,view,std::string_view(backing).substr(0,8),pattern,
                                      [](int,int) { return false; });
    }
    std::cout << "completed\n";
}
