#pragma once

#include <chrono>
#include <cstdint>
#include <iostream>

using TimingClock = std::chrono::steady_clock;

struct TimingProfile {
    std::uint64_t kmp_calls = 0;
    std::uint64_t kmp_rotations = 0;
    std::int64_t kmp_rotation_build_ns = 0;
    std::int64_t kmp_border_check_ns = 0;
    std::int64_t kmp_result_store_ns = 0;

    std::uint64_t implicit_words = 0;
    std::uint64_t implicit_bit_parallel_words = 0;
    std::uint64_t implicit_run_based_words = 0;
    std::int64_t implicit_bit_parallel_ns = 0;
    std::int64_t implicit_concat_ns = 0;
    std::int64_t implicit_find_runs_ns = 0;
    std::int64_t implicit_filter_runs_ns = 0;
    std::int64_t implicit_build_indicator_ns = 0;

    std::int64_t repetition_sa_parsing_ns = 0;
    std::int64_t repetition_cross_boundary_ns = 0;
    std::int64_t repetition_propagate_ns = 0;
    std::int64_t repetition_flatten_ns = 0;

    std::int64_t sa_build_ns = 0;
    std::int64_t plcp_build_ns = 0;
    std::int64_t lcp_build_ns = 0;
    std::int64_t sa_copy_ns = 0;
    std::int64_t sa_factor_postprocess_ns = 0;
};

inline TimingProfile &timing_profile() {
    static TimingProfile profile;
    return profile;
}

inline std::int64_t elapsed_us(TimingClock::time_point start) {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        TimingClock::now() - start
    ).count();
}

inline std::int64_t elapsed_ns(TimingClock::time_point start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        TimingClock::now() - start
    ).count();
}

inline std::int64_t accumulated_us(std::int64_t nanoseconds) {
    return nanoseconds / 1000;
}

inline void reset_timing_profile() {
    timing_profile() = TimingProfile{};
}

inline void print_timing_profile(std::ostream &out = std::cout) {
    const TimingProfile &p = timing_profile();

    if (p.kmp_calls > 0) {
        out << "[profile_count] kmp.calls=" << p.kmp_calls
            << ", kmp.rotations=" << p.kmp_rotations << '\n';
        out << "[timing_us] kmp.rotation_build=" << accumulated_us(p.kmp_rotation_build_ns) << '\n';
        out << "[timing_us] kmp.border_check=" << accumulated_us(p.kmp_border_check_ns) << '\n';
        out << "[timing_us] kmp.result_store=" << accumulated_us(p.kmp_result_store_ns) << '\n';
    }

    if (p.implicit_words > 0) {
        out << "[profile_count] implicit.words=" << p.implicit_words
            << ", bit_parallel=" << p.implicit_bit_parallel_words
            << ", run_based=" << p.implicit_run_based_words << '\n';
        out << "[timing_us] implicit.bit_parallel=" << accumulated_us(p.implicit_bit_parallel_ns) << '\n';
    }

    if (p.implicit_run_based_words > 0) {
        out << "[timing_us] implicit.concat=" << accumulated_us(p.implicit_concat_ns) << '\n';
        out << "[timing_us] implicit.find_runs.inclusive=" << accumulated_us(p.implicit_find_runs_ns) << '\n';
        out << "[timing_us]   repetition.sa_parsing.inclusive=" << accumulated_us(p.repetition_sa_parsing_ns) << '\n';
        out << "[timing_us]     suffix_array.sa_build=" << accumulated_us(p.sa_build_ns) << '\n';
        out << "[timing_us]     suffix_array.plcp_build=" << accumulated_us(p.plcp_build_ns) << '\n';
        out << "[timing_us]     suffix_array.lcp_build=" << accumulated_us(p.lcp_build_ns) << '\n';
        out << "[timing_us]     suffix_array.copy=" << accumulated_us(p.sa_copy_ns) << '\n';
        out << "[timing_us]     suffix_array.factor_postprocess=" << accumulated_us(p.sa_factor_postprocess_ns) << '\n';
        out << "[timing_us]   repetition.cross_boundary=" << accumulated_us(p.repetition_cross_boundary_ns) << '\n';
        out << "[timing_us]   repetition.propagate=" << accumulated_us(p.repetition_propagate_ns) << '\n';
        out << "[timing_us]   repetition.flatten=" << accumulated_us(p.repetition_flatten_ns) << '\n';
        out << "[timing_us] implicit.filter_runs=" << accumulated_us(p.implicit_filter_runs_ns) << '\n';
        out << "[timing_us] implicit.build_indicator=" << accumulated_us(p.implicit_build_indicator_ns) << '\n';
    }
}
