#pragma once
// Command-line argument parsing: sizes with suffixes (k/m/b/g/t), thread
// count, the .db path or --print (neither: count only), segment width,
// --tune knobs. The automatic sizes are decided later, in tuning.hpp
// (plan_sieve).

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>

#include <zstd.h>

#include "block_file.hpp" // has_db_suffix

struct Options {
    uint64_t limit = 0;                 // N: sieve up to N (inclusive)
    unsigned threads = 0;                // 0 => auto (hardware_concurrency)
    // -o/--output: the .db to write (its PATH must end in .db). --print: the
    // primes on stdout, one per line. Neither (the default): count only.
    std::string output;
    bool print = false;
    // -s: numeric width per segment, used as given (tuning.hpp only rounds
    // it to whole words, and to a power of 2 in bytes for the sparse ring).
    // Without -s, plan_sieve sizes the segment from the caches.
    uint64_t segment_width = 0;
    bool segment_width_set = false;      // true once -s/--segment-width is parsed
    bool show_help = false;

    // .db only (SQLite + zstd gap encoding, see gap_block_sink.hpp /
    // sqlite_prime_store.hpp).
    uint64_t db_block_size = 65536;      // primes per compressed block
    int zstd_level = 1;                  // docs/RESEARCH.md#--zstd-level-default-1-kept-2026-09-28

    // --l2-bytes / --l1-bytes: the cache sizes to use instead of sysfs's
    // (cpu_cache.hpp), 0 = detect. For a container or VM whose sysfs is
    // missing or wrong; they only change how the segment and the sub-block
    // are sized at startup.
    uint64_t l2_bytes_override = 0;
    uint64_t l1_bytes_override = 0;

    // --max-mem: the memory the run may take, in bytes (0 = no limit). Not
    // set: 90% of the available RAM. Every thread keeps its own ring of the
    // ~pi(sqrt N) sparse primes (1.5 GiB each at the 64-bit ceiling), so
    // main() runs fewer threads when they wouldn't fit (tuning.hpp's
    // cap_threads_by_memory).
    uint64_t max_mem = 0;
    bool max_mem_set = false;

    // --start N0 sieves just [N0, N] (see main()). --debug-idle prints how
    // far apart the threads finished.
    uint64_t start = 0;
    bool debug_idle = false;

    // --tune key=value (see print_usage): tier cutoffs as fractions (den ==
    // 0: the automatic choice) and two switches, for a known machine.
    struct Fraction {
        uint64_t num = 0;
        uint64_t den = 0;
    };
    Fraction tune_small;  // small/med64 cutoff, as a/b of the sub-block, default 1/1; in [0, 1]
    Fraction tune_med64;  // med64/medium cutoff, default 1/6 (0 = no med64 tier)
    Fraction tune_sparse; // medium/sparse cutoff, default 1/1, 1/2 or 1/4 (tuning.hpp); in (0, 1]
    Fraction tune_subblock; // small-tier sub-block as a/b of the L1d, default 1/2 (1/1 one thread per core); in (0, 1]
    int medium_nta = -1; // medium-tier prefetchnta: -1 auto (L3 gate), 1 on, 0 off
    int huge = -1;       // sparse ring arenas as 2 MiB huge pages: -1 auto (one thread per core), 1 on, 0 off
};

