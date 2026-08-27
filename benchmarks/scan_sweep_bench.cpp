// v2 unbordered-rotation benchmark: one method per process, swept over the
// number of scanned rotations S.
//
// Why S and not K or a coverage fraction: a whole-word backend costs c*n
// regardless of how many rotations are inspected, while a per-rotation
// predicate costs a*n per candidate.  The two meet at S* ~= c/a, an absolute
// count that barely moves with n.  Sweeping S therefore exposes the crossover
// directly; holding K fixed (as the v1 benchmark did) slides S* out of view and
// leaves both sides looking linear in n.
//
// Every method inside one process reads the same doubled buffer, reuses the
// same scratch, and pays for its own O(n) setup inside the timed region.

#include "bench_common.h"
#include "enumeration.h"
#ifndef ORIGINAL_BACKEND
#include "string_utils/nielsen_unbordered.h"
#endif

#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <sched.h>
#endif

namespace {

// Pin the process to one core.  Without it the scheduler migrates a
// single-threaded measurement between cores mid-run and the cache it just
// warmed goes with it, which shows up as run-to-run spread rather than as
// anything about the algorithm.
bool pin_to_core(int core) {
    if (core < 0)
        return true;
#if defined(_WIN32)
    const DWORD_PTR mask = static_cast<DWORD_PTR>(1) << core;
    return SetProcessAffinityMask(GetCurrentProcess(), mask) != 0;
#elif defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(core, &set);
    return sched_setaffinity(0, sizeof(set), &set) == 0;
#else
    return true;
#endif
}

using bench::AcceptSink;
using bench::Family;
using bench::Workload;

// ------------------------------------------------------------- predicates --

// Textbook prefix-function border test: no early exit, scratch reused across
// candidates.  v1 allocated a fresh vector per candidate, which taxed KMP for
// something no real implementation would do.
bool kmp_unbordered(const char *data, int length, std::vector<int> &scratch) {
    bench::prefix_function(data, length, scratch);
    return scratch.back() == 0;
}

// The same test after the free first/last comparison.  The Nielsen recognizer
// starts with exactly this check, so without it the KMP baseline was carrying a
// handicap that is not an algorithmic difference.
bool kmp_fast_unbordered(const char *data, int length, std::vector<int> &scratch) {
    if (data[0] == data[length - 1])
        return false;
    return kmp_unbordered(data, length, scratch);
}

// Shortest-border-first scan with early exit.  On unstructured input this
// returns after one or two comparisons and beats every sophisticated method;
// on structured input it degrades toward O(n^2).  It belongs in the table
// precisely because it is what a practitioner would write first.
bool naive_unbordered(const char *data, int length) {
#ifdef BENCH_COUNTERS
    // memcmp cannot report how far it actually read, so the counted build uses
    // an explicit loop to keep char_cmp exact.  It is never timed.
    for (int border = 1; border < length; ++border) {
        int index = 0;
        while (index < border) {
            BENCH_COUNT(char_cmp, 1);
            if (data[index] != data[length - border + index])
                break;
            ++index;
        }
        if (index == border)
            return false;
    }
    return true;
#else
    for (int border = 1; border < length; ++border) {
        if (std::memcmp(data, data + length - border, static_cast<std::size_t>(border)) == 0) {
            return false;
        }
    }
    return true;
#endif
}

// -------------------------------------------------------------- execution --

enum class Method {
    Kmp,
    KmpFast,
    Naive,
    Nielsen,
    Lz,
    MainLorentz,
    LyndonTree,
    Nss,
    Auto,
    Original,
};

struct MethodSpec {
    const char *name;
    Method method;
    bool available;
};

const std::vector<MethodSpec> &method_table() {
#ifdef ORIGINAL_BACKEND
    static const std::vector<MethodSpec> table = {
        {"kmp", Method::Kmp, true},
        {"kmp_fast", Method::KmpFast, true},
        {"naive", Method::Naive, true},
        {"nielsen", Method::Nielsen, false},
        {"lz", Method::Lz, false},
        {"main_lorentz", Method::MainLorentz, false},
        {"lyndon_tree", Method::LyndonTree, false},
        {"nss", Method::Nss, false},
        {"auto", Method::Auto, false},
        {"original", Method::Original, true},
    };
#else
    static const std::vector<MethodSpec> table = {
        {"kmp", Method::Kmp, true},
        {"kmp_fast", Method::KmpFast, true},
        {"naive", Method::Naive, true},
        {"nielsen", Method::Nielsen, true},
        {"lz", Method::Lz, true},
        {"main_lorentz", Method::MainLorentz, true},
        {"lyndon_tree", Method::LyndonTree, true},
        {"nss", Method::Nss, true},
        {"auto", Method::Auto, true},
        {"original", Method::Original, false},
    };
#endif
    return table;
}

bool is_predicate(Method method) {
    return method == Method::Kmp || method == Method::KmpFast || method == Method::Naive ||
           method == Method::Nielsen;
}

#ifndef ORIGINAL_BACKEND
RepetitionAlgorithm backend_algorithm(Method method) {
    switch (method) {
    case Method::Lz:
        return RepetitionAlgorithm::LzFactorization;
    case Method::MainLorentz:
        return RepetitionAlgorithm::MainLorentz;
    case Method::LyndonTree:
        return RepetitionAlgorithm::LyndonTree;
    case Method::Nss:
        return RepetitionAlgorithm::NssRuns;
    default:
        return RepetitionAlgorithm::Auto;
    }
}
#endif

// Computes the indicator for every rotation, then reads the S the scan asks
// for.  The full O(n) cost is inside the timed region even when S = 1, which is
// exactly the tradeoff the sweep is meant to price.
std::vector<bool> backend_indicator(const std::string &word, Method method) {
    std::vector<std::string> ignored;
    std::vector<std::vector<bool>> indicators;
#ifdef ORIGINAL_BACKEND
    (void)method;
    implicit_enumeration_single_word(word, ignored, indicators);
#else
    implicit_enumeration_single_word(word, ignored, indicators, backend_algorithm(method));
#endif
    return std::move(indicators.back());
}

// One measured operation.  `materialize` selects whether the accepted rotations
// are only checksummed (O(n) memory, so S = n stays feasible) or actually built
// as strings (Theta(S*n) memory, hence capped by the runner).
AcceptSink run_once(const Workload &workload, int scan, Method method, bool materialize,
                    std::uint64_t target_count = 0) {
    const int length = static_cast<int>(workload.word.size());
    AcceptSink sink;
    std::vector<std::string> materialized;
    if (materialize)
        materialized.reserve(static_cast<std::size_t>(scan));

    if (is_predicate(method)) {
        const std::string doubled = workload.word + workload.word;
        const char *base = doubled.data();
        std::vector<int> scratch;
        scratch.reserve(static_cast<std::size_t>(length));
        for (int step = 0; step < scan; ++step) {
            sink.scanned = static_cast<std::uint64_t>(step + 1);
            int rotation = workload.rotation_start + step;
            if (rotation >= length)
                rotation -= length;
            const char *window = base + rotation;
            bool unbordered = false;
            switch (method) {
            case Method::Kmp:
                unbordered = kmp_unbordered(window, length, scratch);
                break;
            case Method::KmpFast:
                unbordered = kmp_fast_unbordered(window, length, scratch);
                break;
            case Method::Naive:
                unbordered = naive_unbordered(window, length);
                break;
            case Method::Nielsen:
#ifndef ORIGINAL_BACKEND
                unbordered = nielsen_is_unbordered_ptr(window, length);
#endif
                break;
            default:
                break;
            }
            if (unbordered) {
                sink.accept_index(rotation);
                if (materialize)
                    materialized.emplace_back(window, window + length);
                if (target_count != 0 && sink.count >= target_count)
                    break;
            }
        }
    } else {
        const std::vector<bool> indicator = backend_indicator(workload.word, method);
        for (int step = 0; step < scan; ++step) {
            sink.scanned = static_cast<std::uint64_t>(step + 1);
            int rotation = workload.rotation_start + step;
            if (rotation >= length)
                rotation -= length;
            if (indicator[rotation]) {
                sink.accept_index(rotation);
                if (materialize)
                    materialized.push_back(bench::rotate(workload.word, rotation));
                if (target_count != 0 && sink.count >= target_count)
                    break;
            }
        }
    }

    // Keep the materialized output observable so the optimizer cannot drop it.
    if (materialize && !materialized.empty()) {
        sink.hash = bench::hash_u64(sink.hash, materialized.back().size());
    }
    return sink;
}

std::vector<int> scan_points(int length, long long max_scan) {
    const long long cap = std::min<long long>(length, max_scan);
    std::vector<int> points;
    for (long long value = 1; value < cap; value *= 2) {
        points.push_back(static_cast<int>(value));
    }
    if (cap >= 1)
        points.push_back(static_cast<int>(cap));
    return points;
}

// ------------------------------------------------------------- validation --

#ifndef ORIGINAL_BACKEND

bool reference_unbordered(const char *data, int length) {
    for (int border = 1; border < length; ++border) {
        bool equal = true;
        for (int index = 0; index < border; ++index) {
            if (data[index] != data[length - border + index]) {
                equal = false;
                break;
            }
        }
        if (equal)
            return false;
    }
    return true;
}

void validate_predicates(int sigma, int max_length) {
    std::vector<int> scratch;
    for (int length = 2; length <= max_length; ++length) {
        const long long total = [&] {
            long long value = 1;
            for (int index = 0; index < length; ++index)
                value *= sigma;
            return value;
        }();
        std::string word(length, 'a');
        for (long long code = 0; code < total; ++code) {
            long long rest = code;
            for (int index = 0; index < length; ++index) {
                word[index] = static_cast<char>('a' + rest % sigma);
                rest /= sigma;
            }
            const std::string doubled = word + word;
            for (int rotation = 0; rotation < length; ++rotation) {
                const char *window = doubled.data() + rotation;
                const bool expected = reference_unbordered(window, length);
                if (kmp_unbordered(window, length, scratch) != expected ||
                    kmp_fast_unbordered(window, length, scratch) != expected ||
                    naive_unbordered(window, length) != expected ||
                    nielsen_is_unbordered_ptr(window, length) != expected) {
                    throw std::runtime_error("predicate disagreement on '" + word + "' rotation " +
                                             std::to_string(rotation));
                }
            }
        }
    }
}

void validate_backends(int sigma, int max_length) {
    for (int length = 2; length <= max_length; ++length) {
        const long long total = [&] {
            long long value = 1;
            for (int index = 0; index < length; ++index)
                value *= sigma;
            return value;
        }();
        std::string word(length, 'a');
        for (long long code = 0; code < total; ++code) {
            long long rest = code;
            for (int index = 0; index < length; ++index) {
                word[index] = static_cast<char>('a' + rest % sigma);
                rest /= sigma;
            }
            if (!bench::is_primitive(word))
                continue;
            const std::string doubled = word + word;
            std::vector<bool> expected(length, false);
            for (int rotation = 0; rotation < length; ++rotation) {
                expected[rotation] = reference_unbordered(doubled.data() + rotation, length);
            }
            for (Method method :
                 {Method::Lz, Method::MainLorentz, Method::LyndonTree, Method::Nss, Method::Auto}) {
                if (backend_indicator(word, method) != expected) {
                    throw std::runtime_error("backend disagreement on '" + word + "'");
                }
            }
        }
    }
}

void validate_families() {
    for (Family family : {Family::Uniform, Family::Fibonacci, Family::ThueMorse,
                          Family::NearPeriodic, Family::AlmostUnary}) {
        for (int sigma : {2, 3}) {
            if (bench::effective_sigma(family, sigma) != sigma)
                continue;
            for (int length : {31, 64, 127, 256}) {
                for (unsigned seed : {1u, 2u, 3u}) {
                    const Workload workload = bench::make_workload(family, sigma, length, seed);
                    if (!bench::is_primitive(workload.word)) {
                        throw std::runtime_error(std::string("imprimitive workload from family ") +
                                                 bench::family_name(family));
                    }
                    std::uint64_t reference_hash = 0;
                    bool have_reference = false;
                    for (const MethodSpec &spec : method_table()) {
                        if (!spec.available)
                            continue;
                        for (bool materialize : {false, true}) {
                            const AcceptSink sink =
                                run_once(workload, length, spec.method, materialize);
                            const std::uint64_t observed = materialize ? sink.count : sink.hash;
                            (void)observed;
                            if (!materialize) {
                                if (!have_reference) {
                                    reference_hash = sink.hash;
                                    have_reference = true;
                                } else if (sink.hash != reference_hash) {
                                    throw std::runtime_error(std::string("method ") + spec.name +
                                                             " disagrees on family " +
                                                             bench::family_name(family) +
                                                             " n=" + std::to_string(length));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

#endif // ORIGINAL_BACKEND

// ------------------------------------------------------------------- main --

struct Options {
    std::string method = "kmp";
    std::string family = "uniform";
    int sigma = 3;
    int n = 1000;
    unsigned seed = 1;
    bool materialize = false;
    // If non-zero, stop after exactly this many accepted rotations (or after
    // the scan cap if the word contains fewer).  This is a secondary mode for
    // the teacher's "same amount of output" protocol; the default sweep still
    // uses a fixed scan length S so backend setup and predicate work are both
    // exposed directly.
    std::uint64_t target_count = 0;
    int repeats = 3;
    double deadline_seconds = 0.0;
    double min_span_ms = 5.0;
    long long max_scan = 1LL << 62;
    bool header = false;
    std::string platform = "unknown";
    int pin_core = -1;
};

bool parse_options(int argc, char **argv, Options &options) {
    std::map<std::string, std::string> values;
    for (int index = 2; index < argc; ++index) {
        std::string key = argv[index];
        if (key.rfind("--", 0) != 0)
            return false;
        if (key == "--header") {
            options.header = true;
            continue;
        }
        if (index + 1 >= argc)
            return false;
        values[key.substr(2)] = argv[++index];
    }
    for (const auto &entry : values) {
        const std::string &key = entry.first;
        const std::string &value = entry.second;
        if (key == "method")
            options.method = value;
        else if (key == "family")
            options.family = value;
        else if (key == "sigma")
            options.sigma = std::stoi(value);
        else if (key == "n")
            options.n = std::stoi(value);
        else if (key == "seed")
            options.seed = static_cast<unsigned>(std::stoul(value));
        else if (key == "mode")
            options.materialize = (value == "materialize");
        else if (key == "target-count")
            options.target_count = std::stoull(value);
        else if (key == "repeats")
            options.repeats = std::stoi(value);
        else if (key == "deadline-sec")
            options.deadline_seconds = std::stod(value);
        else if (key == "min-span-ms")
            options.min_span_ms = std::stod(value);
        else if (key == "max-scan")
            options.max_scan = std::stoll(value);
        else if (key == "platform")
            options.platform = value;
        else if (key == "pin-core")
            options.pin_core = std::stoi(value);
        else
            return false;
    }
    return true;
}

#ifdef BENCH_COUNTERS
const char *kHeader = "platform,build,method,family,sigma,n,seed,mode,scan,"
                      "accept_count,word_hash,accept_hash,"
                      "char_cmp,cells,coverage_marks,coverage_probes,repetitions,"
                      "lz_factors,ml_calls,sa_calls,heuristic_chars";
#else
const char *kHeader = "platform,build,method,family,sigma,n,seed,mode,scan,repeat,"
                      "ns_per_op,inner_iters,accept_count,word_hash,accept_hash";
#endif

#ifdef ORIGINAL_BACKEND
constexpr const char *kBuild = "original";
#else
constexpr const char *kBuild = "optimized";
#endif

int run(const Options &options) {
    Family family;
    if (!bench::parse_family(options.family, family)) {
        std::cerr << "unknown family: " << options.family << "\n";
        return 2;
    }
    const MethodSpec *spec = nullptr;
    for (const MethodSpec &candidate : method_table()) {
        if (options.method == candidate.name)
            spec = &candidate;
    }
    if (spec == nullptr) {
        std::cerr << "unknown method: " << options.method << "\n";
        return 2;
    }
    if (!spec->available) {
        std::cerr << "method " << options.method << " is not present in the " << kBuild
                  << " build\n";
        return 3;
    }

    if (!pin_to_core(options.pin_core)) {
        std::cerr << "could not pin to core " << options.pin_core << "\n";
        return 5;
    }

    const Workload workload = bench::make_workload(family, options.sigma, options.n, options.seed);
    const auto process_begin = bench::Clock::now();
    const char *mode_name =
        options.target_count != 0 ? "target" : (options.materialize ? "materialize" : "decide");

    if (options.header)
        std::cout << kHeader << "\n";

#ifndef BENCH_COUNTERS
    bool warmed = false;
#endif
    std::vector<int> points =
        options.target_count == 0
            ? scan_points(options.n, options.max_scan)
            : std::vector<int>{static_cast<int>(std::min<long long>(options.n, options.max_scan))};
    for (int scan : points) {
        if (options.deadline_seconds > 0.0) {
            const double elapsed =
                std::chrono::duration<double>(bench::Clock::now() - process_begin).count();
            if (elapsed > options.deadline_seconds)
                break;
        }

#ifdef BENCH_COUNTERS
        // Counted build: no timing, one exact accounting pass per scan point.
        bench_counters::current().reset();
        const AcceptSink sink =
            run_once(workload, scan, spec->method, options.materialize, options.target_count);
        if (options.target_count != 0 && sink.count != options.target_count) {
            std::cerr << "target-count " << options.target_count << " was not reached (only "
                      << sink.count << " accepted rotations in the scan cap)\n";
            return 6;
        }
        const std::uint64_t reported_scan =
            options.target_count != 0 ? sink.scanned : static_cast<std::uint64_t>(scan);
        const bench_counters::Counters &counters = bench_counters::current();
        std::cout << options.platform << ',' << kBuild << ',' << spec->name << ','
                  << bench::family_name(family) << ',' << workload.sigma << ',' << options.n << ','
                  << options.seed << ',' << mode_name << ',' << reported_scan << ',' << sink.count
                  << ',' << workload.word_hash << ',' << sink.hash << ',' << counters.char_cmp
                  << ',' << counters.cells << ',' << counters.coverage_marks << ','
                  << counters.coverage_probes << ',' << counters.repetitions << ','
                  << counters.lz_factors << ',' << counters.ml_calls << ',' << counters.sa_calls
                  << ',' << counters.heuristic_chars << '\n';
        continue;
#else
        // Discarded warm-up: the first touch of a fresh arena is charged to
        // whichever method happens to run first, and process-level shuffling
        // alone does not remove that with a small number of seeds.
        //
        // In decide mode every allocation is O(n) and independent of the scan
        // length, so one warm-up per process suffices and repeating it at each
        // scan point just doubles the run.  In materialize mode the output
        // vector grows with the scan, so each point needs its own.
        if (options.materialize || !warmed) {
            run_once(workload, scan, spec->method, options.materialize, options.target_count);
            warmed = true;
        }

        bool have_reference = false;
        AcceptSink reference;
        for (int repeat = 0; repeat < options.repeats; ++repeat) {
            AcceptSink sink;
            const bench::Timing timing = bench::time_operation(
                [&] {
                    sink = run_once(workload, scan, spec->method, options.materialize,
                                    options.target_count);
                },
                options.min_span_ms);
            if (!have_reference) {
                reference = sink;
                have_reference = true;
                if (options.target_count != 0 && sink.count != options.target_count) {
                    std::cerr << "target-count " << options.target_count
                              << " was not reached (only " << sink.count
                              << " accepted rotations in the scan cap)\n";
                    return 6;
                }
            } else if (sink.hash != reference.hash || sink.count != reference.count) {
                std::cerr << "nondeterministic result at scan=" << scan << "\n";
                return 4;
            }
            std::cout << options.platform << ',' << kBuild << ',' << spec->name << ','
                      << bench::family_name(family) << ',' << workload.sigma << ',' << options.n
                      << ',' << options.seed << ',' << mode_name << ','
                      << (options.target_count != 0 ? sink.scanned
                                                    : static_cast<std::uint64_t>(scan))
                      << ',' << repeat << ',' << timing.nanoseconds_per_op << ','
                      << timing.inner_iterations << ',' << sink.count << ',' << workload.word_hash
                      << ',' << sink.hash << '\n';
        }
        // Rows are emitted in ascending scan order and flushed, so a process
        // killed by the runner's hard timeout still yields every scan point it
        // finished.  A single scan point can outlive any deadline (naive is
        // quadratic per candidate on Sturmian input), and the deadline check
        // above only fires between points.
        std::cout.flush();
#endif
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    const std::string command = argc >= 2 ? argv[1] : "";

    if (command == "validate") {
#ifdef ORIGINAL_BACKEND
        std::cout << "validate is only available in the optimized build\n";
        return 0;
#else
        try {
            validate_predicates(2, 12);
            validate_predicates(3, 9);
            validate_backends(2, 12);
            validate_backends(3, 8);
            validate_families();
        } catch (const std::exception &error) {
            std::cerr << "validation failed: " << error.what() << "\n";
            return 1;
        }
        std::cout << "validated\n";
        return 0;
#endif
    }

    if (command == "methods") {
        for (const MethodSpec &spec : method_table()) {
            if (spec.available)
                std::cout << spec.name << "\n";
        }
        return 0;
    }

    if (command != "run") {
        std::cerr << "usage:\n"
                  << "  scan_sweep_bench validate\n"
                  << "  scan_sweep_bench methods\n"
                  << "  scan_sweep_bench run --method M --family F --sigma S --n N --seed s\n"
                  << "        [--mode decide|materialize] [--repeats R] [--deadline-sec D]\n"
                  << "        [--min-span-ms X] [--max-scan S] [--target-count K]\n"
                  << "        [--platform NAME] [--header]\n";
        return 2;
    }

    Options options;
    if (!parse_options(argc, argv, options)) {
        std::cerr << "malformed arguments\n";
        return 2;
    }
    try {
        return run(options);
    } catch (const std::exception &error) {
        std::cerr << "run failed: " << error.what() << "\n";
        return 1;
    }
}