// Interprets suffixes: k=1e3 m=1e6 b=g=1e9 (short scale billion) t=1e12
// Also accepts scientific notation (1e11, 2.5e15) and plain numbers
// (100000000000). Parsed exactly, in integers (a double rounds odd values
// above 2^53). The result must be a whole number (1.5k is fine, 2.5 is an
// error) that fits in 64 bits.
//
// A value past 2^64 - 1 throws SizeOutOfRange, its own type, so parse_args
// can name the largest N (MAX_LIMIT below) instead of the 64-bit bound.
struct SizeOutOfRange : std::runtime_error {
    using std::runtime_error::runtime_error;
};
inline uint64_t parse_size(const std::string& raw) {
    const auto invalid = [&] { return std::runtime_error("invalid size value: " + raw); };
    const auto out_of_range = [&] {
        return SizeOutOfRange("size out of range: " + raw + " (at most " + std::to_string(UINT64_MAX) + " = 2^64 - 1)");
    };
    if (raw.empty()) throw std::runtime_error("empty size value");
    std::string s = raw;
    int exp10 = 0;
    char last = s.back();
    if (std::isalpha(static_cast<unsigned char>(last))) {
        switch (std::tolower(static_cast<unsigned char>(last))) {
            case 'k': exp10 = 3; break;
            case 'm': exp10 = 6; break;
            case 'b': exp10 = 9; break;    // short scale billion (10^9)
            case 'g': exp10 = 9; break;    // giga, alias for b
            case 't': exp10 = 12; break;
            default: throw std::runtime_error("unknown size suffix: " + raw);
        }
        s.pop_back();
    }

    // mantissa digits (integer and fractional part) as one integer
    using u128 = unsigned __int128;
    constexpr u128 MANT_CAP = u128{1} << 120;
    u128 mant = 0;
    bool any_digit = false;
    size_t i = 0;
    for (bool frac = false; i < s.size(); ++i) {
        char c = s[i];
        if (c == '.' && !frac) { frac = true; continue; }
        if (!std::isdigit(static_cast<unsigned char>(c))) break;
        if (mant >= MANT_CAP) throw out_of_range();
        mant = mant * 10 + static_cast<unsigned>(c - '0');
        any_digit = true;
        if (frac) --exp10;
    }
    if (!any_digit) throw invalid();
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        bool neg = false;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) neg = s[i++] == '-';
        int e = 0;
        size_t first = i;
        for (; i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])); ++i) {
            if (e > 1000) throw out_of_range();
            e = e * 10 + (s[i] - '0');
        }
        if (i == first) throw invalid();
        exp10 += neg ? -e : e;
    }
    if (i != s.size()) throw invalid();

    for (; exp10 < 0; ++exp10) {
        if (mant % 10 != 0) throw std::runtime_error("size is not a whole number: " + raw);
        mant /= 10;
    }
    for (; exp10 > 0; --exp10) {
        if (mant > UINT64_MAX) throw out_of_range();
        mant *= 10;
    }
    if (mant > UINT64_MAX) throw out_of_range();
    return static_cast<uint64_t>(mant);
}

// The largest N. Activation computes p * m up to start + 14p (the sparse
// tier's mod-2310 multiplier moves up to 13 past ceil(start / p): the largest
// gap between residues coprime to 2310 is 14), with p up to sqrt(N) < 2^32 and
// start up to N + 30, so N needs 2^32 * 14 + 30 of headroom below 2^64
// (primesieve's 2^64 - 2^32 * 10 is not enough here).
inline constexpr uint64_t MAX_LIMIT = UINT64_MAX - 16 * (uint64_t{1} << 32);
inline std::string max_limit_text() { return std::to_string(MAX_LIMIT) + " = 2^64 - 2^32 * 16"; }

// --db-block-size bounds: each writer thread buffers ~10 bytes per prime of a
// block (GapBlockSink), and nth_prime decodes a whole block per query.
inline constexpr uint64_t MAX_DB_BLOCK_SIZE = uint64_t{1} << 22;

// -s bound: a 16 MiB segment, the widest the tiers support (segment_sieve.hpp's
// MAX_SEG_K_WIDTH, 2^27 wheel indices of 30/8 numbers each).
inline constexpr uint64_t MAX_SEGMENT_WIDTH = (uint64_t{1} << 27) / 8 * 30;
// --l1-bytes / --l2-bytes bound: far above any cache, low enough that the
// sizes derived from them (32 x L1d, in bits) can't overflow.
inline constexpr uint64_t MAX_CACHE_BYTES = uint64_t{1} << 30;

// Strict signed integer for --zstd-level, within zstd's own range
// (ZSTD_minCLevel()..ZSTD_maxCLevel(), negative levels being zstd's fast
// modes).
inline int parse_zstd_level(const std::string& v) {
    const size_t digits = v.size() - (!v.empty() && v[0] == '-' ? 1 : 0);
    if (digits == 0 || digits > 7 ||
        !std::all_of(v.begin() + (v.size() - digits), v.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
        throw std::runtime_error("invalid zstd level: " + v);
    const int level = std::stoi(v);
    if (level < ZSTD_minCLevel() || level > ZSTD_maxCLevel())
        throw std::runtime_error("zstd level out of range: " + v + " (" + std::to_string(ZSTD_minCLevel()) + ".." +
                                 std::to_string(ZSTD_maxCLevel()) + ")");
    return level;
}

// Strict unsigned count for -t (std::stoul alone would wrap "-1").
inline unsigned parse_threads(const std::string& v) {
    if (v.empty() || v.size() > 6 || !std::all_of(v.begin(), v.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
        throw std::runtime_error("invalid thread count: " + v);
    return static_cast<unsigned>(std::stoul(v));
}

// "a/b" or "a" (= a/1), for --tune's cutoff fractions.
inline Options::Fraction parse_fraction(const std::string& key, const std::string& v) {
    Options::Fraction f;
    const size_t slash = v.find('/');
    const std::string n = v.substr(0, slash);
    const std::string d = slash == std::string::npos ? "1" : v.substr(slash + 1);
    try {
        size_t pn = 0, pd = 0;
        f.num = std::stoull(n, &pn);
        f.den = std::stoull(d, &pd);
        if (pn != n.size() || pd != d.size()) throw std::runtime_error("");
    } catch (const std::exception&) {
        throw std::runtime_error("--tune " + key + ": expected an a/b fraction, not '" + v + "'");
    }
    if (f.den == 0) throw std::runtime_error("--tune " + key + ": zero denominator");
    return f;
}

inline bool parse_switch(const std::string& key, const std::string& v, const char* on, const char* off) {
    if (v == on) return true;
    if (v == off) return false;
    throw std::runtime_error("--tune " + key + ": expected " + on + " or " + off + ", not '" + v + "'");
}

inline void parse_tune(Options& opt, const std::string& kv) {
    const size_t eq = kv.find('=');
    if (eq == std::string::npos) throw std::runtime_error("--tune expects key=value, not '" + kv + "'");
    const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
    if (k == "small") {
        // At most the sub-block: a small prime's last turn spills into the
        // next sub-block only (SegmentSieve::sieve_small).
        opt.tune_small = parse_fraction(k, v);
        if (opt.tune_small.num > opt.tune_small.den)
            throw std::runtime_error("--tune small: expected a fraction in [0, 1], not '" + v + "'");
    }
    else if (k == "med64") opt.tune_med64 = parse_fraction(k, v);
    else if (k == "sparse") {
        // Lowering only: the dense tiers' state is sized for p < the segment
        // width (SegmentSieve's constructor), so a/b above 1 can't be honoured,
        // and 0 would send every base prime to the bucket ring.
        opt.tune_sparse = parse_fraction(k, v);
        if (opt.tune_sparse.num == 0 || opt.tune_sparse.num > opt.tune_sparse.den)
            throw std::runtime_error("--tune sparse: expected a fraction in (0, 1], not '" + v + "'");
    }
    else if (k == "subblock") {
        opt.tune_subblock = parse_fraction(k, v);
        if (opt.tune_subblock.num == 0 || opt.tune_subblock.num > opt.tune_subblock.den)
            throw std::runtime_error("--tune subblock: expected a fraction in (0, 1], not '" + v + "'");
    }
    else if (k == "medium_nta") opt.medium_nta = parse_switch(k, v, "1", "0") ? 1 : 0;
    else if (k == "huge") opt.huge = parse_switch(k, v, "1", "0") ? 1 : 0;
    else throw std::runtime_error("--tune: unknown key '" + k + "' (small, med64, sparse, subblock, medium_nta, huge)");
}

inline void print_usage(const char* prog) {
    std::fprintf(stderr,
        "Usage: %s N [options]\n"
        "\n"
        "Segmented, parallel Sieve of Eratosthenes. By default it only counts\n"
        "the primes up to N (inclusive). With -o it stores them in a compact\n"
        "indexed database (PATH.db, an SQLite index, and PATH.blk, the gaps\n"
        "between consecutive primes 1-byte encoded and zstd-compressed in\n"
        "blocks), queryable by position or value with the nth_prime binary.\n"
        "With --print it prints them on stdout, one per line.\n"
        "\n"
        "Options:\n"
        "  N                      Upper limit. Accepts k/m/b/g/t suffixes\n"
        "                         (b = g = billion = 1e9) and 1e11-style\n"
        "                         notation. E.g. 100b = 1e11.\n"
        "  -o, --output PATH.db   Write the primes to PATH.db and PATH.blk\n"
        "                         (see above)\n"
        "      --print            Print the primes on stdout, one per line\n"
        "  -t, --threads N        Number of threads (default: available cores)\n"
        "  -s, --segment-width N  Numeric width of each segment\n"
        "                         (default: auto, derived from N and the L2;\n"
        "                         at most 503316480, a 16 MiB segment)\n"
        "      --db-block-size N  Primes per compressed block in .db mode\n"
        "                         (default: 65536; at most 4194304)\n"
        "      --zstd-level N     zstd compression level in .db mode\n"
        "                         (default: 1)\n"
        "      --l2-bytes N       Force the L2 size used for the automatic\n"
        "                         segment width (default: auto-detected via\n"
        "                         /sys; use it if detection fails, e.g.\n"
        "                         inside a container)\n"
        "      --l1-bytes N       Force the L1 (data) size used for the small\n"
        "                         primes' sub-block (same case as --l2-bytes)\n"
        "      --max-mem N        Memory the run may take, in bytes, e.g. 8g\n"
        "                         (default: 90%% of the available RAM; 0 = no\n"
        "                         limit). Fewer threads run when they wouldn't\n"
        "                         fit: each keeps ~8 bytes per prime up to sqrt(N)\n"
        "  -h, --help             Show this help\n"
        "\n"
        "Ranges and benchmarking:\n"
        "      --start N0         Sieve only [N0, N]: the count is that range's,\n"
        "                         not pi(N). E.g. N = 1e15 with\n"
        "                         --start 990e12 is the last 1%%. With -o or\n"
        "                         --print, only those primes (in a .db, their\n"
        "                         positions start at the first prime >= N0)\n"
        "      --debug-idle       Print how far apart the threads finished\n"
        "\n"
        "Fine tuning (--tune key=value, repeatable; see docs/RESEARCH.md):\n"
        "      small=a/b          Small/med64 cutoff, as a/b of the L1 sub-block, in\n"
        "                         [0, 1] (default 1/1: the whole sub-block)\n"
        "      med64=a/b          med64/medium cutoff (default 1/6; 0 = no med64)\n"
        "      sparse=a/b         Medium/sparse cutoff, in (0, 1] (default 1/1;\n"
        "                         5/8 once sqrt(N) passes the segment width, and\n"
        "                         1/2 from 512 KiB and 1/4 from 1 MiB of L2 per\n"
        "                         thread, or 1/2 from 1.5 MiB and 1/4 from 4 MiB of\n"
        "                         L3 per active thread)\n"
        "      subblock=a/b       Small-tier sub-block, as a/b of the L1d (default 1/2;\n"
        "                         1/1 with one thread per core)\n"
        "      medium_nta=1|0     Force medium-tier prefetchnta on/off (default:\n"
        "                         on once its state outgrows the L3 share)\n"
        "      huge=1|0           Sparse ring arenas as 2 MiB huge pages (default:\n"
        "                         on with one thread per core)\n"
        "\n"
        "Examples:\n"
        "  %s 100b -t 12\n"
        "  %s 100b -o primes_100b.db -t 12\n"
        "  %s 1000000 --print > primes_1M.txt\n"
        "  %s 1e15 --start 990e12 --debug-idle\n"
        "  %s 1e18 --start 999999e12 -o tail.db\n",
        prog, prog, prog, prog, prog, prog);
}

inline Options parse_args(int argc, char** argv) {
    Options opt;
    auto need_value = [&](int& i, const char* name) -> std::string {
        if (i + 1 >= argc) throw std::runtime_error(std::string("missing value for ") + name);
        return argv[++i];
    };

    bool has_limit = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "-h" || a == "--help") {
            opt.show_help = true;
        } else if (a == "-o" || a == "--output") {
            opt.output = need_value(i, a.c_str());
        } else if (a == "--print") {
            opt.print = true;
        } else if (a == "-t" || a == "--threads") {
            opt.threads = parse_threads(need_value(i, a.c_str()));
        } else if (a == "-s" || a == "--segment-width") {
            const std::string v = need_value(i, a.c_str());
            opt.segment_width = parse_size(v);
            opt.segment_width_set = true;
            if (opt.segment_width > MAX_SEGMENT_WIDTH)
                throw std::runtime_error("-s too large: " + v + " (at most " + std::to_string(MAX_SEGMENT_WIDTH) +
                                         ", a 16 MiB segment)");
        } else if (a == "--db-block-size") {
            const std::string v = need_value(i, a.c_str());
            opt.db_block_size = parse_size(v);
            if (opt.db_block_size == 0 || opt.db_block_size > MAX_DB_BLOCK_SIZE)
                throw std::runtime_error("--db-block-size out of range: " + v + " (1 to " +
                                         std::to_string(MAX_DB_BLOCK_SIZE) + " primes per block)");
        } else if (a == "--zstd-level") {
            opt.zstd_level = parse_zstd_level(need_value(i, a.c_str()));
        } else if (a == "--max-mem") {
            opt.max_mem = parse_size(need_value(i, a.c_str()));
            opt.max_mem_set = true;
        } else if (a == "--l2-bytes" || a == "--l1-bytes") {
            const std::string v = need_value(i, a.c_str());
            const uint64_t bytes = parse_size(v);
            if (bytes > MAX_CACHE_BYTES)
                throw std::runtime_error(a + " too large: " + v + " (at most " + std::to_string(MAX_CACHE_BYTES) + ")");
            (a == "--l2-bytes" ? opt.l2_bytes_override : opt.l1_bytes_override) = bytes;
        } else if (a == "--start") {
            const std::string v = need_value(i, a.c_str());
            try {
                opt.start = parse_size(v);
            } catch (const SizeOutOfRange&) {
                throw std::runtime_error("--start too large: " + v + " (it must be below N, and N is at most " +
                                         max_limit_text() + ")");
            }
        } else if (a == "--debug-idle") {
            opt.debug_idle = true;
        } else if (a == "--tune") {
            parse_tune(opt, need_value(i, a.c_str()));
        } else if (!a.empty() && a[0] != '-' && !has_limit) {
            // N is positional, as in primesieve; a second positional falls
            // through to "unknown argument".
            try {
                opt.limit = parse_size(a);
            } catch (const SizeOutOfRange&) {
                throw std::runtime_error("N too large: " + a + " (at most " + max_limit_text() + ")");
            }
            has_limit = true;
        } else {
            throw std::runtime_error("unknown argument: " + a);
        }
    }

    if (opt.show_help) return opt;

    if (!has_limit) throw std::runtime_error("missing N (upper limit)");
    if (opt.limit > MAX_LIMIT)
        throw std::runtime_error("N too large: " + std::to_string(opt.limit) + " (at most " + max_limit_text() + ")");
    if (opt.start >= opt.limit && opt.start != 0)
        throw std::runtime_error("--start must be below N (" + std::to_string(opt.start) + " >= " +
                                 std::to_string(opt.limit) + ")");
    if (!opt.output.empty() && !has_db_suffix(opt.output))
        throw std::runtime_error("-o writes a database: '" + opt.output +
                                 "' must end in .db (--print prints the primes as text)");
    if (!opt.output.empty() && opt.print) throw std::runtime_error("-o and --print can't be combined");
    if (opt.threads == 0) {
        opt.threads = std::max(1u, std::thread::hardware_concurrency());
    }
    return opt;
}
