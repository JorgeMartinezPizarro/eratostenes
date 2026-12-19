// count: pi(N) from composites counted, not primes sieved one by one, on
// eratostenes' own base-prime sieve, up to sqrt(N) only.
//
// By default pi(N) comes from Gourdon's algorithm (see "Gourdon's algorithm"
// below), which splits the same special leaves another way; --lmo,
// --legendre, --groups and --p2-rec take the formula that follows.
//
// N past 2^64: Gourdon's arithmetic is 128-bit (so the terms past 2^63 are
// exact), and the base-prime sieve's window grows with isqrt(limit), so
// sqrt(N) may pass 2^32. Every quotient N / x a term divides further is kept
// below 2^64 or held in 128 bits: N / y (B's range, D's v) by y > N /
// MAX_LIMIT, A + C's X = N / p (past 2^64 from ~6e23) by floating division
// whose quotients, at most sqrt(N), stay exact below 2^52. That sets the
// ceiling, COUNT_MAX = 2^104 - 1 (~2.0e31); the RAM binds long before: the
// y-sized tables (the mu/lpf table, 3 bytes per number coprime to 30, D's
// tiers, the reciprocals, the primes listed), ~6 TB at 10^30 with the
// default alpha. With N below 2^64, y is capped at INT32_MAX (cut_y): the
// hard leaves' fast division takes 31-bit divisors, and y <= sqrt(N) < 2^32
// there anyway. Past 2^64 y may reach sqrt(N): the base-prime list holds
// 64-bit values. Gourdon's count index stops at max(y, N^(3/8)); the numbers
// past it up to sqrt(N) come from windows sieved as A + C and B go, so it
// takes ~10 bytes per 240 numbers up to there only.
//
// For any x, with T(x) = the primes <= x^(1/3) and S(x) = the primes in
// (x^(1/3), x^(1/2)], and c(1, x) = the composites in [1, x]:
//
//   pi(x) = x - 1 - c(1, x)
//   c(1, x) = M(x) - |T(x)| + P2(x)
//     M(x)  = the numbers in [1, x] with a prime factor in T(x):
//             inclusion-exclusion over T(x), sum (multiples of each p)
//             - sum (multiples of each pair) + sum (multiples of each trio)
//             - ...; minus |T(x)|, since each prime of T(x) is a multiple of
//             itself and not composite. M(x) = x - phi(x, |T(x)|), where
//             phi(x, b) counts the numbers in [1, x] divisible by none of
//             the first b primes.
//     P2(x) = the composites with no prime factor in T(x). All their prime
//             factors are > x^(1/3), so they have exactly two (three would
//             pass x): p * q with p in S(x) and p <= q <= x / p, that is, for
//             each p in S(x), the primes in [p, x / p]:
//             p(p, x / p) = pi(x / p) - pi(p - 1).
//
// The cut y: T may take the primes up to any y in [N^(1/3), N^(1/2)], not
// only N^(1/3): P2 stays two factors (three primes past y pass N), with S =
// the primes in (y, sqrt(N)]. --alpha sets y = alpha N^(1/3) (default: by
// N, see alpha_default; alpha_gourdon for Gourdon). A larger y shrinks both
// ranges sieved past sqrt(N), LMO's hard leaves [1, N / y) and P2's
// (sqrt(N), N / y], and grows the leaves counted one by one (ordinary and
// easy, about pi(y)^2 / 2).
//
// The values N / p lie in (sqrt(N), N / y]. Every pi(N / p) comes from
// one pass of eratostenes' segmented sieve over that range (p2_by_sieve):
// its own engine (SegmentSieve, every tier), each segment handed to a sink
// that reads the count at the N / p falling inside it. Memory: a segment
// per thread and the base primes up to N^(1/3), never a table up to
// N^(2/3). The primes up to sqrt(N) (for T, S and pi(p - 1)) come from the
// base sieve, with its count index for pi(v) at v <= sqrt(N).
//
// --p2-rec instead solves each pi(N / p) again by the same formula, with the
// primes up to sqrt(N / p) <= sqrt(N): the recursion ends where the value is
// at most sqrt(N), read from the count index. One level of recursion: one
// level down, x^(2/3) <= N^(4/9) < sqrt(N).
//
// T(x) takes the primes up to x^(1/3) inclusive, so that x = p^3 (8, 27,
// 125...) falls in M and not in a third factor of P2.
//
// phi(N, a), three ways (the same terms, grouped differently):
//
//   --lmo, Lagarias-Miller-Odlyzko: Legendre's tree (below) cut where the
//   product of its primes passes the cut y (phi_lmo; N^(1/3) and up). Node n (a squarefree
//   product of primes in (p_6, p_a]) stands for mu(n) phi(N / n, b); a node
//   n <= y is split, one with n > y is a leaf:
//     ordinary leaves: every n <= y, mu(n) phi(N / n, 6), from the table.
//     special leaves: n <= y < n p_i with p_6 < p_i < lpf(n), the value
//       -mu(n) phi(v, i - 1) at v = N / (n p_i) < N / y. Two kinds:
//       easy, v < p_i^2: phi(v, i - 1) = pi(v) - i + 2 (1 if v < p_i), and
//         v < sqrt(N) there, so pi(v) comes from the count index;
//       hard, v >= p_i^2 (only for p_i <= N^(1/4)): one segmented sieve over
//         [1, N / y) that crosses the primes off one at a time, counting
//         the numbers left; between p_(i-1) and p_i it reads phi(v, i - 1)
//         at every hard leaf of that level inside the segment.
//   About N^(2/3) work instead of the whole tree's ~N^0.92.
//
//   --groups: every group of primes of T(x) one by one, a group d = p1 * ...
//     * pk adding (-1)^k floor(x / d), walked by its largest prime; once the
//     next prime passes x / d, every later one does too, so the branch stops
//     there. One term per squarefree d <= x made of primes of T(x): about
//     0.03 x of them, linear in x.
//
//   --legendre, the whole of Legendre's recursion on the first b primes,
//     phi(x, b) = phi(x, b - 1) - phi(x / p_b, b - 1), unrolled as
//     phi(x, b) = phi(x, 6) - sum over i in (6, b] of phi(x / p_i, i - 1),
//   which lets whole subtrees end in one step:
//     a) the primorial table: phi(x, b) for b <= 6 is periodic modulo
//        2*3*5*7*11*13 = 30030, phi(x, 6) = (x div 30030) * 5760
//        + table[x mod 30030]: the 64 groups of those six primes in one read.
//     b) the count: if x < p_(b+1)^2, the numbers in [1, x] with no factor
//        among the first b primes are 1 and the primes in (p_b, x], so
//        phi(x, b) = pi(x) - b + 1, read from the sieve's count index when
//        x <= sqrt(N); and 1 when x < p_(b+1). In the loop, once
//        x / p_i < p_i, every remaining term is 1 (p_i <= x) or 0: counted at
//        once.
//
// Arithmetic is mod 2^64 (unsigned): the partial sums of the signed terms
// pass 2^63 near the top of the 64-bit range, the result never does. Past
// 2^64 - 1 (up to COUNT_MAX), or with --int128, Gourdon's algorithm runs on
// 128 bits: N and the sums in 128, the quotients it reads pi at below 2^64
// (see the top), the primes listed up to max(y, N^(3/8)) and read from the
// count index, or its windows, past that.

#include <algorithm>
#if defined(__AVX2__)
#include <immintrin.h>
#endif
#include <atomic>
#if defined(__linux__)
#include <sched.h>
#endif
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include "arg_parser.hpp"
#include "base_sieve.hpp"
#include "colors.hpp"
#include "plist.hpp"
#include "presieve.hpp"
#include "progress.hpp"
#include "segment_sieve.hpp"
#include "tuning.hpp"
#include "wheel.hpp"

namespace {

using u128 = unsigned __int128;
using i128 = __int128;

// count's parallel steps run on workers kept alive between them: creating and
// joining 11 std::threads took ~0.5 ms on Windows and WSL (0.14 ms on Linux),
// and a run has a dozen steps. run_workers(n, f) calls f(w) for w in [0, n),
// w = 0 on the calling thread, and returns once every call is done,
// rethrowing the first exception any of them raised. A step started from
// inside another one gets plain threads.
#ifndef WORKER_POOL_SET
#define WORKER_POOL_SET 1
#endif
class WorkerPool {
    std::mutex m_;
    std::condition_variable wake_, done_;
    std::vector<std::thread> th_; // worker id i + 1
    std::function<void(unsigned)> f_;
    unsigned n_ = 0, pending_ = 0;
    uint64_t gen_ = 0; // one per step
    bool stop_ = false, busy_ = false;
    std::exception_ptr err_;

    void loop(unsigned id, uint64_t seen) {
        std::unique_lock<std::mutex> lk(m_);
        for (;;) {
            wake_.wait(lk, [&] { return stop_ || gen_ != seen; });
            if (stop_) return;
            seen = gen_;
            if (id >= n_) continue;
            lk.unlock();
            std::exception_ptr e;
            try {
                f_(id);
            } catch (...) {
                e = std::current_exception();
            }
            lk.lock();
            if (e && !err_) err_ = e;
            if (--pending_ == 0) done_.notify_one();
        }
    }

  public:
    ~WorkerPool() {
        {
            std::lock_guard<std::mutex> lk(m_);
            stop_ = true;
        }
        wake_.notify_all();
        for (auto& t : th_) t.join();
    }
    template <typename F>
    void run(unsigned n, F& f) {
        std::unique_lock<std::mutex> lk(m_);
        if (busy_) { // nested
            lk.unlock();
            std::vector<std::thread> ps;
            for (unsigned w = 1; w < n; ++w) ps.emplace_back([&f, w] { f(w); });
            f(0u);
            for (auto& t : ps) t.join();
            return;
        }
        busy_ = true;
        while (th_.size() + 1 < n) th_.emplace_back(&WorkerPool::loop, this, static_cast<unsigned>(th_.size() + 1), gen_);
        f_ = [&f](unsigned w) { f(w); };
        n_ = n;
        pending_ = n - 1;
        err_ = nullptr;
        ++gen_;
        lk.unlock();
        wake_.notify_all();
        std::exception_ptr e0;
        try {
            f(0u);
        } catch (...) {
            e0 = std::current_exception();
        }
        lk.lock();
        done_.wait(lk, [&] { return pending_ == 0; });
        busy_ = false;
        f_ = nullptr;
        const std::exception_ptr e = e0 ? e0 : err_;
        lk.unlock();
        if (e) std::rethrow_exception(e);
    }
};
WorkerPool& worker_pool() {
    static WorkerPool pool;
    return pool;
}
template <typename F>
void run_workers(unsigned n, F&& f) {
    if (n <= 1) {
        f(0u);
    } else if constexpr (WORKER_POOL_SET) {
        worker_pool().run(n, f);
    } else {
        std::vector<std::thread> ps;
        for (unsigned w = 1; w < n; ++w) ps.emplace_back([&f, w] { f(w); });
        f(0u);
        for (auto& t : ps) t.join();
    }
}

// N's type: uint64_t up to 2^64 - 1, u128 past it (Gourdon only).
template <typename T>
constexpr bool WIDE = std::is_same_v<T, u128>;

// The largest N: A + C's reads past X = 2^64 divide in floating point
// (div_fp), exact for quotients below 2^52, and its quotients reach sqrt(N).
// Every other quotient stays below 2^64 or in 128 bits (see the top). Memory
// binds well before: ~6 TB at 10^30 with the default alpha.
constexpr u128 COUNT_MAX = (u128{1} << 104) - 1;

uint64_t icbrt(u128 n) {
    auto cube = [](uint64_t x) { return u128{x} * x * x; };
    uint64_t c = static_cast<uint64_t>(std::cbrt(static_cast<long double>(n)));
    while (c > 0 && cube(c) > n) --c;
    while (cube(c + 1) <= n) ++c;
    return c;
}
uint64_t isqrt(u128 n) {
    if (n <= UINT64_MAX) return ::isqrt(static_cast<uint64_t>(n)); // base_sieve.hpp's, in the global namespace
    uint64_t s = static_cast<uint64_t>(std::sqrt(static_cast<long double>(n)));
    while (u128{s} * s > n) --s;
    while (s < UINT64_MAX && u128{s + 1} * (s + 1) <= n) ++s;
    return s;
}

// isqrt(t) for t < 2^52: t is exact as a double and its rounded root within
// one of the exact one, so one correction each way, by products.
inline uint64_t isqrt52(uint64_t t) {
    uint64_t s = static_cast<uint64_t>(std::sqrt(static_cast<double>(t)));
    s -= s * s > t;
    s += (s + 1) * (s + 1) <= t;
    return s;
}

// floor(x / d) when it is below 2^64 (x < d 2^64): for a 128-bit x one divq,
// the same instruction as a 64-bit division.
inline uint64_t div64(uint64_t x, uint64_t d) { return x / d; }
inline uint64_t div64(u128 x, uint64_t d) {
#if defined(__x86_64__)
    uint64_t q, r;
    __asm__("divq %[d]" : "=a"(q), "=d"(r) : [d] "r"(d), "a"(static_cast<uint64_t>(x)), "d"(static_cast<uint64_t>(x >> 64)));
    return q;
#else
    return static_cast<uint64_t>(x / d);
#endif
}
// floor(x / d) by a double division, for any x (xd = x as a double, xl = x
// mod 2^64), d < 2^52 and a quotient below 2^52: the roundings are relative,
// so the double quotient is within (x / d) 2^-52 < 1 of the exact one, its
// truncation off by at most one, and the remainder x - q d, in (-d, 2d) and
// so exact from the low 64 bits, sets that right. Independent ones overlap,
// where divq runs one at a time on the core's divider (leaf_bits does the
// same by vectors).
#ifndef LMO_FPDIV_SET
#define LMO_FPDIV_SET 1
#endif
constexpr bool LMO_FPDIV = LMO_FPDIV_SET;
inline uint64_t div_fp(double xd, uint64_t xl, uint64_t d) {
    uint64_t q = static_cast<uint64_t>(static_cast<int64_t>(xd / static_cast<double>(static_cast<int64_t>(d))));
    const int64_t r = static_cast<int64_t>(xl - q * d);
    q += static_cast<uint64_t>(r >= static_cast<int64_t>(d)) - static_cast<uint64_t>(r < 0);
    return q;
}
// min(floor(x / d), cap), for any x.
template <typename T>
inline uint64_t div_cap(T x, uint64_t d, uint64_t cap) {
    if constexpr (WIDE<T>) {
        if (static_cast<uint64_t>(x >> 64) >= d) return cap;
    }
    return std::min(div64(x, d), cap);
}
// A signed 64-bit term (its true value below 2^63 in size, kept mod 2^64) in
// T's arithmetic: sign-extended for 128 bits.
template <typename T>
inline T term(uint64_t v) {
    return static_cast<T>(static_cast<int64_t>(v));
}
template <typename T>
inline bool fits64(T v) {
    if constexpr (WIDE<T>) return v <= UINT64_MAX;
    else return true;
}

std::string to_dec(u128 v) {
    std::string s;
    do {
        s.push_back(static_cast<char>('0' + static_cast<int>(v % 10)));
        v /= 10;
    } while (v);
    return std::string(s.rbegin(), s.rend());
}
std::string thousands(u128 v) {
    const std::string d = to_dec(v);
    std::string out;
    for (size_t i = 0; i < d.size(); ++i) {
        if (i && (d.size() - i) % 3 == 0) out.push_back(',');
        out.push_back(d[i]);
    }
    return out;
}
// A term of either width, signed: mod 2^64 for a 64-bit run, mod 2^128 wide.
std::string thousands_signed(u128 v, bool wide) {
    const i128 s = wide ? static_cast<i128>(v) : static_cast<i128>(static_cast<int64_t>(static_cast<uint64_t>(v)));
    return s < 0 ? "-" + thousands(static_cast<u128>(-s)) : thousands(static_cast<u128>(s));
}

// The primorial table: phi(x, b) for b <= TINY, the first six primes, from
// x's remainder modulo their product.
constexpr uint64_t TINY = 6;
class Tiny {
public:
    Tiny() {
        constexpr uint64_t PR[TINY] = {2, 3, 5, 7, 11, 13};
        for (uint64_t b = 1; b <= TINY; ++b) {
            t_[b].resize(PROD[b]);
            uint16_t c = 0;
            for (uint64_t r = 0; r < PROD[b]; ++r) {
                bool coprime = r > 0;
                for (uint64_t k = 0; k < b && coprime; ++k) coprime = r % PR[k] != 0;
                c = static_cast<uint16_t>(c + coprime);
                t_[b][r] = c; // phi(r, b): [1, r] inclusive
            }
        }
    }
    // Constant divisors per case: a multiply and a shift, not a division.
    uint64_t operator()(uint64_t x, uint64_t b) const {
        switch (b) {
            case 0: return x;
            case 1: return get<1>(x);
            case 2: return get<2>(x);
            case 3: return get<3>(x);
            case 4: return get<4>(x);
            case 5: return get<5>(x);
            default: return get<6>(x);
        }
    }
    // The same for a 128-bit x (by 128-bit divisions: only Phi0's few n
    // below N / 2^64 meet one).
    u128 wide(u128 x, uint64_t b) const {
        if (x <= UINT64_MAX) return (*this)(static_cast<uint64_t>(x), b);
        if (b == 0) return x;
        b = std::min(b, TINY);
        return x / PROD[b] * TOT[b] + t_[b][static_cast<uint64_t>(x % PROD[b])];
    }

    // The first b primes' product and how many residues are coprime to it;
    // the leaf wheel below picks one of them (LM_MOD, LM_SIZE).
    static constexpr uint64_t PROD[TINY + 1] = {1, 2, 6, 30, 210, 2310, 30030};
    static constexpr uint64_t TOT[TINY + 1] = {1, 1, 2, 8, 48, 480, 5760}; // phi(PROD[b], b)

private:
    template <uint64_t B>
    uint64_t get(uint64_t x) const {
        return x / PROD[B] * TOT[B] + t_[B][x % PROD[B]];
    }
    std::vector<uint16_t> t_[TINY + 1]; // t_[b][r] = phi(r, b), r < PROD[b]
};
// phi(x, b) from the primorial table, for x of either width.
template <typename T>
inline T tiny_at(const Tiny& tiny, T x, uint64_t b) {
    if constexpr (WIDE<T>) return tiny.wide(x, b);
    else return tiny(x, b);
}

// Counters, per thread.
struct Stats {
    uint64_t nodes_n = 0;   // phi nodes (with --groups: terms) of N itself
    uint64_t nodes_rec = 0; // ... of the pi(N / p) solved again
    uint64_t recursive = 0; // pi(N / p) solved again by the formula
    uint64_t trivial = 0;   // pi(N / p) read from the count index
    uint64_t lookups = 0;   // every pi(v) read from it, at any level
};

// pi(v) for v <= sqrt(N): the sieve's wheel bitmap itself (bit k set:
// wheel_number(k) is prime; moved, not copied), per word the bitmap primes
// before it within its block of PI_BLOCK words in 16 bits, and per block those
// before it: 10 bytes per 240 numbers (12.3 GiB at N = 1e23).
constexpr uint64_t PI_BLOCK = 1024; // 1023 words hold at most 65,472 primes
// Wheel indices whose number is <= r within one turn, for r in [0, 30).
struct K30Table {
    uint8_t v[WHEEL_MOD];
};
constexpr K30Table make_k30() {
    K30Table t{};
    for (uint64_t r = 0; r < WHEEL_MOD; ++r) {
        uint8_t c = 0;
        for (uint64_t w : WHEEL_R) c = static_cast<uint8_t>(c + (w <= r));
        t.v[r] = c;
    }
    return t;
}
constexpr K30Table K30 = make_k30();
// The numbers <= v coprime to 30: the wheel index of the first one past v.
inline uint64_t wheel_k(uint64_t v) { return v / WHEEL_MOD * WHEEL_SIZE + K30.v[v % WHEEL_MOD]; }
// --- the leaf machinery's own wheel -------------------------------------
//
// The mu/lpf table, D's candidate tiers over it and D's walk down them share
// one index space: the numbers coprime to LM_MOD, LM_SIZE of them per turn.
// It is not the sieve's -- the count index and D's segment bitmap are sieved
// and stay on 30 -- and it has one requirement only: the table must hold
// every n a reader can want. Every reader drops the entries whose pi(lpf(n))
// is at most its level's index, and the smallest such index is k =
// min(pi(N^(1/4)), 8) for Gourdon (Phi0 takes the levels up to k and D those
// past it) or TINY = 6 for LMO's ordinary leaves. So a wheel of the first
// LM_B primes is correct once k >= LM_B, that is from N = p_(LM_B)^4 --
// which is exactly GOURDON_MIN, so the two move together.
//
// At LM_B = 3 (mod 30, p_3 = 5, the 625 this has always used) the table
// carries the n divisible by 7 or 11, and from N = 14641 on no reader can
// read them: 1 - (6/7)(10/11) = 17/77 = 22.08% of it, dead. LM_B = 5 (mod
// 2310, from N = 11^4 = 14641) leaves them out; below that N count falls
// back to LMO, whose leaves start past p_6 = 13 either way.
#ifndef LM_B_SET
#define LM_B_SET 5
#endif
static_assert(LM_B_SET >= 3 && LM_B_SET <= TINY, "a leaf wheel from 30 up to 30030");
constexpr uint64_t LM_B = LM_B_SET;
constexpr uint64_t LM_MOD = Tiny::PROD[LM_B];
constexpr uint64_t LM_SIZE = Tiny::TOT[LM_B];
constexpr uint64_t LM_PRIME = Tiny::PROD[LM_B] / Tiny::PROD[LM_B - 1]; // p_(LM_B)

constexpr uint64_t lm_gcd(uint64_t a, uint64_t b) { return b ? lm_gcd(b, a % b) : a; }
// The LM_SIZE residues coprime to LM_MOD, ascending, and for each r in [0,
// LM_MOD) how many of them are at most r (for lm_k). At mod 2310 that is
// 5.5 KiB, of which a read touches one entry of each.
struct LmWheel {
    uint16_t r[LM_SIZE];
    uint16_t k[LM_MOD];
};
constexpr LmWheel make_lm_wheel() {
    LmWheel t{};
    uint64_t n = 0, c = 0;
    for (uint64_t v = 0; v < LM_MOD; ++v) {
        if (v && lm_gcd(v, LM_MOD) == 1) {
            t.r[n++] = static_cast<uint16_t>(v);
            ++c;
        }
        t.k[v] = static_cast<uint16_t>(c);
    }
    return t;
}
constexpr LmWheel LM_WHEEL = make_lm_wheel();
// The k-th number coprime to LM_MOD (k = 0 -> 1), and the index of the first
// such number past v (so: how many of them there are in [1, v]).
constexpr uint64_t lm_number(uint64_t k) { return k / LM_SIZE * LM_MOD + LM_WHEEL.r[k % LM_SIZE]; }
constexpr uint64_t lm_k(uint64_t v) { return v / LM_MOD * LM_SIZE + LM_WHEEL.k[v % LM_MOD]; }

// A 64-bit word of LM indices and a turn of LM_SIZE line up again only every
// LM_PHASES words (1 at mod 30, 3 at 210, 15 at 2310), so which numbers a
// word covers depends on where it falls: word i has phase i % LM_PHASES.
// down[ph][j] is the number of index 64 i + 63 - j less that word's turn base
// (64 i / LM_SIZE) LM_MOD, and step[ph] is how much the base grows from word
// i to word i + 1. D walks words downward, so it subtracts the step of the
// word it moves to. At mod 30 there is one phase, the offsets are the numbers
// themselves and step is 240, as the walk always had them.
constexpr uint64_t LM_PHASES = LM_SIZE / lm_gcd(64, LM_SIZE);
// 32 bits an offset, not the 16 they need: the vector walks then load a
// phase's row straight into their lanes, with no widening and no dependence
// on AVX-512BW. One phase's row is 256 bytes, and only one is live per word.
struct LmW64 {
    uint32_t down[LM_PHASES][64];
    uint32_t up[LM_PHASES][64]; // up[ph][o] = down[ph][63 - o], AVX2's order
    uint16_t step[LM_PHASES];
};
constexpr LmW64 make_lm_w64() {
    LmW64 t{};
    for (uint64_t ph = 0; ph < LM_PHASES; ++ph) {
        const uint64_t a = 64 * ph % LM_SIZE; // the word's first index within its turn
        for (unsigned j = 0; j < 64; ++j) {
            const uint64_t o = a + 63 - j;
            t.down[ph][j] = static_cast<uint32_t>(o / LM_SIZE * LM_MOD + LM_WHEEL.r[o % LM_SIZE]);
        }
        for (unsigned o = 0; o < 64; ++o) t.up[ph][o] = t.down[ph][63 - o];
        t.step[ph] = static_cast<uint16_t>((a + 64) / LM_SIZE * LM_MOD);
    }
    return t;
}
constexpr LmW64 LM_W64 = make_lm_w64();
// What the walk relies on, stated the way it uses it: word ph (standing for
// every word of that phase) holds the numbers its offsets claim, up is down
// reversed, and the turn base grows by step from one word to the next.
constexpr bool lm_w64_consistent() {
    for (uint64_t ph = 0; ph < LM_PHASES; ++ph) {
        const uint64_t base = 64 * ph / LM_SIZE * LM_MOD;
        for (uint64_t j = 0; j < 64; ++j) {
            if (LM_W64.down[ph][j] != lm_number(64 * ph + 63 - j) - base) return false;
            if (LM_W64.up[ph][j] != LM_W64.down[ph][63 - j]) return false;
        }
        if (LM_W64.step[ph] != 64 * (ph + 1) / LM_SIZE * LM_MOD - base) return false;
    }
    return LM_PHASES > 1 || LM_W64.step[0] == 240; // mod 30's own constant
}
static_assert(lm_w64_consistent(), "the leaf wheel's word offsets must be its own numbers");

// For r in [0, 240), a word's wheel indices whose number is at most r past
// the word's first (240 i): Counter::upto's mask within one word.
struct W240Table {
    uint64_t m[240];
};
constexpr W240Table make_w240() {
    W240Table t{};
    for (uint64_t r = 0; r < 240; ++r) {
        const uint64_t c = r / WHEEL_MOD * WHEEL_SIZE + K30.v[r % WHEEL_MOD];
        t.m[r] = c == 64 ? ~uint64_t{0} : (uint64_t{1} << c) - 1;
    }
    return t;
}
constexpr W240Table W240 = make_w240();

// The sieve's result and phi on it. The list: the primes up to sqrt(N) (with
// Gourdon only up to max(y, N^(3/8)), every prime it lists), in increasing
// order, compressed by blocks (PrimeList, src/plist.hpp: y may pass
// 2^32, so 64 bits a prime would be the second table of the whole algorithm),
// and UINT64_MAX past the last, above any quotient phi meets, for the loops
// that read one index ahead; pi(p - 1) for a listed p is its index. The count
// table: pi(v) at any v <= limit, one word, its count and one popcount. With
// Gourdon it stops where the list does (limit = list_to): A + C and B read the
// numbers past it, up to sqrt(N) = top, from windows sieved as they go
// (PiWindow), and pi(top) is counted once; else limit = top, and prime_at
// and PrimeWalk read the primes past the list from its bitmap.
#ifndef COUNT_CHECK_UPTO
#define COUNT_CHECK_UPTO 0 // 1: Counter::upto throws past limit (tests)
#endif
// ERA_MEM=1: cada tabla grande dice por stderr lo que reserva, segun su
// propia capacidad, y cuanto es por unidad de y. Lo que el sistema acabe
// dando (VmHWM) sera mas: esa diferencia es sobrecarga del asignador y de
// las paginas tocadas, y verla aparte es justo el punto. Un modelo escrito
// a mano ya fallo por 23 GiB a 1e25 (docs/RESEARCH.md).
inline bool mem_on() {
    static const bool on = [] {
        const char* const e = std::getenv("ERA_MEM");
        return e && *e && *e != '0';
    }();
    return on;
}
inline uint64_t mem_y = 0; // y, para la columna de bytes por unidad de y
inline std::atomic<uint64_t> mem_total{0};
inline void mem_note(const char* name, uint64_t bytes) {
    if (!mem_on()) return;
    const uint64_t t = mem_total.fetch_add(bytes) + bytes;
    std::fprintf(stderr, "  mem %-20s %9.3f GiB  %6.3f B/y   (suma %8.3f GiB)\n", name,
                 static_cast<double>(bytes) / 1073741824.0,
                 mem_y ? static_cast<double>(bytes) / static_cast<double>(mem_y) : 0.0,
                 static_cast<double>(t) / 1073741824.0);
}

struct Counter {
    std::vector<uint64_t> bits; // the bitmap's words, then a sentinel 0
    std::vector<uint16_t> rel;  // per word (the sentinel's too): bitmap primes before it in its block
    std::vector<uint64_t> blk;  // per block of PI_BLOCK words: bitmap primes before it
    PrimeList p;    // size n, and p[j] = UINT64_MAX from j = n on
    uint64_t n = 0; // primes listed
    uint64_t limit = 0;      // the bitmap's last number: sqrt(N), or list_to (see above)
    uint64_t top = 0, pi_top = 0;             // sqrt(N), pi(sqrt(N))
    std::shared_ptr<const Presieve> presieve; // the windows past limit: the pre-sieve
    std::vector<uint64_t> sp;                 // and the crossing-off primes up to sqrt(top)
    bool groups = false;
    Tiny tiny;

    // p_(i+1), for any i < pi(limit). Past the list, the bitmap's word that
    // holds it (by binary search on the counts before each word), and the
    // bit (by clearing the lower set bits).
    uint64_t prime_at(uint64_t i) const {
        if (i < n) return p[i];
        if (i < WHEEL_PRIMES.size()) return WHEEL_PRIMES[i];
        const uint64_t r = i - WHEEL_PRIMES.size();
        const uint64_t w = word_of(r);
        uint64_t x = bits[w];
        for (uint64_t j = before(w); j < r; ++j) x &= x - 1;
        return wheel_number(w * 64 + static_cast<uint64_t>(__builtin_ctzll(x)));
    }
    // Bitmap primes before word w.
    uint64_t before(uint64_t w) const { return blk[w / PI_BLOCK] + rel[w]; }
    // The bitmap word holding its r-th prime (from 0): the last block, then
    // the last word in it, with at most r primes before it.
    uint64_t word_of(uint64_t r) const {
        const uint64_t b = static_cast<uint64_t>(std::upper_bound(blk.begin(), blk.end(), r) - blk.begin()) - 1;
        const uint64_t lo = b * PI_BLOCK, hi = std::min<uint64_t>(lo + PI_BLOCK, bits.size() - 1);
        const uint16_t t = static_cast<uint16_t>(r - blk[b]);
        return static_cast<uint64_t>(std::upper_bound(rel.begin() + static_cast<std::ptrdiff_t>(lo),
                                                      rel.begin() + static_cast<std::ptrdiff_t>(hi), t) -
                                     rel.begin()) -
               1;
    }

    // pi(v) for v <= limit, or v = top.
    uint64_t pi_at(uint64_t v) const {
        if (v <= limit) return upto(v);
        if (v == top) return pi_top;
        throw std::logic_error("count: pi(v) past the count index");
    }
    // Primes <= v, for v <= limit.
    uint64_t upto(uint64_t v) const {
#if COUNT_CHECK_UPTO
        if (v > limit) throw std::logic_error("count: upto past the count index");
#endif
        if (v < FIRST_WHEEL_PRIME) {
            uint64_t c = 0;
            for (uint64_t q : WHEEL_PRIMES) c += q <= v;
            return c;
        }
        const uint64_t k = v / WHEEL_MOD * WHEEL_SIZE + K30.v[v % WHEEL_MOD]; // wheel indices with a number <= v
        const uint64_t w = k >> 6;
        return WHEEL_PRIMES.size() + before(w) +
               static_cast<uint64_t>(__builtin_popcountll(bits[w] & ((uint64_t{1} << (k & 63)) - 1)));
    }

    // --groups. g(x, i, a): the numbers in [1, x] divisible by none of
    // p[i..a); one term per squarefree d made of them, each multiple counted
    // under its largest prime p[j] (the quotient has none of p[j+1..a)):
    //   g(x, i) = x - sum over j in [i, a) of g(floor(x / p[j]), j + 1).
    // A quotient below the next prime is a leaf, the quotient itself, taken
    // without a call.
    template <typename U>
    uint64_t g(U x, uint64_t i, uint64_t a, uint64_t& nodes) const {
        uint64_t s = x;
        ++nodes;
        for (uint64_t j = i; j < a && p[j] <= x; ++j) {
            const U y = x / p[j];
            if (y < p[j + 1]) {
                s -= y;
                ++nodes;
            } else {
                s -= g<U>(y, j + 1, a, nodes);
            }
        }
        return s;
    }
    uint64_t g_any(uint64_t x, uint64_t i, uint64_t a, uint64_t& nodes) const {
        if (x <= UINT32_MAX) return g<uint32_t>(static_cast<uint32_t>(x), i, a, nodes);
        uint64_t s = x;
        ++nodes;
        for (uint64_t j = i; j < a && p[j] <= x; ++j) s -= g_any(x / p[j], j + 1, a, nodes);
        return s;
    }

    // Legendre. phi(x, b) in one step when a shortcut applies: the primorial
    // table (b <= TINY), 1 below the next prime, pi(x) - b + 1 below its
    // square (x <= sqrt(N), in the count index).
    bool shortcut(uint64_t x, uint64_t b, uint64_t& v) const {
        if (b <= TINY) {
            v = tiny(x, b);
            return true;
        }
        if (b < n) {
            const uint64_t q = p[b]; // p_(b+1)
            if (x < q) {
                v = x > 0;
                return true;
            }
            if (x <= limit && x / q < q) {
                v = upto(x) - b + 1;
                return true;
            }
        }
        return false;
    }
    // In phi(x, b)'s loop, at the first i with x / p_i < p_i: the terms from
    // i to b, each 1 if p_i <= x, else 0.
    uint64_t tail_ones(uint64_t x, uint64_t i, uint64_t b) const {
        return (x >= p[b - 1] ? b : upto(x)) - (i - 1); // x < p_b <= x^(1/3) of the top: counted
    }
    template <typename U>
    uint64_t phi(U x, uint64_t b, uint64_t& nodes) const {
        ++nodes;
        uint64_t v;
        if (shortcut(x, b, v)) return v;
        uint64_t s = tiny(x, TINY);
        for (uint64_t i = TINY + 1; i <= b; ++i) {
            const U q = p[i - 1]; // p_i
            const U y = x / q;
            if (y < q) {
                s -= tail_ones(x, i, b);
                break;
            }
            if constexpr (std::is_same_v<U, uint64_t>) {
                s -= y <= UINT32_MAX ? phi<uint32_t>(static_cast<uint32_t>(y), i - 1, nodes) : phi<U>(y, i - 1, nodes);
            } else {
                s -= phi<U>(y, i - 1, nodes);
            }
        }
        return s;
    }
    uint64_t phi_any(uint64_t x, uint64_t b, uint64_t& nodes) const {
        return x <= UINT32_MAX ? phi<uint32_t>(static_cast<uint32_t>(x), b, nodes) : phi<uint64_t>(x, b, nodes);
    }

    // phi(x, a), excluding every prime of T(x) = p[0..a), either way.
    uint64_t phi_all(uint64_t x, uint64_t a, uint64_t& nodes) const {
        return groups ? g_any(x, 0, a, nodes) : phi_any(x, a, nodes);
    }
};

// pi(x) by the formula, one thread: the count index for x <= sqrt(N), else
// T(x), S(x) and pi(x / p) for p in S(x), recursively.
uint64_t pi_rec(uint64_t x, const Counter& C, Stats& st) {
    if (x <= C.limit) {
        ++st.lookups;
        return C.upto(x);
    }
    const uint64_t a = C.upto(icbrt(x)); // T(x) = p[0..a)
    const uint64_t b = C.upto(isqrt(x)); // S(x) = p[a..b)
    const uint64_t m = x - C.phi_all(x, a, st.nodes_rec);
    uint64_t p2 = 0;
    for (uint64_t k = a; k < b; ++k) p2 += pi_rec(x / C.p[k], C, st) - k; // p(p, x / p) = pi(x / p) - pi(p - 1)
    return x - 1 - (m - a + p2);
}

// A window of the count index past its end (limit < top): its words [w0, w0
// + bits.size() - 1), then a sentinel 0, sieved by eratostenes' base sieve
// (sieve_bitmap_range, the Counter's pre-sieve and crossing-off primes), with
// the same counts per word and per block of PI_BLOCK words; base = the bitmap
// primes before word w0. 10 bytes per 240 numbers for one window instead of
// the whole tail up to sqrt(N) (~38 TiB at 1e30).
struct PiWindow {
    uint64_t w0 = 0, base = 0, total = 0; // its first word, the bitmap primes before it and in it
    std::vector<uint64_t> bits;
    std::vector<uint16_t> rel;
    std::vector<uint64_t> blk;
    uint64_t before(uint64_t w) const { return base + blk[(w - w0) / PI_BLOCK] + rel[w - w0]; }
    const uint64_t* at(uint64_t w) const { return bits.data() + (w - w0); }
    // Words [wa, wb), the numbers past top left out; base_primes before wa.
    void fill(const Counter& C, uint64_t wa, uint64_t wb, uint64_t base_primes, unsigned threads) {
        const uint64_t nw = wb - wa, k_stop = std::min(wb * 64, wheel_count_upto(C.top));
        w0 = wa;
        base = base_primes;
        bits.assign(nw + 1, 0);
        if (k_stop > wa * 64) sieve_bitmap_range(wa * 64, k_stop, *C.presieve, C.sp, threads, bits.data());
        rel.resize(nw + 1);
        blk.resize(nw / PI_BLOCK + 1);
        uint64_t c = 0, cb = 0;
        for (uint64_t i = 0; i <= nw; ++i) {
            if (i % PI_BLOCK == 0) {
                blk[i / PI_BLOCK] = c;
                cb = 0;
            }
            rel[i] = static_cast<uint16_t>(cb);
            const uint64_t pc = static_cast<uint64_t>(__builtin_popcountll(bits[i]));
            c += pc;
            cb += pc;
        }
        total = c;
    }
};
// Words per window: 2^22 (1e9 numbers, 40 MiB a buffer and there are two),
// more when the base sieve's windows (base_window_bytes, up to 32 MiB at
// 1e30) would leave a thread without a part. PI_WINDOW_WORDS_SET (a multiple
// of PI_BLOCK) fixes it, for tests with many windows at small N.
//
// A window has to be big enough for the two overlaps it exists to hide: the
// `threads` threads that sieve one fill (par, below) and the worker filling
// window k + 1 behind the others consuming window k's segments. Both are met
// far below 2^22, which still holds 8,192 segments of AC_SEG_WORDS, so what
// sets the floor is the other side. The two buffers cost the same whatever N
// is, and at the old 2^24 they came to 320 MiB -- 80% of the 400 MiB that
// the whole range past the index amounts to at 1e20, where it is not
// streaming anything, just holding the range in two pieces. Measured ABBA at
// 1e20 on the 4770HQ, pi right in all four: 733 and 733 MiB at 2^24 against
// 499 and 482 at 2^22, for 188, 188, 189 and 188 s -- a third off the peak
// for no time at all. The two wide runs agree exactly and the two narrow
// ones do not, which is the point: the peak stops being a fixed allocation
// and starts being whatever phase happens to hold the most, and that is also
// why 2^21 took nothing more. Lower is also where many windows would
// eventually cost: par passes
// the floor at 1e26 (20 threads) or 1e27 (12) and grows the window again by
// itself, which is the same place more fills would start to be felt.
#ifndef PI_WINDOW_WORDS_SET
#define PI_WINDOW_WORDS_SET 0
#endif
// Gourdon's index reaches at least this far (2^30 numbers, 45 MiB): windows
// only past it, from sqrt(N) > 2^30 (N > ~1.15e18). Lower only to test the
// windows at small N; at least two words, so that a window never starts at 0.
#ifndef PI_INDEX_MIN_SET
#define PI_INDEX_MIN_SET (uint64_t{1} << 30)
#endif
static_assert(PI_INDEX_MIN_SET >= 480, "the windows start past the index's first word");
static_assert(PI_WINDOW_WORDS_SET % PI_BLOCK == 0, "a window holds whole blocks");
inline uint64_t pi_window_words(const Counter& C, unsigned threads) {
    if (PI_WINDOW_WORDS_SET) return PI_WINDOW_WORDS_SET;
    const uint64_t par = 2 * uint64_t{std::max(1u, threads)} * base_window_bytes(C.top) / 8;
    return std::max<uint64_t>(uint64_t{1} << 22, (par + PI_BLOCK - 1) / PI_BLOCK * PI_BLOCK);
}
// The first word past the index's whole words, and the bitmap primes before
// it: where the windows start (its last word, partial, is sieved again).
inline uint64_t index_end_word(const Counter& C) { return wheel_count_upto(C.limit) / 64; }

// pi(v) for each v of vs, ascending, each <= top: the index up to limit, the
// rest from one sweep of windows past it.
std::vector<uint64_t> pi_points(const Counter& C, const std::vector<uint64_t>& vs, unsigned threads) {
    std::vector<uint64_t> out(vs.size());
    size_t i = 0;
    for (; i < vs.size() && vs[i] <= C.limit; ++i) out[i] = C.upto(vs[i]);
    uint64_t w = index_end_word(C), base = C.before(w);
    const uint64_t w_top = wheel_count_upto(C.top) / 64 + 1, step = pi_window_words(C, threads);
    PiWindow win;
    // pi(sqrt(N)) when the index stops at y is sieved window by window up
    // to sqrt(N), and it is count's longest pass with nothing to show for
    // it: 785 windows and 218 s at 1e25, growing with sqrt(N). A call with
    // a point inside the index takes no window and prints nothing (Progress
    // keeps quiet for its first seconds).
    Progress pg("pi(sqrt N)", w < w_top ? (w_top - w + step - 1) / step : 0, true);
    while (i < vs.size()) {
        if (w >= w_top) throw std::logic_error("count: pi_points past sqrt(N)");
        const uint64_t wb = std::min(w + step, w_top);
        win.fill(C, w, wb, base, threads);
        pg.k.fetch_add(1, std::memory_order_relaxed);
        for (; i < vs.size(); ++i) {
            const uint64_t k = wheel_count_upto(vs[i]), kw = k >> 6;
            if (kw >= wb) break;
            out[i] = WHEEL_PRIMES.size() + win.before(kw) +
                     static_cast<uint64_t>(__builtin_popcountll(*win.at(kw) & ((uint64_t{1} << (k & 63)) - 1)));
        }
        base += win.total;
        w = wb;
    }
    return out;
}

// The first prime past v, for v < top with a prime in (v, top]: from the list,
// else the bitmap (limit = top), else small windows past v.
uint64_t prime_after(const Counter& C, uint64_t v) {
    const uint64_t j = C.p.upper_bound(v, C.n);
    if (j < C.n) return C.p[j];
    const uint64_t k0 = wheel_count_upto(v), k_top = wheel_count_upto(C.top); // the first index past v
    if (C.limit == C.top) {
        for (uint64_t k = k0; k < k_top; ++k)
            if (C.bits[k >> 6] >> (k & 63) & 1) return wheel_number(k);
    } else {
        constexpr uint64_t BW = 1024; // words a block
        std::vector<uint64_t> b(BW);
        for (uint64_t w = k0 / 64; w * 64 < k_top; w += BW) {
            const uint64_t ks = std::min((w + BW) * 64, k_top);
            sieve_bitmap_range(w * 64, ks, *C.presieve, C.sp, 1, b.data());
            for (uint64_t k = std::max(k0, w * 64); k < ks; ++k)
                if (b[k / 64 - w] >> (k & 63) & 1) return wheel_number(k);
        }
    }
    throw std::logic_error("count: no prime past v below sqrt(N)");
}

// A sink for SegmentSieve::sieve_and_emit that counts a chunk's primes and
// notes the count at each checkpoint inside it: kc[j] is the wheel index
// just past the number v_j (wheel_count_upto(v_j)), so at[j] = the chunk's
// primes below kc[j]. A segment's bit i is wheel index k_low + i, clear
// when prime.
// Checkpoint j is v_j = N / p_(b - j), ascending in j, at wheel index
// kc = wheel_count_upto(v_j); only the sum over them of the primes up to
// each is kept.
// The primes down from p_(i+1): the list, and past it the count index's
// bitmap, a set bit at a time. Past the index (limit < top) the bitmap comes
// in blocks of BW words sieved downward as the walk goes (seek_value starts
// it at the largest prime <= v, whose index the caller knows).
struct PrimeWalk {
    const Counter* C = nullptr;
    uint64_t i = 0, value = 0;
    uint64_t w = 0, bits = 0; // past the list: value's word, its set bits below value
    std::vector<uint64_t> buf; // past the index: words [bw0, bw0 + buf.size())
    uint64_t bw0 = 0;
    uint64_t word(uint64_t x) {
        if (C->limit == C->top) return C->bits[x];
        if (x < bw0 || x >= bw0 + buf.size()) { // the block ending at x
            // 8 words per crossing-off prime (each costs its first hit once a
            // block), 2^15 to 2^23 words: 7.9e6 to 2e9 numbers.
            const uint64_t BW = std::clamp<uint64_t>(C->sp.size() * 8, uint64_t{1} << 15, uint64_t{1} << 23);
            const uint64_t lo = x + 1 > BW ? x + 1 - BW : 0, k_stop = std::min((x + 1) * 64, wheel_count_upto(C->top));
            buf.assign(x + 1 - lo, 0);
            bw0 = lo;
            sieve_bitmap_range(lo * 64, k_stop, *C->presieve, C->sp, 1, buf.data());
        }
        return buf[x - bw0];
    }
    void seek_value(uint64_t idx, uint64_t v) {
        i = idx;
        if (i < C->n) {
            value = C->p[i];
            return;
        }
        const uint64_t k = wheel_count_upto(v); // the bits [0, k) hold the numbers <= v
        w = (k - 1) >> 6;
        bits = word(w) & (((k - 1) & 63) == 63 ? ~uint64_t{0} : (uint64_t{2} << ((k - 1) & 63)) - 1);
        while (bits == 0) bits = word(--w);
        const uint64_t bit = 63 - static_cast<uint64_t>(__builtin_clzll(bits));
        bits &= (uint64_t{1} << bit) - 1;
        value = wheel_number(w * 64 + bit);
    }
    void seek(uint64_t idx) {
        i = idx;
        if (i < C->n) {
            value = C->p[i];
            return;
        }
        const uint64_t r = i - WHEEL_PRIMES.size();
        w = C->word_of(r);
        uint64_t x = C->bits[w];
        for (uint64_t j = C->before(w); j < r; ++j) x &= x - 1;
        const uint64_t bit = static_cast<uint64_t>(__builtin_ctzll(x));
        bits = C->bits[w] & ((uint64_t{1} << bit) - 1);
        value = wheel_number(w * 64 + bit);
    }
    void prev() {
        if (--i < C->n) {
            value = C->p[i];
            return;
        }
        while (bits == 0) bits = word(--w);
        const uint64_t bit = 63 - static_cast<uint64_t>(__builtin_clzll(bits));
        bits &= (uint64_t{1} << bit) - 1;
        value = wheel_number(w * 64 + bit);
    }
};
template <typename T>
struct CheckpointSink {
    T n;
    uint64_t b;
    size_t next, end;   // the chunk's checkpoints, ascending, all > its first index
    PrimeWalk walk;     // at p_(b - next)
    uint64_t v0 = 0;    // past the index: p_(b - next) is the largest prime <= v0
    uint64_t kc = 0;    // checkpoint next's
    uint64_t total = 0; // the chunk's primes so far
    T sum = 0;          // over its checkpoints so far, the chunk's primes up to them

    void start() {
        if (next < end) {
            if (walk.C->limit < walk.C->top) walk.seek_value(b - 1 - next, v0);
            else walk.seek(b - 1 - next);
        }
        load();
    }
    void load() { kc = next < end ? wheel_count_upto(div64(n, walk.value)) : UINT64_MAX; }
    void advance() {
        if (++next < end) walk.prev();
        load();
    }
    uint64_t write_segment(const uint64_t* words, uint64_t k_low, uint64_t count) {
        uint64_t w = 0, primes = 0; // primes in words [0, w)
        auto zeros_below = [&](uint64_t bits) { // primes among the segment's first `bits` bits
            for (; w < bits / 64; ++w) primes += 64 - static_cast<uint64_t>(__builtin_popcountll(words[w]));
            const uint64_t r = bits & 63;
            return primes + (r ? static_cast<uint64_t>(__builtin_popcountll(~words[w] & ((uint64_t{1} << r) - 1))) : 0);
        };
        for (; kc <= k_low + count; advance()) sum += total + zeros_below(kc - k_low);
        const uint64_t seg = zeros_below(count);
        total += seg;
        return seg;
    }
};

// P2(N) = sum over p in S(N) = p[a..b) of pi(N / p) - pi(p - 1), every
// pi(N / p) from one pass of eratostenes' segmented sieve over (sqrt(N),
// N / p_a]: pi(sqrt(N)) from the count index, plus the primes from sqrt(N)
// up to each N / p, read at its checkpoint. The range is cut into chunks of
// whole segments, several per thread, handed out in order; each starts
// afresh (its base primes, up to N^(1/3), are few) and the chunks' totals
// add up to each checkpoint's prefix afterwards. Only plan_sieve's wide tier
// set: the narrow one is a speed-up for the low chunks of a full run.
struct P2Pass {
    u128 p2 = 0;              // mod 2^64 for a 64-bit N
    uint64_t top = 0;         // N / p_a, the pass's last number
    uint64_t base_primes = 0; // its crossing-off primes, up to sqrt(top)
    uint64_t chunks = 0;
    uint64_t segment_bytes = 0;
};
template <typename T>
P2Pass p2_by_sieve(T n, uint64_t a, uint64_t b, const Counter& C, unsigned threads) {
    P2Pass r;
    if (b <= a) return r;
    const uint64_t m = b - a, sq = C.top, pi_sq = C.pi_top;
    r.top = div64(n, a < C.n ? C.p[a] : prime_after(C, C.p[C.n - 1])); // p_(a+1)
    T sum_at = 0; // over the checkpoints, the primes in (sqrt(N), v_j]
    if (r.top > sq) {
        const Presieve presieve = build_presieve(PRESIEVE_GROUPS);
        const uint64_t base_limit = isqrt(r.top);
        const BasePrimes pb = sieve_base_primes(base_limit, presieve, threads);
        r.base_primes = pb.count;
        Options opt;
        opt.limit = r.top;
        opt.start = sq + 1;
        opt.threads = threads;
        SievePlan P = plan_sieve(opt, pb, base_limit);
        const TierSet& t = P.wide;
        const uint64_t W = t.width, k_first = wheel_count_upto(sq) / 64 * 64, k_end = wheel_count_upto(r.top);
        r.segment_bytes = W / 8;
        const uint64_t want = uint64_t{threads} * 8;
        uint64_t per = (k_end - k_first + want - 1) / want;
        per = std::max<uint64_t>(1, (per + W - 1) / W) * W;
        std::vector<ChunkRange> chunks;
        for (uint64_t lo = k_first; lo < k_end; lo += per) chunks.push_back({lo, std::min(lo + per, k_end)});
        r.chunks = chunks.size();
        const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(threads, chunks.size()));
        P.finish_threads(workers);
        // Chunk c holds the checkpoints with kc in (low, high]; those at or
        // below k_first have no prime past sqrt(N) below them. kc <= low
        // means v_j < wheel_number(low), p[b - 1 - j] > N / wheel_number(low).
        // pi at the chunks' first v, descending (pi_points sweeps past the index).
        std::vector<size_t> j_begin(chunks.size() + 1);
        std::vector<uint64_t> v0(chunks.size());
        for (size_t c = 0; c < chunks.size(); ++c) v0[c] = div_cap(n, wheel_number(chunks[c].low), sq);
        const std::vector<uint64_t> pv = pi_points(C, std::vector<uint64_t>(v0.rbegin(), v0.rend()), threads);
        for (size_t c = 0; c < chunks.size(); ++c)
            j_begin[c] = static_cast<size_t>(b - std::max(a, pv[chunks.size() - 1 - c]));
        j_begin[chunks.size()] = m;
        std::vector<uint64_t> chunk_total(chunks.size(), 0);
        std::vector<T> chunk_sum(chunks.size(), 0);
        std::atomic<size_t> next{0};
        std::vector<std::exception_ptr> errors(workers);
        auto work = [&](unsigned w) {
            try {
                SegmentSieve sieve(W, base_limit, presieve, P.cfg.sub_block_bytes, !t.sparse.empty(),
                                   t.medium.size() >= P.cfg.medium_nta_min_primes, P.cfg.huge_arenas);
                sieve.set_skip_below_k(P.cfg.skip_below_k);
                for (size_t c; (c = next.fetch_add(1, std::memory_order_relaxed)) < chunks.size();) {
                    const ChunkRange& ch = chunks[c];
                    sieve.begin_chunk();
                    sieve.set_range_end(wheel_number(ch.high - 1));
                    PrimeWalk walk;
                    walk.C = &C;
                    CheckpointSink<T> sink{n, b, j_begin[c], j_begin[c + 1], std::move(walk), v0[c]};
                    sink.start();
                    uint64_t count = 0;
                    for (uint64_t lo = ch.low; lo < ch.high; lo += W)
                        sieve.sieve_and_emit(lo, std::min(lo + W, ch.high), t.small, t.med64, t.medium, t.sparse, sink,
                                             count);
                    chunk_total[c] = count;
                    chunk_sum[c] = sink.sum;
                }
            } catch (...) {
                errors[w] = std::current_exception();
            }
        };
        run_workers(workers, work);
        for (auto& e : errors)
            if (e) std::rethrow_exception(e);
        uint64_t before = 0; // primes past sqrt(N) in the chunks before c
        for (size_t c = 0; c < chunks.size(); ++c) {
            sum_at += chunk_sum[c] + T(before) * (j_begin[c + 1] - j_begin[c]);
            before += chunk_total[c];
        }
    }
    // The wheel's primes (2, 3, 5) are not in the bitmap: below N = 25
    // some lie past sqrt(N).
    if (sq < WHEEL_PRIMES.back())
        for (uint64_t j = 0; j < m; ++j)
            for (uint64_t q : WHEEL_PRIMES) sum_at += q > sq && q <= n / C.prime_at(b - 1 - j);
    // sum of pi(N / p) - pi(p - 1): pi(p_i - 1) = i for i in [a, b).
    r.p2 = T(m) * pi_sq + sum_at - T(a + b - 1) * m / 2;
    return r;
}

// ---- streaming pi(v): the base primes by segments, no sqrt(N) table ----
//
// pi(v) at a set of query points, from one forward pass of eratostenes'
// segmented sieve over [1, V] (V the largest query): only a segment and the
// base primes up to sqrt(V) stay resident, never the whole sqrt(N) count
// index. This is the tableless path (see the top): the memory drops from
// sqrt(N) to the base primes up to sqrt(V) plus one segment, at the cost of
// re-sieving. The result matches Counter::upto exactly.
//
// A sink for SegmentSieve::sieve_and_emit: a clear bit is a prime (the segment
// marks composites), so out[j] = the coprime primes below the wheel index
// qk[j] (one past the j-th query), the queries ascending. The caller adds the
// wheel's own primes (2, 3, 5), as Counter::upto does.
struct PiSink {
    const uint64_t* qk = nullptr; // ascending: wheel_count_upto(v_j)
    uint64_t* out = nullptr;      // out[j] = coprime primes below qk[j]
    size_t next = 0, end = 0;
    uint64_t total = 0;           // coprime primes in the segments before this one
    uint64_t write_segment(const uint64_t* words, uint64_t k_low, uint64_t count) {
        uint64_t w = 0, primes = 0; // primes in words [0, w) of this segment
        auto zeros_below = [&](uint64_t bits) { // primes among the segment's first `bits` bits
            for (; w < bits / 64; ++w) primes += 64 - static_cast<uint64_t>(__builtin_popcountll(words[w]));
            const uint64_t r = bits & 63;
            return primes + (r ? static_cast<uint64_t>(__builtin_popcountll(~words[w] & ((uint64_t{1} << r) - 1))) : 0);
        };
        for (; next < end && qk[next] <= k_low + count; ++next)
            out[next] = total + zeros_below(qk[next] - k_low);
        total += zeros_below(count);
        return 0; // the running prime_count is unused here
    }
};

// pi(qs[j]) for every j, qs ascending and each <= V. One segmented sweep.
std::vector<uint64_t> segmented_pi(uint64_t V, const std::vector<uint64_t>& qs, unsigned threads) {
    std::vector<uint64_t> pi(qs.size(), 0);
    // Queries below the first wheel prime (7): just the wheel primes <= q.
    size_t lo_q = 0;
    for (; lo_q < qs.size() && qs[lo_q] < FIRST_WHEEL_PRIME; ++lo_q) {
        uint64_t c = 0;
        for (uint64_t q : WHEEL_PRIMES) c += q <= qs[lo_q];
        pi[lo_q] = c;
    }
    if (lo_q == qs.size()) return pi;
    // The rest, by one sweep: pi(v) = |WHEEL_PRIMES| + the coprime primes <= v.
    const size_t nq = qs.size() - lo_q;
    std::vector<uint64_t> qk(nq), cop(nq, 0);
    for (size_t j = 0; j < nq; ++j) {
        const uint64_t v = qs[lo_q + j];
        qk[j] = v / WHEEL_MOD * WHEEL_SIZE + K30.v[v % WHEEL_MOD];
    }
    const Presieve presieve = build_presieve(PRESIEVE_GROUPS);
    const uint64_t base_limit = isqrt(V);
    const BasePrimes pb = sieve_base_primes(base_limit, presieve, threads);
    Options opt;
    opt.limit = V;
    opt.start = 1;
    opt.threads = threads;
    SievePlan P = plan_sieve(opt, pb, base_limit);
    P.finish_threads(1);
    const TierSet& t = P.wide;
    const uint64_t W = t.width, k_end = wheel_count_upto(V);
    SegmentSieve sieve(W, base_limit, presieve, P.cfg.sub_block_bytes, !t.sparse.empty(),
                       t.medium.size() >= P.cfg.medium_nta_min_primes, P.cfg.huge_arenas);
    sieve.set_skip_below_k(P.cfg.skip_below_k);
    sieve.begin_chunk();
    sieve.set_range_end(wheel_number(k_end - 1));
    PiSink sink{qk.data(), cop.data(), 0, nq, 0};
    uint64_t count = 0;
    for (uint64_t lo = 0; lo < k_end; lo += W)
        sieve.sieve_and_emit(lo, std::min(lo + W, k_end), t.small, t.med64, t.medium, t.sparse, sink, count);
    for (size_t j = 0; j < nq; ++j) pi[lo_q + j] = WHEEL_PRIMES.size() + cop[j];
    return pi;
}

// ---- phi(N, a) by Lagarias-Miller-Odlyzko (see the top) ----

struct LmoStats {
    u128 phi = 0; // mod 2^64 for a 64-bit N
    uint64_t y = 0;                            // the cut, N^(1/3)
    uint64_t ordinary = 0, easy = 0, hard = 0; // leaves
    uint64_t levels = 0;                       // hard levels: primes crossed off one at a time
    uint64_t top_prime = 0;                    // the last of them
    uint64_t top = 0;                          // the hard sieve covers [1, top)
    uint64_t segments = 0, chunks = 0, seg_bytes = 0, seg_max_bytes = 0; // segments from seg_bytes up to seg_max_bytes
    uint64_t hyp_levels = 0, hyp_primes = 0, hyp_events = 0; // D's hyperbola
    double ordinary_s = 0, easy_s = 0, hard_s = 0;
};

// The hard sieve's segment is eratostenes' wheel bitmap: bit k is
// wheel_number(k), the numbers coprime with 30, one byte per 30 numbers; set
// while no prime crossed off so far divides it. Its first fill is the
// pattern of 7, 11 and 13 (2, 3 and 5 are the wheel's), so a segment starts
// at level 6 (TINY). ctr[k] counts the set bits of words [64 k, 64 k + 64),
// kept up to date by the crossing off, so a count from the segment's start
// reads whole blocks there and popcounts only the rest.
constexpr uint64_t LMO_PATTERN_WORDS = 7 * 11 * 13; // 1001 turns of 30 in bytes, 8 periods in words
#ifndef LMO_BLOCK_WORDS_SET
#define LMO_BLOCK_WORDS_SET 64
#endif
#ifndef LMO_DIRECT_Q_SET
#define LMO_DIRECT_Q_SET 512
#endif
constexpr uint64_t LMO_BLOCK_WORDS = LMO_BLOCK_WORDS_SET;
constexpr uint64_t LMO_BLOCK_BYTES = LMO_BLOCK_WORDS * 8;
// From this prime on, multiples are q / 8 bytes apart on average (64 at 512),
// a handful per block: each one updates its block's counter directly, with
// no inner loop per block (whose exit, nearly every block, mispredicts).
// From 256 to 2048 within 1.5% of each other, 4096 3% slower (i5-11400F, 1e17-1e18).
constexpr uint64_t LMO_DIRECT_Q = LMO_DIRECT_Q_SET;
// The largest segment in KiB on each logical CPU (segments start at 32 KiB
// and grow with the chunks; a chunk's grow up to the cap of the CPU that
// takes it): a quarter of its L2, from 32 to 256 KiB; 32 where the L2 is
// shared by more logical CPUs than the L1d (a hybrid's E-core cluster), where
// the cores' segments out of L1 saturate it. LMO_SEG_MAX_KIB_SET: one cap
// for every CPU (0: by the caches).
#ifndef LMO_SEG_MAX_KIB_SET
#define LMO_SEG_MAX_KIB_SET 0
#endif
// Tests: 1 gives D's odd chunks an E-core cluster's segments (32 KiB, no walk
// by vectors) wherever they run, so that every run mixes the two the same
// way, as a hybrid's runs each do their own way. 2 draws each chunk's share
// instead from $ERA_SEG_SEED (default 1), so that a sweep of seeds covers the
// mixes a hybrid's runs make: on a hybrid a chunk takes the segments of the
// core that runs it, so the mix, and with it D's segments, moves from run to
// run, while 1 fixes one mix of the many.
#ifndef LMO_SEG_MIX_SET
#define LMO_SEG_MIX_SET 0
#endif
// Chunk k's share under LMO_SEG_MIX_SET=2: splitmix64 of the seed and k.
inline bool seg_mix_small(uint64_t seed, uint64_t k) {
    uint64_t z = seed + 0x9E3779B97F4A7C15ull * (k + 1);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return ((z ^ (z >> 31)) & 1) != 0;
}
inline uint64_t seg_mix_seed() {
    // if constexpr, not a folded nullptr: with the hook off GCC 13 reads the
    // dead strtoull(nullptr) of a ternary and warns (-Wnonnull).
    if constexpr (LMO_SEG_MIX_SET == 2) {
        const char* const e = std::getenv("ERA_SEG_SEED");
        if (e && *e) return std::strtoull(e, nullptr, 10);
    }
    return 1;
}
// Tests: 1 writes D's hard leaves level by level to the file $COUNT_D_LEVELS
// (default d_levels.txt): its prime, hyperbola (h) and wide (w), the sieve's
// part (leaves and events, the chunks before them included), the hyperbola's
// closing term, its primes' E and its Phi(G), Phi(H), Phi(U); D and the
// easy leaves' part in the header. Runs that differ in D differ in the levels
// at fault.
#ifndef COUNT_D_LEVELS_SET
#define COUNT_D_LEVELS_SET 0
#endif
// "32" or "32 to 128": the segments' sizes in KiB, for the report.
inline std::string seg_range(const LmoStats& L) {
    std::string s = std::to_string(L.seg_bytes / 1024);
    if (L.seg_max_bytes > L.seg_bytes) s += " to " + std::to_string(L.seg_max_bytes / 1024);
    return s;
}
struct LmoCpu {
    uint64_t seg_kib = 32; // the cap
    bool shared_l2 = true; // an L2 with more logical CPUs on it than its L1d (an E-core cluster)
};
inline const std::vector<LmoCpu>& lmo_cpus() { // per logical CPU; empty: undetected
    static const std::vector<LmoCpu> cpus = [] {
        std::vector<LmoCpu> v;
        const CpuCacheTopology topo = detect_cpu_cache_topology();
        for (size_t cpu = 0; cpu < topo.l1_sharers.size(); ++cpu) {
            const CpuCacheInfo l2 = detect_cpu_cache_info(static_cast<int>(cpu), 2);
            LmoCpu c;
            c.shared_l2 = topo.l1_sharers[cpu] > 0 && l2.sharers > topo.l1_sharers[cpu];
            if (LMO_SEG_MAX_KIB_SET) c.seg_kib = LMO_SEG_MAX_KIB_SET;
            else if (!c.shared_l2)
                while (2 * c.seg_kib <= std::min<uint64_t>(l2.total_bytes / 1024 / 4, 256)) c.seg_kib *= 2;
            v.push_back(c);
        }
        return v;
    }();
    return cpus;
}
inline uint64_t lmo_seg_max_kib() { // the largest cap: the segments' buffers
    if (LMO_SEG_MAX_KIB_SET) return LMO_SEG_MAX_KIB_SET;
    uint64_t k = 32;
    for (const LmoCpu& c : lmo_cpus()) k = std::max(k, c.seg_kib);
    return k;
}
// The logical CPU the calling thread runs on (as the cache topology numbers
// them), or -1.
inline int current_cpu() {
#if defined(_WIN32)
    PROCESSOR_NUMBER pn;
    GetCurrentProcessorNumberEx(&pn);
    return pn.Group * 64 + pn.Number;
#elif defined(__linux__)
    return sched_getcpu();
#else
    return -1;
#endif
}
// The CPU the calling thread runs on; when unknown, 32 KiB on a shared L2.
inline LmoCpu lmo_cpu_here() {
    const std::vector<LmoCpu>& cpus = lmo_cpus();
    const int cpu = current_cpu();
    if (cpu >= 0 && static_cast<size_t>(cpu) < cpus.size()) return cpus[static_cast<size_t>(cpu)];
    LmoCpu c;
    if (LMO_SEG_MAX_KIB_SET) c.seg_kib = LMO_SEG_MAX_KIB_SET;
    return c;
}
// Direct crossing by whole turns of the wheel: the eight multiples of a turn
// at their offsets, held in registers (1), or each from the table (0).
#ifndef LMO_UNROLL_SET
#define LMO_UNROLL_SET 1
#endif
constexpr bool LMO_UNROLL = LMO_UNROLL_SET;
// Set bits in words [a, b). Without AVX-512, groups of LMO_POPC_GROUP words,
// the last one masked word by word: a span up to a group takes no loop, whose
// exit (the spans run 1 to 32 words) was 46% of D's branch misses on the
// i5-1235U. Groups of 4 there (AVX-VNNI marks the hybrids); a word at a time
// elsewhere, where the extra work costs more than the misses. Reads up to
// LMO_POPC_GROUP - 1 words past b (the segment's words are padded for it).
#ifndef LMO_POPC_GROUP_SET
#if defined(__AVXVNNI__)
#define LMO_POPC_GROUP_SET 4
#else
#define LMO_POPC_GROUP_SET 1
#endif
#endif
constexpr uint64_t LMO_POPC_GROUP = LMO_POPC_GROUP_SET; // 1: a word at a time
static_assert(LMO_POPC_GROUP >= 1 && LMO_POPC_GROUP <= 8, "the segment's words are padded by 7");
// AVX-512's vpopcntq (NO_VPOPCNT builds without it: D's AVX2 forms below, or
// with NO_AVX2_D too its scalar ones).
#if defined(__AVX512VPOPCNTDQ__) && defined(__AVX512F__) && defined(__AVX512BW__) && !defined(NO_VPOPCNT)
#define LMO_VPOPCNT_ON 1
#endif
inline uint64_t popcount_words(const uint64_t* w, uint64_t a, uint64_t b) {
#if defined(LMO_VPOPCNT_ON)
    __m512i acc = _mm512_setzero_si512();
    for (; a + 8 <= b; a += 8) acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(_mm512_loadu_si512(w + a)));
    if (a < b)
        acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(_mm512_maskz_loadu_epi64(
                                        static_cast<__mmask8>((1u << (b - a)) - 1), w + a)));
    return static_cast<uint64_t>(_mm512_reduce_add_epi64(acc));
#else
    uint64_t s = 0;
    if constexpr (LMO_POPC_GROUP == 1) {
        for (; a < b; ++a) s += static_cast<uint64_t>(__builtin_popcountll(w[a]));
    } else {
        for (; a + LMO_POPC_GROUP < b; a += LMO_POPC_GROUP)
            for (uint64_t i = 0; i < LMO_POPC_GROUP; ++i) s += static_cast<uint64_t>(__builtin_popcountll(w[a + i]));
        const uint64_t n = b - a; // 0 to LMO_POPC_GROUP
        for (uint64_t i = 0; i < LMO_POPC_GROUP; ++i)
            s += static_cast<uint64_t>(__builtin_popcountll(w[a + i] & (uint64_t{0} - (i < n))));
    }
    return s;
#endif
}
// The same for the walk's forward steps: 68% of them are 0 or 1 word (1e17-1e18),
// so the first word is counted masked, without a branch, and only longer steps
// take one. Reads word a even when a = b.
inline uint64_t popcount_step(const uint64_t* w, uint64_t a, uint64_t b) {
    uint64_t s = static_cast<uint64_t>(__builtin_popcountll(w[a] & (uint64_t{0} - (a < b))));
    if (a + 1 < b) s += popcount_words(w, a + 1, b);
    return s;
}
// D by vectors (each 1 to switch it on, 0 off), with AVX-512's vpopcntq or
// with AVX2 (LMO_V256_ON), whose popcounts take each byte's from a 4-bit
// table (pshufb) and sum the bytes by psadbw:
// LMO_VWALK, the walk forward only, the words it passes added up by lanes in a
// vector that no leaf reduces (the batch adds each leaf's vector with its
// sign, and reduces the two sums once); LMO_VPRE, the block change without a
// branch, from the counters' prefix sums taken once per level and segment
// that walks; LMO_VGATHER, the leaves gathered a candidate word at a time, its
// 64 entries of lm in vectors, the qualifying ones packed (vpcompressd; with
// AVX2 a permutation from a table); LMO_VCROSS, the masks below by vectors.
// D -19..-25% at 1e15-1e19 with vpopcntq (i5-11400F). With AVX2 the gathering
// and the crossing: D -7..-8% on Haswell, -4% on the i5-1235U (P-core -7%,
// E-core -5%); its walk only with vpopcntq, as AVX2's loses where shuffles
// have one port (Haswell D +2%) or 128-bit halves (Gracemont +3%), and wins
// on Golden Cove (-8%). On the hybrids (AVX-VNNI) the segments are built both
// ways and each chunk walks by vectors on a core with an L2 of its own
// (LMO_VWALK_SET 2), not on an E-core cluster's.
#if !defined(LMO_VPOPCNT_ON) && defined(__AVX2__) && !defined(NO_AVX2_D)
#define LMO_V256_ON 1
#endif
#if defined(LMO_VPOPCNT_ON) || defined(LMO_V256_ON)
#define LMO_VEC_DEFAULT 1
#else
#define LMO_VEC_DEFAULT 0
#endif
#ifndef LMO_VWALK_SET
#if defined(LMO_VPOPCNT_ON)
#define LMO_VWALK_SET 1
#elif defined(LMO_V256_ON) && defined(__AVXVNNI__)
#define LMO_VWALK_SET 2
#else
#define LMO_VWALK_SET 0
#endif
#endif
#ifndef LMO_VPRE_SET
#define LMO_VPRE_SET LMO_VWALK_SET
#endif
#ifndef LMO_VGATHER_SET
#define LMO_VGATHER_SET LMO_VEC_DEFAULT
#endif
#ifndef LMO_VCROSS_SET
#define LMO_VCROSS_SET LMO_VEC_DEFAULT
#endif
#if (LMO_VWALK_SET || LMO_VGATHER_SET || LMO_VCROSS_SET) && !defined(LMO_VPOPCNT_ON) && !defined(LMO_V256_ON)
#error "LMO_VWALK, LMO_VGATHER and LMO_VCROSS need AVX-512 with vpopcntq, or AVX2"
#endif
#if LMO_VPRE_SET && !LMO_VWALK_SET
#error "LMO_VPRE is part of LMO_VWALK"
#endif
#if defined(LMO_V256_ON)
// The bytes' counts stay below 256: at most 17 loads of 8 a block (the walk),
// 16 of 8 (the crossing).
static_assert(LMO_BLOCK_WORDS <= 64, "AVX2's byte counts hold a block of 64 words");
#endif
// The primes below LMO_MASK_Q are crossed off a word at a time by masks of
// their multiples (every word has some), the others multiple by multiple. A
// mask repeats every q turns of 30, so every q words: mw[l][r] is the mask of
// a word whose first turn is 8 r mod q, and consecutive words take
// consecutive masks. 8 words a time by vectors with vpopcntq, up to 512 (256:
// +2%, 1024: +2..+4% in D at 1e17-1e18); with AVX2 up to 256 (128: +0.5..+1.3%,
// 512: +1.3..+2.7% on Haswell); scalar up to 128 (64: +1..+2%, 256: +1..+2% on
// the Macs).
#ifndef LMO_MASK_Q_SET
#if LMO_VCROSS_SET && defined(LMO_VPOPCNT_ON)
#define LMO_MASK_Q_SET 512
#elif LMO_VCROSS_SET
#define LMO_MASK_Q_SET 256
#else
#define LMO_MASK_Q_SET 128
#endif
#endif
constexpr uint64_t LMO_MASK_Q = LMO_MASK_Q_SET;
#if defined(LMO_V256_ON)
// The set bits of each byte of v.
inline __m256i popcount_bytes(__m256i v) {
    const __m256i lut = _mm256_setr_epi8(0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4,
                                         0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4);
    const __m256i low = _mm256_set1_epi8(0x0F);
    return _mm256_add_epi8(_mm256_shuffle_epi8(lut, _mm256_and_si256(v, low)),
                           _mm256_shuffle_epi8(lut, _mm256_and_si256(_mm256_srli_epi16(v, 4), low)));
}
inline uint64_t sum_epi64(__m256i v) {
    const __m128i s = _mm_add_epi64(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1));
    return static_cast<uint64_t>(_mm_cvtsi128_si64(_mm_add_epi64(s, _mm_unpackhi_epi64(s, s))));
}
// The sum of v's bytes, by 64-bit lanes.
inline __m256i sum_bytes(__m256i v) { return _mm256_sad_epu8(v, _mm256_setzero_si256()); }
#endif
#if LMO_VWALK_SET
// The walk's vector: set bits by 64-bit lanes. lv_count adds those of words
// [a, b) (b - a up to a block), 8 (4 with AVX2) a load, the last one masked;
// it reads up to 7 words past b.
#if defined(LMO_VPOPCNT_ON)
using LmoVec = __m512i;
inline LmoVec lv_zero() { return _mm512_setzero_si512(); }
inline LmoVec lv_count(LmoVec V, const uint64_t* w, uint64_t a, uint64_t b) {
    for (; a + 8 <= b; a += 8) V = _mm512_add_epi64(V, _mm512_popcnt_epi64(_mm512_loadu_si512(w + a)));
    return _mm512_add_epi64(V, _mm512_popcnt_epi64(_mm512_maskz_loadu_epi64(
                                   static_cast<__mmask8>((1u << (b - a)) - 1), w + a)));
}
inline LmoVec lv_add(LmoVec s, LmoVec V) { return _mm512_add_epi64(s, V); }
inline LmoVec lv_add_if(LmoVec s, LmoVec V, uint64_t m) { // m all ones or 0
    return _mm512_mask_add_epi64(s, static_cast<__mmask8>(m), s, V);
}
inline LmoVec lv_keep(LmoVec V, bool keep) {
    return _mm512_maskz_mov_epi64(static_cast<__mmask8>(0u - static_cast<unsigned>(keep)), V);
}
inline uint64_t lv_sum(LmoVec V) { return static_cast<uint64_t>(_mm512_reduce_add_epi64(V)); }
#else
using LmoVec = __m256i;
inline LmoVec lv_zero() { return _mm256_setzero_si256(); }
inline LmoVec lv_count(LmoVec V, const uint64_t* w, uint64_t a, uint64_t b) {
    __m256i c = _mm256_setzero_si256(); // by bytes
    for (; a + 4 <= b; a += 4)
        c = _mm256_add_epi8(c, popcount_bytes(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(w + a))));
    const __m256i keep = _mm256_cmpgt_epi64(_mm256_set1_epi64x(static_cast<int64_t>(b - a)), _mm256_setr_epi64x(0, 1, 2, 3));
    c = _mm256_add_epi8(c, popcount_bytes(_mm256_and_si256(keep, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(w + a)))));
    return _mm256_add_epi64(V, sum_bytes(c));
}
inline LmoVec lv_add(LmoVec s, LmoVec V) { return _mm256_add_epi64(s, V); }
inline LmoVec lv_add_if(LmoVec s, LmoVec V, uint64_t m) {
    return _mm256_add_epi64(s, _mm256_and_si256(V, _mm256_set1_epi64x(static_cast<int64_t>(m))));
}
inline LmoVec lv_keep(LmoVec V, bool keep) {
    return _mm256_and_si256(V, _mm256_set1_epi64x(-static_cast<int64_t>(keep)));
}
inline uint64_t lv_sum(LmoVec V) { return sum_epi64(V); }
#endif
#endif
#if LMO_VPRE_SET
// p[i] = c[0] + ... + c[i - 1] for i in [0, n]: 16 counters a vector, each
// summed in 4 shifted adds, then the running total added. With AVX2 8 a
// vector, each half in 2 shifted adds, the low half's total added to the
// high one; the last n % 8 one by one.
inline void prefix_u32(const uint32_t* c, uint32_t* p, uint64_t n) {
    p[0] = 0;
#if defined(LMO_VPOPCNT_ON)
    const __m512i z = _mm512_setzero_si512(), last = _mm512_set1_epi32(15);
    __m512i carry = z;
    for (uint64_t i = 0; i < n; i += 16) {
        const __mmask16 m = n - i >= 16 ? static_cast<__mmask16>(0xFFFF) : static_cast<__mmask16>((1u << (n - i)) - 1);
        __m512i x = _mm512_maskz_loadu_epi32(m, c + i);
        x = _mm512_add_epi32(x, _mm512_alignr_epi32(x, z, 15));
        x = _mm512_add_epi32(x, _mm512_alignr_epi32(x, z, 14));
        x = _mm512_add_epi32(x, _mm512_alignr_epi32(x, z, 12));
        x = _mm512_add_epi32(x, _mm512_alignr_epi32(x, z, 8));
        x = _mm512_add_epi32(x, carry);
        _mm512_mask_storeu_epi32(p + i + 1, m, x);
        carry = _mm512_permutexvar_epi32(last, x);
    }
#else
    const __m256i z = _mm256_setzero_si256(), i3 = _mm256_set1_epi32(3), i7 = _mm256_set1_epi32(7);
    __m256i carry = z;
    uint64_t i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256i x = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(c + i));
        x = _mm256_add_epi32(x, _mm256_slli_si256(x, 4));
        x = _mm256_add_epi32(x, _mm256_slli_si256(x, 8));
        x = _mm256_add_epi32(x, _mm256_blend_epi32(z, _mm256_permutevar8x32_epi32(x, i3), 0xF0));
        x = _mm256_add_epi32(x, carry);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(p + i + 1), x);
        carry = _mm256_permutevar8x32_epi32(x, i7);
    }
    for (uint32_t t = p[i]; i < n; ++i) p[i + 1] = t += c[i];
#endif
}
#endif
#if LMO_VGATHER_SET && defined(LMO_V256_ON)
// AVX2's packing: for a mask m of 8 lanes, pack[m] lists its lanes, highest
// first (vpermd's indices); rev[b] is the byte b with its bits reversed. The
// numbers of a word's indices, upward, are LM_W64.up.
struct Pack8Table {
    uint8_t pack[256][8];
    uint8_t rev[256];
};
constexpr Pack8Table make_pack8() {
    Pack8Table t{};
    for (unsigned m = 0; m < 256; ++m) {
        unsigned n = 0, r = 0;
        for (unsigned i = 8; i-- > 0;)
            if (m >> i & 1) t.pack[m][n++] = static_cast<uint8_t>(i);
        for (unsigned i = 0; i < 8; ++i) r |= (m >> i & 1) << (7 - i);
        t.rev[m] = static_cast<uint8_t>(r);
    }
    return t;
}
inline constexpr Pack8Table PACK8 = make_pack8();
#endif

// Gourdon's D: the hyperbola for the leaves below y (1) or none (0).
#ifndef LMO_HYPERBOLA
#define LMO_HYPERBOLA 1
#endif
// The hyperbola's levels with X = N / q from 2^LMO_HYP_WIDE_BITS_SET on take
// its quotients by div_fp (lower only to test that at small N).
#ifndef LMO_HYP_WIDE_BITS_SET
#define LMO_HYP_WIDE_BITS_SET 64
#endif
// With a 128-bit N, D's narrow walk takes n past a base (NBASE) once y passes
// LMO_NBASE_FROM_SET (2^31 - 1), and only while the words it walks span
// fewer than 2^LMO_LEAF_SPAN_BITS_SET numbers (else n in 64 bits, one divq
// per leaf). Lower them only to test those paths at small N.
#ifndef LMO_NBASE_FROM_SET
#define LMO_NBASE_FROM_SET INT32_MAX
#endif
#ifndef LMO_LEAF_SPAN_BITS_SET
#define LMO_LEAF_SPAN_BITS_SET 32
#endif
static_assert(LMO_LEAF_SPAN_BITS_SET >= 8 && LMO_LEAF_SPAN_BITS_SET <= 32, "n in 32 bits past the base");

// A level opens a new candidate tier once its prime is this many times the
// last tier's threshold, so it sets how many tier bitmaps there are (nt)
// and with them nt * y / 30 bytes. The time is flat in it: 8 steps from 2
// to 4096 (nt 12 down to 1) span 0.95% at 1e19 and 0.75% at 1e20 on the
// dev PC, under one step's own spread, and on the 255HX step 4 (nt 7) and
// step 4096 (nt 2) sit 0.07% apart in median against a 4-6% spread of
// their own. 64 is the default for the memory: at 1e25 it holds the peak
// at 54.88 GiB where 4 needs 63.5 (see docs/RESEARCH.md).
#ifndef LMO_TIER_STEP_SET
#define LMO_TIER_STEP_SET 64
#endif
constexpr uint64_t LMO_TIER_STEP = LMO_TIER_STEP_SET;
// Hard leaves are taken in batches of up to this many per level and segment
// (gathered by vectors, a word at a time: from this many to this many + 63).
constexpr unsigned LEAF_BATCH = 64;

// A batch's leaves as their bits in the segment, e[i] = wheel_k(floor(x / (nbase
// + d[i]))) - k0, before the walk instead of inside it. By vectors, 8
// (AVX-512DQ) or 4 (AVX2) at a time: the double quotient set right by its
// remainder as div_fp does, then floor(v / 30) the same way, and v % 30's
// wheel index from 4-bit fields of two words. For any x (xd, xl as div_fp
// takes it), nbase + d[i] < 2^52 (BASE: nbase may be nonzero; else d[i] < 2^31)
// and quotients below 2^52; the lanes past n read d[n..] up to LEAF_LANES (the
// caller sets them to 1) and go unused. Not with AVX-VNNI, the mark of Intel's hybrids: their E-cores split
// the 256-bit operations, and there the vectors lose to the scalar loop.
#ifndef LMO_VLEAF_SET
#define LMO_VLEAF_SET 1
#endif
#if LMO_VLEAF_SET && defined(__AVX512F__) && defined(__AVX512DQ__)
#define LMO_VLEAF_ON 1
constexpr unsigned LEAF_LANES = 8;
#elif LMO_VLEAF_SET && defined(__AVX2__) && !defined(__AVXVNNI__)
#define LMO_VLEAF_ON 1
constexpr unsigned LEAF_LANES = 4;
#else
constexpr unsigned LEAF_LANES = 1;
#endif
static_assert(WHEEL_MOD == 30 && WHEEL_SIZE == 8, "leaf_bits computes the mod-30 wheel");
constexpr uint64_t k30_fields(unsigned from) { // K30.v[from + j] in bits 4j..4j+3
    uint64_t s = 0;
    for (unsigned r = from; r < from + 16 && r < WHEEL_MOD; ++r) s |= uint64_t{K30.v[r]} << (4 * (r - from));
    return s;
}
template <bool BASE>
inline void leaf_bits(double x, uint64_t xl, const uint32_t* d, unsigned n, uint64_t nbase, uint64_t k0, uint64_t* e) {
#if !defined(LMO_VLEAF_ON)
    for (unsigned i = 0; i < n; ++i) {
        const uint64_t v = div_fp(x, xl, BASE ? nbase + d[i] : d[i]);
        e[i] = v / WHEEL_MOD * WHEEL_SIZE + K30.v[v % WHEEL_MOD] - k0;
    }
#elif defined(__AVX512F__) && defined(__AVX512DQ__)
    const __m512d xd = _mm512_set1_pd(x), inv30 = _mm512_set1_pd(1.0 / 30);
    const __m512i xi = _mm512_set1_epi64(static_cast<int64_t>(xl)), one = _mm512_set1_epi64(1),
                  c30 = _mm512_set1_epi64(30), c15 = _mm512_set1_epi64(15), c64 = _mm512_set1_epi64(64),
                  lo = _mm512_set1_epi64(static_cast<int64_t>(k30_fields(0))),
                  hi = _mm512_set1_epi64(static_cast<int64_t>(k30_fields(16))),
                  base = _mm512_set1_epi64(static_cast<int64_t>(k0)), zero = _mm512_setzero_si512();
    for (unsigned i = 0; i < n; i += 8) {
        const __m256i d32 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(d + i));
        __m512i di = _mm512_cvtepu32_epi64(d32);
        __m512d dd;
        if constexpr (BASE) {
            di = _mm512_add_epi64(di, _mm512_set1_epi64(static_cast<int64_t>(nbase)));
            dd = _mm512_cvtepu64_pd(di);
        } else {
            dd = _mm512_cvtepi32_pd(d32);
        }
        __m512i q = _mm512_cvttpd_epu64(_mm512_div_pd(xd, dd));
        const __m512i r = _mm512_sub_epi64(xi, _mm512_mullo_epi64(q, di));
        q = _mm512_mask_sub_epi64(q, _mm512_cmplt_epi64_mask(r, zero), q, one);
        q = _mm512_mask_add_epi64(q, _mm512_cmpge_epi64_mask(r, di), q, one);
        __m512i t = _mm512_cvttpd_epu64(_mm512_mul_pd(_mm512_cvtepu64_pd(q), inv30));
        __m512i rr = _mm512_sub_epi64(q, _mm512_sub_epi64(_mm512_slli_epi64(t, 5), _mm512_slli_epi64(t, 1)));
        const __mmask8 over = _mm512_cmpge_epi64_mask(rr, c30), under = _mm512_cmplt_epi64_mask(rr, zero);
        t = _mm512_mask_sub_epi64(_mm512_mask_add_epi64(t, over, t, one), under, t, one);
        rr = _mm512_mask_add_epi64(_mm512_mask_sub_epi64(rr, over, rr, c30), under, rr, c30);
        const __m512i sh = _mm512_slli_epi64(rr, 2);
        const __m512i kv = _mm512_and_si512(
            _mm512_or_si512(_mm512_srlv_epi64(lo, sh), _mm512_srlv_epi64(hi, _mm512_sub_epi64(sh, c64))), c15);
        _mm512_storeu_si512(e + i, _mm512_sub_epi64(_mm512_add_epi64(_mm512_slli_epi64(t, 3), kv), base));
    }
#else
    constexpr double MAGIC = 4503599627370496.0; // 2^52: an integer below it in a double's low bits
    const __m256d xd = _mm256_set1_pd(x), inv30 = _mm256_set1_pd(1.0 / 30), mg = _mm256_set1_pd(MAGIC);
    const __m256i mgi = _mm256_castpd_si256(mg), xi = _mm256_set1_epi64x(static_cast<int64_t>(xl)),
                  one = _mm256_set1_epi64x(1), c29 = _mm256_set1_epi64x(29), c30 = _mm256_set1_epi64x(30),
                  c15 = _mm256_set1_epi64x(15), c64 = _mm256_set1_epi64x(64),
                  lo = _mm256_set1_epi64x(static_cast<int64_t>(k30_fields(0))),
                  hi = _mm256_set1_epi64x(static_cast<int64_t>(k30_fields(16))),
                  base = _mm256_set1_epi64x(static_cast<int64_t>(k0)), zero = _mm256_setzero_si256();
    // A double in [0, 2^52) truncated, to an integer: its bits plus 2^52's, minus 2^52's.
    auto to_int = [&](__m256d v) {
        return _mm256_sub_epi64(
            _mm256_castpd_si256(_mm256_add_pd(_mm256_round_pd(v, _MM_FROUND_TO_ZERO | _MM_FROUND_NO_EXC), mg)), mgi);
    };
    for (unsigned i = 0; i < n; i += 4) {
        const __m128i d32 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(d + i));
        __m256i di = _mm256_cvtepu32_epi64(d32);
        __m256d dd;
        if constexpr (BASE) {
            di = _mm256_add_epi64(di, _mm256_set1_epi64x(static_cast<int64_t>(nbase)));
            dd = _mm256_sub_pd(_mm256_castsi256_pd(_mm256_add_epi64(di, mgi)), mg); // d < 2^52, exactly
        } else {
            dd = _mm256_cvtepi32_pd(d32);
        }
        __m256i q = to_int(_mm256_div_pd(xd, dd));
        // r = x - q d mod 2^64, q d from products of 32 bits (d's high half only with a base)
        __m256i hi_part = _mm256_mul_epu32(_mm256_srli_epi64(q, 32), di);
        if constexpr (BASE) hi_part = _mm256_add_epi64(hi_part, _mm256_mul_epu32(q, _mm256_srli_epi64(di, 32)));
        const __m256i qd = _mm256_add_epi64(_mm256_mul_epu32(q, di), _mm256_slli_epi64(hi_part, 32));
        const __m256i r = _mm256_sub_epi64(xi, qd);
        q = _mm256_add_epi64(q, _mm256_cmpgt_epi64(zero, r));                         // r < 0: q - 1
        q = _mm256_sub_epi64(q, _mm256_cmpgt_epi64(r, _mm256_sub_epi64(di, one))); // r >= d: q + 1
        const __m256d vd = _mm256_sub_pd(_mm256_castsi256_pd(_mm256_add_epi64(q, mgi)), mg); // v, exactly
        __m256i t = to_int(_mm256_mul_pd(vd, inv30));
        __m256i rr = _mm256_sub_epi64(q, _mm256_sub_epi64(_mm256_slli_epi64(t, 5), _mm256_slli_epi64(t, 1)));
        const __m256i over = _mm256_cmpgt_epi64(rr, c29), under = _mm256_cmpgt_epi64(zero, rr);
        t = _mm256_add_epi64(_mm256_sub_epi64(t, over), under);
        rr = _mm256_add_epi64(_mm256_sub_epi64(rr, _mm256_and_si256(over, c30)), _mm256_and_si256(under, c30));
        const __m256i sh = _mm256_slli_epi64(rr, 2);
        const __m256i kv = _mm256_and_si256(
            _mm256_or_si256(_mm256_srlv_epi64(lo, sh), _mm256_srlv_epi64(hi, _mm256_sub_epi64(sh, c64))), c15);
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(e + i),
                            _mm256_sub_epi64(_mm256_add_epi64(_mm256_slli_epi64(t, 3), kv), base));
    }
#endif
}

// A vector whose elements start uninitialized: the threads that fill it
// touch its pages first, in parallel (a zero fill would be one thread's,
// page faults included: 216 MB at 1e18).
template <typename T>
struct NoInitAlloc : std::allocator<T> {
    template <typename U>
    struct rebind {
        using other = NoInitAlloc<U>;
    };
    NoInitAlloc() = default;
    template <typename U>
    NoInitAlloc(const NoInitAlloc<U>&) {}
    template <typename U>
    void construct(U* p) { ::new (static_cast<void*>(p)) U; }
    template <typename U, typename... A>
    void construct(U* p, A&&... a) { ::new (static_cast<void*>(p)) U(std::forward<A>(a)...); }
};
// mu(n) and lpf(n) for the squarefree n <= y coprime to 30, by wheel index
// (lm[k] for n = lm_number(k), k < lm_k(y)): mu(n) min(pi(lpf(n)),
// LM_CAP) in 24 bits, 0 for the other n and for n = 1. Every reader wants the
// n with lpf(n) > p for some p >= 5 (Gourdon runs from N = 625, where p_k >=
// 5; LMO's leaves start past p_6 = 13), so the multiples of 2, 3 and 5 are
// left out: 8 entries per 30 numbers, 0.8 bytes per number. A reader compares
// pi(lpf(n)) with pi(p) of its level, p < N^(1/4): below LM_CAP up to 2^104
// (pi(6.8e7) ~ 4e6), so the cap never decides (phi_lmo checks it).
// LM_CAP_SET lowers the cap, to test it.
//
// How wide an entry is follows from that same argument. A reader only ever
// has to tell pi(lpf(n)) from pi(p) of its level, and every level's p is
// below N^(1/4), so the width only has to resolve pi(N^(1/4)): 1.3e5 at 1e25,
// 2.3e5 at 1e26, 3.9e6 at COUNT_MAX. At LM_BITS 24 one layout serves every N
// up to 2^104. At 20 it serves N below ~3.5e27, for 2.5 bytes an entry
// instead of 3 -- a sixth off a table that is 58% of the peak at 1e25, so
// -9.7% of it -- and past that the level guard throws rather than let the cap
// decide, so the narrow build cannot answer wrongly, only refuse.
//
// Below 24 an entry no longer fits a byte stride, so the table splits in two
// planes: the low 16 bits of every entry, then a nibble each. That is ten
// vector operations to unpack where three bytes took four, and it costs D
// +1.23% instructions for +0.77% cycles at 1e21 on the dev PC -- less than
// the instructions suggest, because the smaller table also takes 1.19% fewer
// L1d misses on a walk that reads all of it. 20 is the default: the trade is
// a tenth of the peak up top against four thousandths of the run.
#ifndef LM_BITS_SET
#define LM_BITS_SET 20
#endif
static_assert(LM_BITS_SET == 20 || LM_BITS_SET == 24, "an entry is 20 or 24 bits");
constexpr unsigned LM_BITS = LM_BITS_SET;
#ifndef LM_CAP_SET
#define LM_CAP_SET ((1 << 23) - 1)
#endif
static_assert(LM_CAP_SET >= 16 && LM_CAP_SET <= (1 << 23) - 1, "at most 24-bit entries");
// The cap is the largest magnitude the chosen width holds.
constexpr int32_t LM_CAP = std::min<int32_t>(LM_CAP_SET, (int32_t{1} << (LM_BITS - 1)) - 1);
inline int32_t lm_entry(const uint8_t* e) {
    uint32_t w;
    std::memcpy(&w, e, 4);
    return static_cast<int32_t>(w << 8) >> 8;
}
// 16 (AVX-512) or 8 (AVX2) entries from e on, as 32-bit lanes.
//
// Three bytes an entry: each 128-bit lane gathers its 4 entries' 12 bytes,
// spreads them to 4 bytes each, and shifts the sign in from bit 23.
// Two planes: the low halves widen straight into the lanes, and the nibbles
// arrive a byte per two entries, so each byte is doubled and the odd lanes
// shift their nibble down. Either way it reads at most 64 or 32 bytes past
// the entry (LmTable::PAD), and the sign comes in from bit LM_BITS - 1.
#if defined(LMO_VPOPCNT_ON)
inline __m512i lm_load16(const uint8_t* e) {
    const __m512i d = _mm512_permutexvar_epi32(_mm512_setr_epi32(0, 1, 2, 0, 3, 4, 5, 0, 6, 7, 8, 0, 9, 10, 11, 0),
                                               _mm512_loadu_si512(e));
    const __m512i v = _mm512_shuffle_epi8(d, _mm512_set4_epi32(0x0F0B0A09, 0x0F080706, 0x0F050403, 0x0F020100));
    return _mm512_srai_epi32(_mm512_slli_epi32(v, 8), 8);
}
inline __m512i lm_load16_split(const uint8_t* lo, const uint8_t* hi) {
    const __m512i l = _mm512_cvtepu16_epi32(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(lo)));
    const __m128i hd = _mm_shuffle_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(hi)),
                                        _mm_setr_epi8(0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7));
    const __m512i nb = _mm512_and_si512(
        _mm512_srlv_epi32(_mm512_cvtepu8_epi32(hd),
                          _mm512_setr_epi32(0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4)),
        _mm512_set1_epi32(0xF));
    const __m512i v = _mm512_or_si512(l, _mm512_slli_epi32(nb, 16));
    return _mm512_srai_epi32(_mm512_slli_epi32(v, 32 - LM_BITS), 32 - LM_BITS);
}
#endif
#if defined(LMO_V256_ON)
inline __m256i lm_load8(const uint8_t* e) {
    const __m256i d = _mm256_permutevar8x32_epi32(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(e)),
                                                  _mm256_setr_epi32(0, 1, 2, 0, 3, 4, 5, 0));
    const __m256i v = _mm256_shuffle_epi8(d, _mm256_setr_epi32(0x0F020100, 0x0F050403, 0x0F080706, 0x0F0B0A09, 0x0F020100,
                                                               0x0F050403, 0x0F080706, 0x0F0B0A09));
    return _mm256_srai_epi32(_mm256_slli_epi32(v, 8), 8);
}
inline __m256i lm_load8_split(const uint8_t* lo, const uint8_t* hi) {
    const __m256i l = _mm256_cvtepu16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(lo)));
    uint32_t h4;
    std::memcpy(&h4, hi, 4);
    const __m128i hd = _mm_shuffle_epi8(_mm_cvtsi32_si128(static_cast<int>(h4)),
                                        _mm_setr_epi8(0, 0, 1, 1, 2, 2, 3, 3, -1, -1, -1, -1, -1, -1, -1, -1));
    const __m256i nb = _mm256_and_si256(
        _mm256_srlv_epi32(_mm256_cvtepu8_epi32(hd), _mm256_setr_epi32(0, 4, 0, 4, 0, 4, 0, 4)),
        _mm256_set1_epi32(0xF));
    const __m256i v = _mm256_or_si256(l, _mm256_slli_epi32(nb, 16));
    return _mm256_srai_epi32(_mm256_slli_epi32(v, 32 - LM_BITS), 32 - LM_BITS);
}
#endif
struct LmTable {
    static constexpr uint64_t PAD = 256;        // whole vector loads up to 64 entries past the end
    static constexpr bool SPLIT = LM_BITS < 24; // two planes rather than a byte stride
    static constexpr std::ptrdiff_t STRIDE = 3; // unsplit: bytes from one entry to the next
    std::vector<uint8_t, NoInitAlloc<uint8_t>> b;
    uint64_t n = 0;
    static uint64_t alloc_bytes(uint64_t count) {
        return SPLIT ? 2 * count + PAD + (count + 1) / 2 + PAD : STRIDE * count + PAD;
    }
    explicit LmTable(uint64_t count) : b(alloc_bytes(count)), n(count) {
        if constexpr (SPLIT) {
            std::memset(b.data() + 2 * count, 0, PAD);
            std::memset(b.data() + hi_off() + (count + 1) / 2, 0, PAD);
        } else {
            std::memset(b.data() + STRIDE * count, 0, PAD);
        }
    }
    uint64_t size() const { return n; }
    uint64_t bytes() const { return b.capacity(); }
    uint64_t hi_off() const { return 2 * n + PAD; } // where the nibble plane starts
    uint64_t lo_bytes() const { return SPLIT ? 2 * n : static_cast<uint64_t>(STRIDE) * n; }
    uint64_t hi_bytes() const { return SPLIT ? (n + 1) / 2 : 0; }
    // The planes, or the one. The walks take a pointer once per word and step
    // from there, so the layout lives here and nowhere else.
    const uint8_t* at(uint64_t k) const { return b.data() + STRIDE * k; } // unsplit only
    const uint8_t* lo() const { return b.data(); }                        // entry k's low half at 2 k
    const uint8_t* hi() const { return b.data() + hi_off(); }             // its nibble in byte k / 2
    int32_t operator[](uint64_t k) const {
        if constexpr (SPLIT) {
            uint16_t l;
            std::memcpy(&l, lo() + 2 * k, 2);
            const uint32_t v = l | (uint32_t{hi()[k >> 1]} >> ((k & 1) << 2) & 0xF) << 16;
            return static_cast<int32_t>(v << (32 - LM_BITS)) >> (32 - LM_BITS);
        } else {
            return lm_entry(at(k));
        }
    }
#if defined(LMO_VPOPCNT_ON)
    __m512i vec16(uint64_t k) const { // k a multiple of 16, so the nibbles start on a byte
        if constexpr (SPLIT) return lm_load16_split(lo() + 2 * k, hi() + (k >> 1));
        else return lm_load16(at(k));
    }
#endif
#if defined(LMO_V256_ON)
    __m256i vec8(uint64_t k) const { // k a multiple of 8
        if constexpr (SPLIT) return lm_load8_split(lo() + 2 * k, hi() + (k >> 1));
        else return lm_load8(at(k));
    }
#endif
    // Split, a byte holds two entries, so the even one writes it and the odd
    // one adds to it: the builder fills whole even-aligned blocks in order, so
    // no byte is shared between threads and none is read before it is written.
    void set(uint64_t k, int32_t v) {
        const uint32_t u = static_cast<uint32_t>(v);
        if constexpr (SPLIT) {
            std::memcpy(b.data() + 2 * k, &u, 2); // little-endian: the entry's low 2 bytes
            uint8_t& h = b[hi_off() + (k >> 1)];
            if (k & 1) h = static_cast<uint8_t>(h | (u >> 16 & 0xF) << 4);
            else h = static_cast<uint8_t>(u >> 16 & 0xF);
        } else {
            std::memcpy(b.data() + STRIDE * k, &u, 3); // little-endian: its low 3 bytes
        }
    }
};

// Built in blocks of whole turns of 30 on `threads` threads: in each block
// the primes from 7 up to sqrt(y) leave, per n, the index of its smallest
// one, the sign (-1)^(factors found) and their product; a product short of n
// means one more prime factor past sqrt(y) (n itself, a prime, if none was
// found: its index counted from pi(lo - 1) on through the block).
LmTable mu_lpf_table(uint64_t y, const Counter& C, unsigned threads) {
    LmTable lm(lm_k(y)); // every entry written by its block below
    const uint64_t sq = isqrt(y), np = C.upto(sq);
    // Whole turns of the leaf wheel, ~61,440 numbers either way: the three
    // scratch arrays below are BLOCK long and 13 bytes wide per thread, so
    // the block counts numbers, not turns (2048 turns of 2310 would be 61 MB
    // a thread).
    constexpr uint64_t BLOCK = LM_MOD * (61440 / LM_MOD > 0 ? 61440 / LM_MOD : 1);
    const uint64_t nb = (y + 1 + BLOCK - 1) / BLOCK;
    std::atomic<uint64_t> next{0};
    Progress pg("mu/lpf table", next, nb);
    auto work = [&]() {
        std::vector<uint64_t> prod(BLOCK);
        std::vector<uint32_t> lp(BLOCK);
        std::vector<int8_t> sg(BLOCK);
        for (uint64_t bk; (bk = next.fetch_add(1, std::memory_order_relaxed)) < nb;) {
            const uint64_t lo = bk * BLOCK, hi = std::min(y + 1, lo + BLOCK), len = hi - lo;
            std::fill_n(prod.begin(), len, uint64_t{1});
            std::fill_n(lp.begin(), len, 0u);
            std::fill_n(sg.begin(), len, int8_t{1});
            for (uint64_t k = LM_B; k < np; ++k) { // the wheel's own primes divide no entry
                const uint64_t q = C.p[k], q2 = q * q;
                for (uint64_t m = (lo + q - 1) / q * q; m < hi; m += q) {
                    const uint64_t i = m - lo;
                    if (!lp[i]) lp[i] = static_cast<uint32_t>(k + 1); // pi(q): the smallest prime comes first
                    sg[i] = static_cast<int8_t>(-sg[i]);
                    prod[i] *= q;
                }
                for (uint64_t m = (lo + q2 - 1) / q2 * q2; m < hi; m += q2) sg[m - lo] = 0;
            }
            const uint64_t k0 = lo / LM_MOD * LM_SIZE;
            // pi(n - 1) for the next n: the wheel's own LM_B primes are no
            // entries, so the count starts past them.
            uint64_t pc = lo ? C.upto(lo - 1) : LM_B;
            const bool small = lo <= sq; // a block with primes q <= sqrt(y), lp of themselves
            for (uint64_t t = 0; t < len; t += LM_MOD)
                for (unsigned j = 0; j < LM_SIZE; ++j) {
                    const uint64_t i = t + LM_WHEEL.r[j], n = lo + i;
                    if (i >= len) break;
                    if (n > 1 && (!lp[i] || (small && C.p[lp[i] - 1] == n))) ++pc; // n prime
                    int32_t sign = sg[i];
                    const uint64_t l = lp[i] ? lp[i] : pc; // pi(lpf(n))
                    if (prod[i] != n) sign = -sign;
                    // 0 when not squarefree, and for n = 1
                    lm.set(k0 + t / LM_MOD * LM_SIZE + j,
                           n < 2 ? 0 : sign * static_cast<int32_t>(std::min<uint64_t>(l, LM_CAP)));
                }
        }
    };
    const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), nb));
    run_workers(workers, [&](unsigned) { work(); });
    return lm;
}

// Every special leaf of one level b = i - 1 (prime p = p_i): n in
// (y / p, y], lpf(n) > p, mu(n) != 0; hard ones up to n <= N / p^3.
// floor(n / p_j) without a division, for n < 2^60: m[j] = ceil(2^s / p_j)
// with s = max(64, 60 + ceil(log2 p_j)), so that m[j] p_j - 2^s < p_j <=
// 2^(s - 60) and floor(n m[j] / 2^s) = floor(n / p_j) for every n < 2^60
// (Granlund and Montgomery's bound): one 64 x 64 -> 128 multiply, its high
// half shifted by sh[j] = s - 64. A + C's reads are bound by the divider's
// throughput (two threads share it on a core); the multiplier is ~10x wider.
// For n in [2^60, 2^64) the same product overshoots n / p_j by less than
// n / 2^s < 1, so the quotient is exact or one too large: q p_j > n says
// which (recip_quot<true>).
struct Recips {
    std::vector<uint64_t> m;
    std::vector<uint8_t> sh;
    uint64_t size() const { return m.size(); }
};
#ifndef RECIP_BITS_SET
#define RECIP_BITS_SET 60 // lower only to test recip_quot<true> at small N
#endif
constexpr uint64_t RECIP_BITS = RECIP_BITS_SET;
static_assert(RECIP_BITS >= 1 && RECIP_BITS <= 60, "the reciprocals' exact range");
template <bool BIG>
inline uint64_t recip_quot(const uint64_t* m, const uint8_t* sh, const PrimeList& p, uint64_t n, uint64_t j) {
    const uint64_t q = static_cast<uint64_t>((static_cast<unsigned __int128>(n) * m[j]) >> 64) >> sh[j];
    if constexpr (BIG) return q - (n - q * p[j] >= p[j]); // n - q p_j wraps past 2^63 when q is one too large
    return q;
}
Recips make_recips(const Counter& C, uint64_t count, unsigned threads) {
    Recips R;
    R.m.resize(count);
    R.sh.resize(count);
    const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), std::max<uint64_t>(1, count / 65536)));
    auto work = [&](unsigned w) {
        for (uint64_t j = count * w / workers; j < count * (w + 1) / workers; ++j) {
            const uint64_t d = C.p[j], l = 64 - static_cast<uint64_t>(__builtin_clzll(d - 1));
            const uint64_t sbits = std::max<uint64_t>(64, RECIP_BITS + l);
            const unsigned __int128 one = static_cast<unsigned __int128>(1) << sbits;
            R.m[j] = static_cast<uint64_t>(one / d + (one % d != 0));
            R.sh[j] = static_cast<uint8_t>(sbits - 64);
        }
    };
    run_workers(workers, work);
    return R;
}

// pi(X / p_j) summed over j in [lo, hi), four at a time (independent
// quotients and reads); by the reciprocals for hi <= R.size().
template <bool BIG>
uint64_t sum_pi_recip(const Counter& C, const Recips& R, uint64_t X, uint64_t lo, uint64_t hi) {
    const uint64_t* const m = R.m.data();
    const uint8_t* const sh = R.sh.data();
    const PrimeList& p = C.p;
    auto q = [&](uint64_t i) __attribute__((always_inline)) { return recip_quot<BIG>(m, sh, p, X, i); };
    uint64_t s = 0, j = lo;
    for (; j + 4 <= hi; j += 4) s += C.upto(q(j)) + C.upto(q(j + 1)) + C.upto(q(j + 2)) + C.upto(q(j + 3));
    for (; j < hi; ++j) s += C.upto(q(j));
    return s;
}
uint64_t sum_pi_quot(const Counter& C, const Recips& R, uint64_t X, uint64_t lo, uint64_t hi) {
    if (hi <= R.size())
        return X < (uint64_t{1} << RECIP_BITS) ? sum_pi_recip<false>(C, R, X, lo, hi) : sum_pi_recip<true>(C, R, X, lo, hi);
    uint64_t s = 0, j = lo;
    const PrimeList& p = C.p;
    for (; j + 4 <= hi; j += 4)
        s += C.upto(X / p[j]) + C.upto(X / p[j + 1]) + C.upto(X / p[j + 2]) + C.upto(X / p[j + 3]);
    for (; j < hi; ++j) s += C.upto(X / p[j]);
    return s;
}
// The same sum for X past 2^64 (A + C's X = N / p, from ~6e23): each quotient
// by div_fp, X as a double and its low 64 bits, the quotients below 2^52. Out
// of line, as sum_pi_pairs_fp: inlined, they bloat A + C's segment loop,
// whose narrow path every N below ~6e23 takes.
[[gnu::noinline]] uint64_t sum_pi_quot_fp(const Counter& C, double xd, uint64_t xl, uint64_t lo, uint64_t hi) {
    uint64_t s = 0;
    for (uint64_t j = lo; j < hi; ++j) s += C.upto(div_fp(xd, xl, C.p[j]));
    return s;
}

// pi(v) for v that only fall, v >= 5: the count index's word holding v is
// kept and followed down, so a read within it is one mask from a table and
// one popcount (Counter::upto's division by 30, its table and two more loads
// come with a new word only).
struct PiDown {
    const Counter& C;
    uint64_t start = UINT64_MAX, base = 0, bits = 0; // the word's first number, primes below it, its bits
    uint64_t operator()(uint64_t v) {
        if (v < start) {
            const uint64_t w = v / 240;
            start = w * 240;
            base = WHEEL_PRIMES.size() + C.before(w);
            bits = C.bits[w];
        }
        return base + static_cast<uint64_t>(__builtin_popcountll(bits & W240.m[v - start]));
    }
};
// 2 pi(X / p_j) + pi(Y / p_j) summed over j in [lo, hi), hi <= R.size(), Y <=
// X, every quotient at least 5. The quotients fall with j, most of them a few
// numbers at a time at the hyperbola's levels, where this runs (PiDown).
template <bool BIG>
uint64_t sum_pi_desc2(const Counter& C, const Recips& R, uint64_t X, uint64_t Y, uint64_t lo, uint64_t hi) {
    const uint64_t* const m = R.m.data();
    const uint8_t* const sh = R.sh.data();
    const PrimeList& p = C.p;
    PiDown a{C}, b{C};
    uint64_t s = 0;
    for (uint64_t j = lo; j < hi; ++j) s += 2 * a(recip_quot<BIG>(m, sh, p, X, j)) + b(recip_quot<BIG>(m, sh, p, Y, j));
    return s;
}
// The same with Y = X / q for X past 2^64: X / p_j by div_fp (X as a double
// and its low 64 bits, the quotients below y < 2^52), and Y / p_j = (X / p_j)
// / q by q's reciprocal, as Recips's.
[[gnu::noinline]] uint64_t sum_pi_desc2_fp(const Counter& C, double xd, uint64_t xl, uint64_t q, uint64_t lo, uint64_t hi) {
    const PrimeList& p = C.p;
    const uint64_t sq = std::max<uint64_t>(64, 60 + (64 - static_cast<uint64_t>(__builtin_clzll(q - 1))));
    const u128 one = u128{1} << sq;
    const uint64_t mq = static_cast<uint64_t>(one / q + (one % q != 0)), shq = sq - 64;
    PiDown a{C}, b{C};
    uint64_t s = 0;
    for (uint64_t j = lo; j < hi; ++j) {
        const uint64_t t = div_fp(xd, xl, p[j]);
        s += 2 * a(t) + b(static_cast<uint64_t>((u128{t} * mq) >> 64) >> shq);
    }
    return s;
}

// A + C's reads in one segment [low, high) of v, low > 0 a multiple of 240,
// from a table per pair of numbers: u[i] = the primes in [low, low + 2i],
// 16 bits each (a byte per number). An even v is no prime past 2, so
// pi(low + d) = pi(low - 1) + u[(d + 1) / 2] for d even or odd. Against
// Counter::upto: no popcount, no mask, no v / 30 or v mod 30, one load per
// read after the quotient. The table (120 KiB at the default segment) is
// out of L1 and in L2; smaller segments fit L1 but lose on the
// per-segment work (docs/RESEARCH.md).
#ifndef AC_PI_SEG_SET
#define AC_PI_SEG_SET 1
#endif
constexpr bool AC_PI_SEG = AC_PI_SEG_SET;
struct PairLut {
    uint8_t v[256][16]; // [byte][k]: its bits of the wheel numbers <= 2k in the turn (k = 15: all)
};
constexpr PairLut make_pair_lut() {
    PairLut t{};
    for (unsigned b = 0; b < 256; ++b)
        for (unsigned k = 0; k < 16; ++k) {
            const unsigned r = std::min(2 * k, unsigned{WHEEL_MOD} - 1);
            unsigned c = 0;
            for (unsigned i = 0; i < K30.v[r]; ++i) c += (b >> i) & 1;
            t.v[b][k] = static_cast<uint8_t>(c);
        }
    return t;
}
constexpr PairLut PAIR_LUT = make_pair_lut();
struct PiPairs {
    std::vector<uint16_t> u;
    uint64_t low1 = 0; // low - 1
    uint64_t base = 0; // pi(low - 1)
    // low > 0 a multiple of 240, high - low <= 2^16 numbers' worth of counts;
    // bw = the bitmap from word low / 240 on, before_w0 = its primes before.
    void build(const uint64_t* bw, uint64_t before_w0, uint64_t low, uint64_t high) {
        const uint64_t nq = (high - low + WHEEL_MOD - 1) / WHEEL_MOD;
        if (u.size() < 15 * nq + 1) u.resize(15 * nq + 1);
        low1 = low - 1;
        base = WHEEL_PRIMES.size() + before_w0;
        uint16_t rel = 0;
        // Per turn of 30, 16 entries from k = 0: the 16th is the next turn's first.
        for (uint64_t i = 0; i + 1 < nq; ++i) {
            const uint8_t* const row = PAIR_LUT.v[(bw[i / 8] >> (8 * (i % 8))) & 255];
            uint16_t* const d = u.data() + 15 * i;
            for (unsigned k = 0; k < 16; ++k) d[k] = static_cast<uint16_t>(rel + row[k]);
            rel = d[15];
        }
        const uint8_t* const row = PAIR_LUT.v[(bw[(nq - 1) / 8] >> (8 * ((nq - 1) % 8))) & 255];
        for (unsigned k = 0; k < 16; ++k) u[15 * (nq - 1) + k] = static_cast<uint16_t>(rel + row[k]);
    }
};
// sum_pi_recip with every quotient in S's segment.
template <bool BIG>
uint64_t sum_pi_pairs(const PiPairs& S, const Recips& R, const PrimeList& p, uint64_t X, uint64_t lo, uint64_t hi) {
    const uint64_t* const m = R.m.data();
    const uint8_t* const sh = R.sh.data();
    const uint16_t* const u = S.u.data();
    const uint64_t l1 = S.low1;
    auto pi = [&](uint64_t j) __attribute__((always_inline)) {
        return uint64_t{u[(recip_quot<BIG>(m, sh, p, X, j) - l1) >> 1]};
    };
    uint64_t s = (hi - lo) * S.base, j = lo;
    for (; j + 4 <= hi; j += 4) s += pi(j) + pi(j + 1) + pi(j + 2) + pi(j + 3);
    for (; j < hi; ++j) s += pi(j);
    return s;
}
// sum_pi_pairs for X past 2^64, as sum_pi_quot_fp.
[[gnu::noinline]] uint64_t sum_pi_pairs_fp(const PiPairs& S, const PrimeList& p, double xd, uint64_t xl,
                                           uint64_t lo, uint64_t hi) {
    const uint16_t* const u = S.u.data();
    uint64_t s = (hi - lo) * S.base;
    for (uint64_t j = lo; j < hi; ++j) s += u[(div_fp(xd, xl, p[j]) - S.low1) >> 1];
    return s;
}

template <typename T>
struct HardLevel {
    uint64_t p = 0;               // p_i
    T np = 0;                     // N / p_i
    uint64_t n_min = 0, n_max = 0; // hard leaves: n in [n_min, n_max]
    uint64_t maxv = 0;            // the largest hard v of the level (0: none)
    // Gourdon's D only: the leaves n in (G, U] by the hyperbola (hu > 0;
    // see where phi_lmo sets them), G = X / U, H = isqrt(X), U the leaves'
    // old n_max.
    uint64_t hg = 0, hh = 0, hu = 0;
    bool hw = false; // X past 2^64: the hyperbola's quotients by div_fp
    uint64_t pi_p = 0; // pi(p)
};

// Tests: 1 checksums the tables the hard leaves only read (the mu/lpf table,
// the candidate tiers, the count index's bitmap and the prime list) before
// the pass and after it, and reports on stderr any that changed under way.
// They are ~28 GB at 1e24 and a pass takes hours: a run whose terms are wrong
// with every table intact leaves the fault in the arithmetic, one that finds
// a table changed leaves it in a stray write or in the memory itself.
#ifndef COUNT_TABLE_CHECK_SET
#define COUNT_TABLE_CHECK_SET 0
#endif
// A table's bytes, 8 at a time, each word mixed with its index so that a
// swap or a move of two words shows. Both passes fold the same way.
inline uint64_t table_sum(const void* p, uint64_t bytes, unsigned threads) {
    const unsigned tw = std::max(1u, threads);
    const uint64_t words = bytes / 8;
    std::vector<uint64_t> part(tw, 0);
    run_workers(tw, [&](unsigned w) {
        uint64_t s = 0;
        for (uint64_t i = uint64_t{w} * words / tw, e = uint64_t{w + 1} * words / tw; i < e; ++i) {
            uint64_t v;
            std::memcpy(&v, static_cast<const uint8_t*>(p) + 8 * i, 8);
            s += (v ^ (i * 0x9E3779B97F4A7C15ull)) * 0xBF58476D1CE4E5B9ull;
        }
        part[w] = s;
    });
    uint64_t s = 0;
    for (const uint64_t v : part) s += v;
    for (uint64_t i = words * 8; i < bytes; ++i) s += static_cast<const uint8_t*>(p)[i];
    return s;
}

// d_from > 0: Gourdon's D only, the hard leaves of the levels from d_from
// (>= 6) on; phi is then their sum. A 128-bit N comes only with d_from > 0.
// Every leaf's v is below N / y < 2^64; a level's N / p may not be. NBASE:
// the narrow walk takes n past a base (y > 2^31 - 1, 128-bit N only).
template <typename T, bool NBASE = false>
LmoStats phi_lmo(T N, uint64_t a, uint64_t y, const Counter& C, const LmTable& lm, unsigned threads,
                 uint64_t seg_bits, uint64_t seg_max_bits, uint64_t d_from = 0) {
    using HardLevel = ::HardLevel<T>;
    LmoStats r;
    const uint64_t c = TINY;
    if (a <= c) {
        r.phi = d_from ? 0 : tiny_at(C.tiny, N, a);
        return r;
    }
    r.y = y; // p_a <= y < p_(a+1)
    auto t0 = std::chrono::steady_clock::now();
    auto lap = [&]() {
        const auto t1 = std::chrono::steady_clock::now();
        const double s = std::chrono::duration<double>(t1 - t0).count();
        t0 = t1;
        return s;
    };

    // Ordinary leaves: mu(n) phi(N / n, 6) for n = 1 and every valid n <= y
    // whose primes are all past p_6 = 13.
    T phi = 0;
    if constexpr (!WIDE<T>) if (!d_from) {
        phi = C.tiny(N, c);
        r.ordinary = 1;
        for (uint64_t k = 1, ke = lm_k(y); k < ke; ++k) { // the table's n past 1 (lpf past 13 only)
            const int32_t e = lm[k];
            if (static_cast<uint64_t>(e < 0 ? -e : e) <= c) continue; // lpf(n) <= p_c
            const uint64_t n = lm_number(k), v = C.tiny(N / n, c);
            phi += e > 0 ? v : -v;
            ++r.ordinary;
        }
    }
    r.ordinary_s = lap();

    const uint64_t b_end = a - 1; // levels b in [c, a - 2]: i = b + 1 <= a - 1 < index of lpf(n)

    // Easy special leaves, one level per task. Past p^2 > y every valid n is
    // a prime (two factors above p would pass y).
    if constexpr (!WIDE<T>) if (!d_from) {
        std::atomic<uint64_t> next{c};
        const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), b_end > c ? b_end - c : 1));
        std::vector<uint64_t> sums(workers, 0), counts(workers, 0);
        auto work = [&](unsigned w) {
            uint64_t sum = 0, count = 0;
            // Clustered leaves of up to LANES levels at once: within one
            // level each run waits for the previous one (two divisions and
            // two pi lookups in a row), the runs of different levels don't,
            // so stepping them in turn lets the core overlap the chains.
            // Lane i: level lb, N / q = lq, next prime index lk, end le.
            constexpr unsigned LANES = 4;
            uint64_t lb[LANES], lq[LANES], lk[LANES], le[LANES];
            unsigned nl = 0;
            auto run_lanes = [&](unsigned keep) { // until at most `keep` lanes are left
                while (nl > keep) {
                    for (unsigned i = 0; i < nl; ++i) {
                        const uint64_t k = lk[i], nq = lq[i];
                        const uint64_t l = C.upto(nq / C.p[k]);
                        // Every r up to N / (q p_l) shares pi(v) = l.
                        const uint64_t k_end = std::min(le[i], C.upto(std::min(y, nq / C.p[l - 1])));
                        sum += (k_end - k) * (l - lb[i] + 1);
                        lk[i] = k_end;
                    }
                    for (unsigned i = 0; i < nl;) {
                        if (lk[i] < le[i]) {
                            ++i;
                            continue;
                        }
                        --nl;
                        lb[i] = lb[nl];
                        lq[i] = lq[nl];
                        lk[i] = lk[nl];
                        le[i] = le[nl];
                    }
                }
            };
            for (uint64_t b; (b = next.fetch_add(1, std::memory_order_relaxed)) < b_end;) {
                const uint64_t q = C.p[b], nq = N / q;
                const uint64_t n_lo = std::max(y / q, nq / q / q) + 1; // N / q^3 (q^3 may pass 2^64)
                if (n_lo > y) continue;
                auto value = [&](uint64_t v) { return v < q ? 1 : C.upto(v) - b + 1; };
                if (q * q > y) {
                    // n = r, a prime: -mu(r) = +1. As r grows, v = N / (q r)
                    // falls. Up to r <= sqrt(N / q), v >= r: each leaf reads
                    // its own pi(v), and the reads are independent. Past it,
                    // v < r: a run of consecutive r shares one pi(v)
                    // (Deleglise-Rivat's clustered easy leaves), counted in
                    // the lanes. Past r > N / q^2, v < q: every value is 1.
                    const uint64_t k_lo = std::max(b + 1, C.upto(n_lo - 1));
                    if (k_lo >= a) continue;
                    const uint64_t k_one = std::clamp(C.upto(std::min(y, nq / q)), k_lo, a);
                    const uint64_t k_cl = std::clamp(C.upto(std::min(y, isqrt(nq))), k_lo, k_one);
                    for (uint64_t k = k_lo; k < k_cl; ++k) sum += C.upto(nq / C.p[k]) - b + 1;
                    sum += a - k_one;
                    count += a - k_lo;
                    if (k_cl < k_one) {
                        if (nl == LANES) run_lanes(LANES - 1);
                        lb[nl] = b;
                        lq[nl] = nq;
                        lk[nl] = k_cl;
                        le[nl] = k_one;
                        ++nl;
                    }
                } else {
                    for (uint64_t k = lm_k(n_lo - 1), ke = lm_k(y); k < ke; ++k) { // n in [n_lo, y]
                        const int32_t e = lm[k];
                        if (static_cast<uint64_t>(e < 0 ? -e : e) <= b + 1) continue; // lpf(n) <= q = p_(b+1)
                        const uint64_t n = lm_number(k), v = value(nq / n);
                        sum += e > 0 ? -v : v;
                        ++count;
                    }
                }
            }
            run_lanes(0);
            sums[w] = sum;
            counts[w] = count;
        };
        run_workers(workers, work);
        for (unsigned w = 0; w < workers; ++w) {
            phi += sums[w];
            r.easy += counts[w];
        }
    }
    r.easy_s = lap();

    // Hard special leaves: their levels, the last one with any, and how far
    // each level's crossing off has to go (reach: the largest v of it or of
    // any later level, which needs it crossed off).
    std::vector<HardLevel> L;
    for (uint64_t b = c; b < b_end; ++b) {
        HardLevel h;
        h.p = C.p[b];
        h.pi_p = b + 1;
        // A leaf's n has lpf(n) > p, so p < n <= N / p^3 and p^4 < N: no
        // level from N^(1/4) on has one, nor the hyperbola's (H >= p >= U).
        if (static_cast<u128>(h.p) * h.p * h.p * h.p >= static_cast<u128>(N)) break;
        if (h.pi_p >= static_cast<uint64_t>(LM_CAP)) throw std::logic_error("count: a level past the mu/lpf table's cap (rebuild with -DLM_BITS_SET=24)");
        h.np = N / h.p;
        h.n_min = y / h.p + 1;
        h.n_max = static_cast<uint64_t>(std::min<T>(y, h.np / h.p / h.p)); // N / p^3 (p^3 itself may pass 2^64)
        if (b < d_from) h.n_max = 0;              // D: these levels' leaves are Phi0's
        // D's hyperbola (primecount 9.0's D_hyperbola, by Chopper Lin): at
        // level q, X = N / q, Phi(t) = phi(t, b) counts the n <= t with lpf(n)
        // >= q (a(n) = 1) and M(t) sums c(n) = mu(n) [lpf(n) > q]; the leaves
        // n in (G, U] add up to -S with, by Dirichlet's hyperbola at H =
        // isqrt(X) and G = X / U,
        //   S = sum_{G<n<=H} (a(n) + c(n)) Phi(X/n) - a(n) E(X/n)
        //       + Phi(G) M(U) - M(H) Phi(H),   E = Phi - M.
        // For q^2 <= t < q^3 the n <= t past q are primes and products of
        // two, so E(t) = 2 pi(t) + pi(t/q) + pi(isqrt t) - 4 pi(q) + 2 comes
        // from the count index, and a + c = 0 for the primes: their sieve
        // reads cancel. Left for the sieve: Phi at G, H and U, and the
        // composite n = r s (q <= r <= s, the events) with weight a + c,
        // 1 if r = q or r = s, else 2. The leaves n <= G stay as they are.
        // X may pass 2^64 (from ~4e22): every quotient the hyperbola takes, X
        // / n with n > G, is below U <= y, so past 2^64 they come by div_fp.
        if (d_from && LMO_HYPERBOLA && h.n_max >= h.n_min) {
            const uint64_t q = h.p, U = h.n_max, H = isqrt(h.np);
            const T G = h.np / U; // G <= H once H < U
            if (G >= q && H < U && u128{q} * q <= H && u128{U} < u128{q} * q * q) {
                h.hg = static_cast<uint64_t>(G);
                h.hh = H;
                h.hu = U;
                h.n_max = h.hg;
                h.hw = !fits64(h.np) ||
                       (LMO_HYP_WIDE_BITS_SET < 64 && static_cast<uint64_t>(h.np) >> (LMO_HYP_WIDE_BITS_SET % 64) != 0);
            }
        }
        for (uint64_t k = lm_k(h.n_min - 1), ke = h.n_max >= h.n_min ? lm_k(h.n_max) : 0; k < ke; ++k) {
            const int32_t e = lm[k];
            if (static_cast<uint64_t>(e < 0 ? -e : e) > h.pi_p) {
                h.maxv = div64(h.np, lm_number(k));
                break;
            }
        }
        if (h.hu) h.maxv = std::max(h.maxv, h.hu);
        L.push_back(h);
    }
    while (!L.empty() && L.back().maxv == 0) L.pop_back();
    const uint64_t nl = L.size();
    if (nl > 0) {
        std::vector<uint64_t> reach(nl);
        for (uint64_t l = nl; l-- > 0;) reach[l] = std::max(L[l].maxv, l + 1 < nl ? reach[l + 1] : 0);
        r.levels = nl;
        r.top_prime = L.back().p;
        r.top = reach[0] + 1;
        // Segments of S0 bits, and later ones of up to SMAX: a chunk of g S0 (g
        // a power of 2 up to SMAX / S0) sieves g of them at once (see the chunks).
        const uint64_t S0 = seg_bits, SMAX = std::max(seg_bits, seg_max_bits), SB0 = S0 / 8;
        r.seg_bytes = SB0;
        r.seg_max_bytes = SMAX / 8;
        const uint64_t nseg = std::max<uint64_t>(1, (wheel_count_upto(reach[0]) + S0 - 1) / S0);

        std::vector<uint64_t> pattern(LMO_PATTERN_WORDS);
        for (uint64_t k = 0; k < LMO_PATTERN_WORDS * 64; ++k) {
            const uint64_t x = wheel_number(k);
            if (x % 7 && x % 11 && x % 13) pattern[k >> 6] |= uint64_t{1} << (k & 63);
        }

        [[maybe_unused]] const T phi_easy = phi; // COUNT_D_LEVELS_SET: D before the hard leaves
        std::vector<T> dpre(COUNT_D_LEVELS_SET ? nl : 0); // per level: its primes' E
        // The hyperbola's levels: their primes' E(X / n), n in (G, H], from
        // the count index alone, before the sieve, and before the tiers below
        // are built (its reciprocals and the tiers are never held together).
        {
            std::vector<uint64_t> hl;
            uint64_t h_top = 0;
            for (uint64_t l = 0; l < nl; ++l)
                if (L[l].hu) {
                    hl.push_back(l);
                    if (!L[l].hw) h_top = std::max(h_top, L[l].hh); // the reciprocals' levels
                }
            r.hyp_levels = hl.size();
            if (!hl.empty()) {
                const Recips R = make_recips(C, C.upto(h_top), threads);
                std::atomic<size_t> nx{0};
                Progress pg_e("D prepass", nx, hl.size());
                const unsigned ew = std::max(1u, threads);
                std::vector<T> es(ew, 0);
                std::vector<uint64_t> en(ew, 0);
                auto ework = [&](unsigned w) {
                    for (size_t i; (i = nx.fetch_add(1, std::memory_order_relaxed)) < hl.size();) {
                        const HardLevel& h = L[hl[i]];
                        const uint64_t jg = C.upto(h.hg), jh = C.upto(h.hh);
                        if (jh <= jg) continue;
                        // 2 pi(X / n) + pi(X / (n q)) by the reciprocals (by div_fp past
                        // 2^64); pi(isqrt(X / n)) by the r with r^2 <= X / n, i.e. n <= X / r^2.
#ifndef LMO_HYP_DESC_SET
#define LMO_HYP_DESC_SET 1
#endif
                        uint64_t t;
                        if (h.hw) {
                            t = sum_pi_desc2_fp(C, static_cast<double>(h.np), static_cast<uint64_t>(h.np), h.p, jg, jh);
                        } else {
                            const uint64_t X = static_cast<uint64_t>(h.np);
                            t = !LMO_HYP_DESC_SET ? 2 * sum_pi_quot(C, R, X, jg, jh) + sum_pi_quot(C, R, X / h.p, jg, jh)
                                : X < (uint64_t{1} << RECIP_BITS) ? sum_pi_desc2<false>(C, R, X, X / h.p, jg, jh)
                                                                  : sum_pi_desc2<true>(C, R, X, X / h.p, jg, jh);
                        }
                        for (uint64_t j = 0;; ++j) {
                            const uint64_t r = C.p[j];
                            const T lim = fits64(h.np) ? T(static_cast<uint64_t>(h.np) / r / r) : h.np / r / r; // X / r^2
                            if (lim <= h.hg) break;
                            t += C.upto(static_cast<uint64_t>(std::min<T>(lim, h.hh))) - jg;
                        }
                        es[w] += term<T>(t - (4 * h.pi_p - 2) * (jh - jg));
                        if constexpr (COUNT_D_LEVELS_SET) dpre[hl[i]] = term<T>(t - (4 * h.pi_p - 2) * (jh - jg));
                        en[w] += jh - jg;
                    }
                };
                run_workers(ew, ework);
                for (unsigned w = 0; w < ew; ++w) {
                    phi += es[w];
                    r.hyp_primes += en[w];
                }
            }
        }

        // The leaves' candidates: every n <= y that can be a hard leaf's n at
        // some level (squarefree, lpf past the first level's prime). Each
        // level walks them down from a cursor, so the n that fail are never
        // revisited. Most fail at the high levels (lpf(n) > p for a fraction
        // ~ 1 / ln p of them), so the levels read tiers: tier t marks the n
        // with lpf past a threshold, the prime of the level that opened it,
        // and a level opens a new one once its prime is LMO_TIER_STEP times
        // the last. A tier is a bitmap over lm's wheel indices (lm gives each
        // n's sign and lpf): y / 30 bytes, where a list of (n, lm[n]) took 8
        // bytes per candidate per tier, ~5.3 y bytes in all (36 GiB at 1e23's
        // y = 7.35e9). Bit j of word i is k = 64 i + 63 - j: the walk goes
        // down k, so up j, and each step clears the lowest set bit (a
        // 1-cycle chain, where clearing the highest one takes 5).
        std::vector<uint64_t> th{L[0].p}, ti{L[0].pi_p}; // tier t: the n with lpf past th[t] = p_(ti[t])
        std::vector<size_t> tier(nl);
        for (uint64_t l = 0; l < nl; ++l) {
            if (L[l].p >= LMO_TIER_STEP * th.back()) {
                th.push_back(L[l].p);
                ti.push_back(L[l].pi_p);
            }
            tier[l] = th.size() - 1;
        }
        const size_t nt = th.size();
        const uint64_t ky = lm.size(), kw = ky / 64 + 1; // words per tier
        std::vector<uint64_t, NoInitAlloc<uint64_t>> tbits(nt * kw); // tier t's word i: tbits[t kw + i]
        mem_note("niveles candidatos", tbits.capacity() * 8);
        {
            // In parallel, by pieces of whole words; every word written.
            const unsigned tw = std::max(1u, threads);
            const uint64_t pieces = std::min<uint64_t>(uint64_t{tw} * 8, std::max<uint64_t>(1, kw / 64));
            std::atomic<uint64_t> nx{0};
            Progress pg_t("D tiers", nx, pieces);
            run_workers(tw, [&](unsigned) {
                std::vector<uint64_t> wt(nt);
                for (uint64_t i; (i = nx.fetch_add(1, std::memory_order_relaxed)) < pieces;)
                    for (uint64_t wi = kw * i / pieces; wi < kw * (i + 1) / pieces; ++wi) {
                        std::fill(wt.begin(), wt.end(), 0);
                        for (uint64_t j = 0, k = wi * 64; j < 64 && k < ky; ++j, ++k) {
                            const int32_t e = lm[k];
                            const uint64_t a = static_cast<uint64_t>(e < 0 ? -e : e);
                            for (size_t t = 0; t < nt && a > ti[t]; ++t) wt[t] |= uint64_t{1} << (63 - j);
                        }
                        for (size_t t = 0; t < nt; ++t) tbits[t * kw + wi] = wt[t];
                    }
            });
        }
        const LmTable& lmt = lm; // the walks below index it; it owns the layout
        // COUNT_TABLE_CHECK_SET: the tables the pass below only reads, as they
        // stand before it (their PAD and sentinels left out).
        struct TableSum {
            const char* name;
            const void* p;
            uint64_t bytes;
            uint64_t sum;
        };
        [[maybe_unused]] std::vector<TableSum> tsum;
        if constexpr (COUNT_TABLE_CHECK_SET) {
            tsum = {{"mu/lpf table", lm.lo(), lm.lo_bytes(), 0},
                    {"candidate tiers", tbits.data(), tbits.size() * 8, 0},
                    {"count index", C.bits.data(), C.bits.size() * 8, 0},
                    {"prime list", C.p.cum_data(), C.p.cum_bytes(), 0},
                    {"prime list anchors", C.p.anchor_data(), C.p.anchor_bytes(), 0}};
            if constexpr (LmTable::SPLIT) tsum.push_back({"mu/lpf nibbles", lm.hi(), lm.hi_bytes(), 0});
            for (TableSum& t : tsum) t.sum = table_sum(t.p, t.bytes, threads);
        }
        // v by the fast division (leaf_bits) needs v < 2^52 and n < 2^52,
        // past 2^64 too (below it the walk is always narrow).
        const bool narrow_ok = r.top < (uint64_t{1} << 52) && y < (uint64_t{1} << 52);
        std::vector<const uint64_t*> tb(nl); // per level: its tier's bits
        std::vector<uint64_t> klo(nl);       // the first wheel index with n >= n_min
        for (uint64_t l = 0; l < nl; ++l) {
            tb[l] = tbits.data() + tier[l] * kw;
            klo[l] = lm_k(L[l].n_min - 1);
        }
        // The largest k in [lo, pos) whose bit is set in b, or UINT64_MAX.
        auto prev_bit = [](const uint64_t* b, uint64_t lo, uint64_t pos) {
            if (pos <= lo) return UINT64_MAX;
            uint64_t wi = (pos - 1) >> 6, w = b[wi] & (~uint64_t{0} << (63 - ((pos - 1) & 63)));
            for (const uint64_t il = lo >> 6; !w;) {
                if (wi == il) return UINT64_MAX;
                w = b[--wi];
            }
            const uint64_t k = (wi << 6) + 63 - static_cast<uint64_t>(__builtin_ctzll(w));
            return k >= lo ? k : UINT64_MAX;
        };

        // A prime q's multiples on the wheel are m q with m coprime to 30:
        // the m of wheel index s gives byte (s / 8) q + off[s % 8] and bit
        // bit[s % 8] of it, from R_j q = 30 off_j + r_j (r_j coprime to 30).
        struct WheelPrime {
            uint32_t off[WHEEL_SIZE];
            uint8_t bit[WHEEL_SIZE];
        };
        std::vector<WheelPrime> wp(nl);
        for (uint64_t l = 0; l < nl; ++l) {
            const uint64_t q = L[l].p;
            for (uint64_t jj = 0; jj < WHEEL_SIZE; ++jj) {
                const uint64_t x = WHEEL_R[jj] * q;
                wp[l].off[jj] = static_cast<uint32_t>(x / WHEEL_MOD);
                wp[l].bit[jj] = static_cast<uint8_t>(uint8_t{1} << (K30.v[x % WHEEL_MOD] - 1));
            }
        }
        // The primes below LMO_MASK_Q: their masks in word order (above), padded
        // by 7 for the loads that wrap; inv8[l] = 1 / 8 mod q gives a segment's
        // first mask.
        std::vector<std::vector<uint64_t>> mw(nl);
        std::vector<uint64_t> inv8(nl);
        for (uint64_t l = 0; l < nl; ++l) {
            const uint64_t q = L[l].p;
            if (q >= LMO_MASK_Q) break;
            mw[l].assign(q + 7, 0);
            for (uint64_t r = 0; r < q; ++r) {
                const uint64_t ph = 8 * r % q; // the word's first turn mod q
                for (uint64_t i = 0; i < 64; ++i)
                    if (wheel_number(8 * ph + i) % q == 0) mw[l][r] |= uint64_t{1} << i;
            }
            for (uint64_t t = 0; t < 7; ++t) mw[l][q + t] = mw[l][t];
            uint64_t v = 1;
            while (8 * v % q != 1) ++v;
            inv8[l] = v;
        }

        // Chunks of whole segments, handed out in order; each starts afresh
        // and keeps, per level, the numbers left in it (acc) and the sum of
        // the signs of its leaves (sgn), so that the levels' counts before it
        // are added once at the end. The leaves crowd the smallest v (with 32
        // equal chunks per thread, the first held 59% of them at 1e17 and set
        // the pace alone), so a chunk spans at most 1/CHUNK_GROWTH of the
        // segments before it: single segments at the start, then a few
        // percent more per chunk, up to an even share of 32 per thread.
        // A chunk of at least 2 segments sieves them g at a time (g a power of
        // 2, g S0 up to SMAX), its length rounded down to a multiple of g: the
        // per-level work of a segment (the crossing's setup, the walk's start,
        // the counters' prefix sums) is paid once per g of them.
        constexpr uint64_t CHUNK_GROWTH = 16;
        const uint64_t per = uint64_t{std::max(1u, threads)} * 32, even = (nseg + per - 1) / per;
        std::vector<uint64_t> bounds{0}, chunk_g; // chunk k: segments [bounds[k], bounds[k + 1]), chunk_g[k] at a time
        while (bounds.back() < nseg) {
            const uint64_t at = bounds.back();
            uint64_t step = std::clamp<uint64_t>(at / CHUNK_GROWTH, 1, even), g = 1;
            while (2 * g * S0 <= SMAX && 2 * g <= step) g *= 2;
            step = step / g * g;
            const uint64_t end = std::min(nseg, at + step);
            while ((end - at) % g) g /= 2; // the last chunk
            bounds.push_back(end);
            chunk_g.push_back(g);
        }
        const uint64_t nchunks = bounds.size() - 1;
        r.chunks = nchunks;
        std::vector<T> chunk_sum(nchunks, 0);
        std::vector<uint64_t> chunk_hard(nchunks, 0), chunk_segs(nchunks, 0);
        std::vector<uint64_t> acc(nchunks * nl, 0), sgn(nchunks * nl, 0);
        // E for the hyperbola's queries at G, H and U (the chunks, below).
        auto E = [&](const HardLevel& h, uint64_t t) { // Phi(t) - M(t), q^2 <= t < q^3
            return 2 * C.upto(t) + C.upto(t / h.p) + C.upto(isqrt(t)) - (4 * h.pi_p - 2);
        };
        struct HypQ {
            uint64_t g = 0, h = 0, u = 0;                       // Phi(G), Phi(H), Phi(U), the chunks before
            uint64_t kg = UINT64_MAX, kh = UINT64_MAX, ku = UINT64_MAX; // their chunks
        };
        std::vector<HypQ> hq(nl);
        std::vector<uint64_t> chunk_ev(nchunks, 0);
        [[maybe_unused]] const uint64_t seg_seed = seg_mix_seed();
        std::atomic<uint64_t> next{0};
        Progress pg_d("D", next, nchunks);
        const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), nchunks));
        std::vector<std::exception_ptr> errors(workers);
        std::vector<T> dlev(COUNT_D_LEVELS_SET ? size_t{workers} * nl : 0); // per worker and level: its chunks' sums
        auto work = [&](unsigned w) {
            try {
                [[maybe_unused]] T* const lv = COUNT_D_LEVELS_SET ? dlev.data() + size_t{w} * nl : nullptr;
                // The walk reads word W at v = hi - 1, popcount_words up to 7 words past it.
                std::vector<uint64_t> words(SMAX / 64 + 8, 0);
                uint8_t* const B = reinterpret_cast<uint8_t*>(words.data());
                std::vector<uint32_t> cpre(SMAX / 64 / LMO_BLOCK_WORDS + 1); // the block counters' prefix sums
                std::vector<uint32_t> ctr(SMAX / 64 / LMO_BLOCK_WORDS);
                std::vector<uint32_t> pw(SMAX / 64 + 1); // the hyperbola's events: set bits before each word (v = hi - 1 reads word W)
                // Per prime: the byte of the turn of its next multiple's m,
                // and that m's wheel position.
                std::vector<uint64_t> turn_byte(nl);
                std::vector<uint8_t> turn_pos(nl);
                // Per level: the candidates at wheel indices [klo, cur) are still
                // ahead (the next one is cur - 1, qualifying), next_v its v (UINT64_MAX:
                // none left).
                std::vector<uint64_t> cur(nl), next_v(nl);
                auto settle = [&](uint64_t l, uint64_t pos) { // move down to a qualifying candidate
                    const uint64_t* const b = tb[l];
                    const uint64_t qi = L[l].pi_p, lo = klo[l];
                    for (uint64_t k; (k = prev_bit(b, lo, pos)) != UINT64_MAX; pos = k) {
                        const int32_t e = lm[k];
                        if (static_cast<uint64_t>(e < 0 ? -e : e) > qi) {
                            cur[l] = k + 1;
                            next_v[l] = div64(L[l].np, lm_number(k));
                            return;
                        }
                    }
                    cur[l] = lo;
                    next_v[l] = UINT64_MAX;
                };
                for (uint64_t k; (k = next.fetch_add(1, std::memory_order_relaxed)) < nchunks;) {
                    const uint64_t s_begin = bounds[k], s_end = bounds[k + 1];
                    // At most this CPU's cap: a smaller power of 2 still divides the chunk.
                    // The walk by vectors (LMO_VWALK_SET 2) too: not where the L2 is shared.
                    LmoCpu here = lmo_cpu_here();
                    if (LMO_SEG_MIX_SET == 2 ? seg_mix_small(seg_seed, k) : (LMO_SEG_MIX_SET && k % 2)) {
                        here.seg_kib = 32;
                        here.shared_l2 = true;
                    }
                    uint64_t g = chunk_g[k];
                    while (g > 1 && g * S0 > here.seg_kib * 8192) g /= 2;
                    chunk_segs[k] = (s_end - s_begin) / g;
                    const uint64_t S = g * S0, W = S / 64, SB = S / 8; // bits, words, bytes (turns of 30) per segment
                    uint64_t* const A = &acc[k * nl];
                    uint64_t* const G = &sgn[k * nl];
                    T sum = 0;
                    uint64_t hard = 0;
                    // Levels past `last` have no leaf from here on.
                    uint64_t last = nl - 1;
                    const uint64_t lo0 = s_begin * SB0 * WHEEL_MOD;
                    while (last > 0 && reach[last] < lo0) --last;
                    for (uint64_t l = 0; l <= last; ++l) {
                        const HardLevel& h = L[l];
                        const uint64_t top_n = lo0 ? div_cap(h.np, lo0, h.n_max) : h.n_max; // v >= lo0
                        settle(l, lm_k(top_n));
                    }
                    for (uint64_t l = 0; l < last; ++l) {
                        const uint64_t q = L[l].p;
                        // m = the first number coprime to 30 with m q >= lo0.
                        const uint64_t sidx = lo0 ? wheel_k((lo0 + q - 1) / q - 1) : 0;
                        turn_byte[l] = (sidx / WHEEL_SIZE) * q;
                        turn_pos[l] = static_cast<uint8_t>(sidx % WHEEL_SIZE);
                    }
                    // The segments, with the walk by vectors (WALK) or without.
                    auto segments = [&]<bool WALK>() __attribute__((always_inline)) {
                    for (uint64_t sg = s_begin; sg < s_end; sg += g) {
                        const uint64_t k0 = sg * S0, b0 = k0 / 8, lo = b0 * WHEEL_MOD, hi = lo + SB * WHEEL_MOD;
                        while (last > 0 && reach[last] < lo) --last;
                        uint64_t cnt = 0;
                        for (uint64_t i = 0, pk = (k0 / 64) % LMO_PATTERN_WORDS; i < W; ++i) {
                            words[i] = pattern[pk];
                            if (++pk == LMO_PATTERN_WORDS) pk = 0;
                        }
                        for (uint64_t blk = 0; blk < W / LMO_BLOCK_WORDS; ++blk) {
                            uint32_t c32 = 0;
                            for (uint64_t i = blk * LMO_BLOCK_WORDS; i < (blk + 1) * LMO_BLOCK_WORDS; ++i)
                                c32 += static_cast<uint32_t>(__builtin_popcountll(words[i]));
                            ctr[blk] = c32;
                            cnt += c32;
                        }
                        for (uint64_t l = 0; l <= last; ++l) {
                            const HardLevel& h = L[l];
                            [[maybe_unused]] const T sum_l = sum;
                            // phi(v, b) minus the chunks before, v >= lo given by its bit: the
                            // numbers <= v here are bits [0, e_bit), e_bit <= S; v never below
                            // the last v asked. A later block: the counters up to its start,
                            // never the rest of the current one.
                            uint64_t cw = 0;         // the walk's word
                            uint64_t bi = 0, cb = 0; // cw's block, and the set bits in the blocks before it
                            [[maybe_unused]] uint64_t cacc = 0; // without the walk: set bits in words [0, cw)
#if LMO_VWALK_SET
                            // With the walk, forward from cw: V holds the set bits in words [bi's
                            // start, cw) by lanes, 8 words a load, the last one masked.
                            [[maybe_unused]] LmoVec V = lv_zero();
#if LMO_VPRE_SET
                            if constexpr (WALK)
                                if (next_v[l] < hi || (h.hu && h.hg < hi && h.hu >= lo))
                                    prefix_u32(ctr.data(), cpre.data(), W / LMO_BLOCK_WORDS);
#endif
                            // The counts below are within the chunk; phi_bit adds A[l], the
                            // segments before it.
                            auto vstep = [&](uint64_t e_bit) __attribute__((always_inline)) { // V moved to e_bit; the rest returned
                                const uint64_t tw = e_bit >> 6, tb = tw / LMO_BLOCK_WORDS;
#if LMO_VPRE_SET
                                V = lv_keep(V, tb == bi);
                                cw = std::max(cw, tb * LMO_BLOCK_WORDS);
                                cb = cpre[tb];
                                bi = tb;
#else
                                if (tb > bi) {
                                    for (; bi < tb; ++bi) cb += ctr[bi];
                                    cw = bi * LMO_BLOCK_WORDS;
                                    V = lv_zero();
                                }
#endif
                                V = lv_count(V, words.data(), cw, tw);
                                cw = tw;
                                return cb + static_cast<uint64_t>(__builtin_popcountll(words[tw] & ((uint64_t{1} << (e_bit & 63)) - 1)));
                            };
#endif
                            // Without the walk, the shorter side of the block: from cw up (the
                            // same word, 43% of the leaves at 1e17-1e18, is a step of 0), or the
                            // block's counter minus the words from tw to its end.
                            auto phi_rel = [&](uint64_t e_bit) __attribute__((always_inline)) { // within the chunk
#if LMO_VWALK_SET
                                if constexpr (WALK) {
                                    const uint64_t s = vstep(e_bit);
                                    return s + lv_sum(V);
                                }
#endif
                                const uint64_t tw = e_bit >> 6, tb = tw / LMO_BLOCK_WORDS;
                                if (tb > bi) {
                                    for (; bi < tb; ++bi) cb += ctr[bi];
                                    cw = bi * LMO_BLOCK_WORDS;
                                    cacc = cb;
                                }
                                const uint64_t bend = (bi + 1) * LMO_BLOCK_WORDS;
                                if (tw - cw <= bend - tw)
                                    cacc += popcount_step(words.data(), cw, tw);
                                else
                                    cacc = cb + ctr[bi] - popcount_words(words.data(), tw, bend);
                                cw = tw;
                                return cacc + static_cast<uint64_t>(__builtin_popcountll(words[tw] & ((uint64_t{1} << (e_bit & 63)) - 1)));
                            };
                            auto phi_bit = [&](uint64_t e_bit) __attribute__((always_inline)) { return A[l] + phi_rel(e_bit); };
                            auto phi_at = [&](uint64_t v) __attribute__((always_inline)) { return phi_bit(wheel_k(v) - k0); };
                            if (h.hu && h.hg < hi && h.hu >= lo) {
                                // The hyperbola's v, ascending: G < H <= the events' < U.
                                HypQ& z = hq[l];
                                if (h.hg >= lo) {
                                    z.g = phi_at(h.hg);
                                    z.kg = k;
                                }
                                if (h.hh >= lo && h.hh < hi) {
                                    z.h = phi_at(h.hh);
                                    z.kh = k;
                                }
                                // Events: n = r s in (G, H] with q <= r <= s primes and v =
                                // X / n in [lo, hi), weight 1 (r = q or r = s) or 2. They come
                                // in no order of v, ~10^4 of them per level and segment at
                                // 1e22, about one per word: the set bits before each word are
                                // taken once (pw), so an event's count is one popcount. Its
                                // pi(t) reads the count index's word of the same wheel index
                                // (k0 + e_bit), t comes from a double division and t / q from
                                // q's reciprocal (as Recips's).
                                const uint64_t q = h.p;
                                const uint64_t nlo = std::max(h.hg, div_cap(h.np, hi, UINT64_MAX)), nhi = lo ? div_cap(h.np, lo, h.hh) : h.hh;
                                // X / (r s) by div_fp: of X / r by s, or past 2^64 of X by r s
                                // (below 2^52). xr_of sets the dividend for r and returns the
                                // factor of s's divisor.
                                const double xd = static_cast<double>(h.np);
                                auto xr_of = [&](uint64_t rr, double& xrd, uint64_t& xrl) __attribute__((always_inline)) {
                                    if (h.hw) {
                                        xrd = xd;
                                        xrl = static_cast<uint64_t>(h.np);
                                        return rr;
                                    }
                                    xrl = static_cast<uint64_t>(h.np) / rr;
                                    xrd = static_cast<double>(xrl);
                                    return uint64_t{1};
                                };
#ifndef LMO_HYP_EV_SET
#define LMO_HYP_EV_SET 1
#endif
                                if (LMO_HYP_EV_SET && nlo < nhi) {
                                    uint64_t c2 = 0;
                                    for (uint64_t i = 0; i < W; ++i) {
                                        pw[i] = static_cast<uint32_t>(c2);
                                        c2 += static_cast<uint64_t>(__builtin_popcountll(words[i]));
                                    }
                                    pw[W] = static_cast<uint32_t>(c2);
                                    const uint64_t sq = std::max<uint64_t>(64, 60 + (64 - static_cast<uint64_t>(__builtin_clzll(q - 1))));
                                    const unsigned __int128 one = static_cast<unsigned __int128>(1) << sq;
                                    const uint64_t mq = static_cast<uint64_t>(one / q + (one % q != 0)), shq = sq - 64;
                                    const uint64_t kw0 = k0 >> 6, ec = 2 * WHEEL_PRIMES.size() - (4 * h.pi_p - 2);
                                    // pi(isqrt t), t in [lo, hi): pi(s_lo) plus the primes p in
                                    // (s_lo, s_hi] with p^2 <= t, compared when at most 4 (past
                                    // the first segments, one or two).
                                    const uint64_t js = C.upto(isqrt52(lo)), jt = C.upto(isqrt52(hi - 1));
                                    const bool few = jt - js <= 4;
                                    uint64_t psq[4];
                                    for (uint64_t i = 0; i < 4; ++i) psq[i] = js + i < jt ? C.p[js + i] * C.p[js + i] : UINT64_MAX;
                                    uint64_t ws = 0, ne = 0;
                                    const uint64_t r_top = isqrt(nhi);
                                    for (uint64_t i = h.pi_p - 1;; ++i) {
                                        const uint64_t rr = C.p[i];
                                        if (rr > r_top) break;
                                        const uint64_t j_lo = std::max(i, C.upto(nlo / rr)), j_hi = C.upto(nhi / rr);
                                        double xrd;
                                        uint64_t Xr;
                                        const uint64_t rm = xr_of(rr, xrd, Xr);
                                        for (uint64_t j = j_lo; j < j_hi; ++j) {
                                            const uint64_t w = (rr == q || j == i) ? 1 : 2;
                                            const uint64_t t = div_fp(xrd, Xr, rm * C.p[j]); // X / (r s)
                                            const uint64_t e_bit = wheel_k(t) - k0, tw = e_bit >> 6;
                                            const uint64_t mk = (uint64_t{1} << (e_bit & 63)) - 1;
                                            const uint64_t ph = A[l] + pw[tw] + static_cast<uint64_t>(__builtin_popcountll(words[tw] & mk));
                                            const uint64_t pit = C.before(kw0 + tw) + static_cast<uint64_t>(__builtin_popcountll(C.bits[kw0 + tw] & mk));
                                            const uint64_t tq = static_cast<uint64_t>((static_cast<unsigned __int128>(t) * mq) >> 64) >> shq;
                                            const uint64_t pis = few ? js + (t >= psq[0]) + (t >= psq[1]) + (t >= psq[2]) + (t >= psq[3])
                                                                     : C.upto(isqrt52(t));
                                            sum += term<T>(2 * pit + C.upto(tq) + pis + ec - w * ph);
                                            ws += w;
                                        }
                                        ne += j_hi > j_lo ? j_hi - j_lo : 0;
                                    }
                                    G[l] -= ws;
                                    chunk_ev[k] += ne;
                                } else if (nlo < nhi) {
                                    if (!(WALK && LMO_VPRE_SET)) // v = hi - 1 reads cpre[W / LMO_BLOCK_WORDS]
                                        for (uint64_t i = 0, c2 = 0; i <= W / LMO_BLOCK_WORDS; ++i) {
                                            cpre[i] = static_cast<uint32_t>(c2);
                                            if (i < W / LMO_BLOCK_WORDS) c2 += ctr[i];
                                        }
                                    uint64_t ws = 0, ne = 0;
                                    const uint64_t r_top = isqrt(nhi);
                                    for (uint64_t i = h.pi_p - 1;; ++i) {
                                        const uint64_t rr = C.p[i];
                                        if (rr > r_top) break;
                                        const uint64_t j_lo = std::max(i, C.upto(nlo / rr)), j_hi = C.upto(nhi / rr);
                                        double xrd;
                                        uint64_t Xr;
                                        const uint64_t rm = xr_of(rr, xrd, Xr);
                                        for (uint64_t j = j_lo; j < j_hi; ++j) {
                                            const uint64_t w = (rr == q || j == i) ? 1 : 2;
                                            const uint64_t t = div_fp(xrd, Xr, rm * C.p[j]); // X / (r s)
                                            const uint64_t e_bit = wheel_k(t) - k0, tw = e_bit >> 6, bl = tw / LMO_BLOCK_WORDS;
                                            uint64_t ph = A[l] + cpre[bl] + popcount_words(words.data(), bl * LMO_BLOCK_WORDS, tw);
                                            if (e_bit & 63)
                                                ph += static_cast<uint64_t>(
                                                    __builtin_popcountll(words[tw] & ((uint64_t{1} << (e_bit & 63)) - 1)));
                                            sum += term<T>(E(h, t) - w * ph);
                                            ws += w;
                                        }
                                        ne += j_hi > j_lo ? j_hi - j_lo : 0;
                                    }
                                    G[l] -= ws;
                                    chunk_ev[k] += ne;
                                }
                                if (h.hu < hi) {
                                    z.u = phi_at(h.hu);
                                    z.ku = k;
                                }
                            }
                            if (next_v[l] < hi) {
                                // Leaves with v in [lo, hi), v ascending: the candidates n >
                                // N / (p hi), walked down their tier's bits in batches. The
                                // qualifying ones are gathered without a branch, their v
                                // divided and made bits independently of each other, then
                                // counted in order. cur - 1 qualifies with n > n_lo, so the
                                // walk starts at a set bit at or past lo, and it ends having
                                // taken every candidate in [lo, cur).
                                // Narrow: n in 32 bits past nb0, v below 2^52 (leaf_bits, the
                                // gathering); else n in 64 bits and one divq per leaf. nb0 = 0
                                // while y < 2^31 (always below 2^64); past it (NBASE) nb0 = the
                                // lowest word's first number, so the words walked must span
                                // fewer than 2^32.
                                const uint64_t qi = h.pi_p, n_lo = div_cap(h.np, hi, UINT64_MAX); // lpf(n) > q: pi(lpf(n)) > qi
                                const uint64_t lo = std::max(klo[l], lm_k(n_lo)); // n > n_lo
                                const uint64_t il = lo >> 6, top = cur[l] - 1;
                                auto walk = [&](auto narrow, auto base) __attribute__((always_inline)) {
                                    constexpr bool NARROW = decltype(narrow)::value, BASE = NARROW && decltype(base)::value;
                                    using NP = std::conditional_t<NARROW && !WIDE<T>, uint64_t, T>;
                                    using LeafN = std::conditional_t<NARROW, uint32_t, uint64_t>;
                                    const uint64_t* const b = tb[l];
                                    const uint64_t mlo = ~uint64_t{0} >> (lo & 63);
                                    uint64_t wi = top >> 6;
                                    uint64_t w = b[wi] & (~uint64_t{0} << (63 - (top & 63))) & (wi == il ? mlo : ~uint64_t{0});
                                    const NP np = static_cast<NP>(h.np);
                                    // N / p as a double for leaf_bits: one signed conversion below 2^63
                                    const double npd = (!WIDE<T> || !(h.np >> 63)) ? static_cast<double>(static_cast<int64_t>(h.np))
                                                                                   : static_cast<double>(h.np);
                                    // A word's turn base, (64 wi / LM_SIZE) LM_MOD, and which of the
                                    // LM_PHASES phases the word falls in: at mod 30 that is wi * 240 and
                                    // the one phase 0, as it always was.
                                    const uint64_t nb0 = BASE ? 64 * il / LM_SIZE * LM_MOD : 0; // a leaf's n: nb0 + its LeafN
                                    uint64_t gs = 0, nw = 64 * wi / LM_SIZE * LM_MOD - nb0;
                                    unsigned ph = static_cast<unsigned>(wi % LM_PHASES);
                                    // A batch: the leaves' bits, then counted in order.
                                    auto process = [&](auto* bn, const int32_t* be, uint64_t* bv, unsigned nb) __attribute__((always_inline)) {
                                        if constexpr (NARROW && LMO_FPDIV) {
                                            for (unsigned i = nb; i % LEAF_LANES; ++i) bn[i] = 1;
                                            leaf_bits<BASE>(npd, static_cast<uint64_t>(h.np), bn, nb, nb0, k0, bv);
                                        } else {
                                            for (unsigned i = 0; i < nb; ++i) bv[i] = wheel_k(div64(np, nb0 + bn[i])) - k0;
                                        }
                                        // A leaf's phi is A[l] (the chunk's segments before) plus its
                                        // count here, below 2^23: the batch adds the counts' signed sum
                                        // (at most 127 of them) mod 2^64 and A[l] times its signs' sum,
                                        // nb + 2 gn (gn = minus the negative leaves), exact for any N / y.
                                        uint64_t bs = 0, gn = 0;
    #if LMO_VWALK_SET
                                        if constexpr (WALK) {
                                            // Each leaf's V by its sign: all of them in Va, the negative ones
                                            // also in Vn (twice off), reduced once per batch.
                                            LmoVec Va = lv_zero(), Vn = lv_zero();
                                            for (unsigned i = 0; i < nb; ++i) {
                                                const uint64_t ph = vstep(bv[i]);
                                                const uint64_t neg = be[i] > 0 ? ~uint64_t{0} : 0; // -mu(n) = -1
                                                bs += (ph ^ neg) - neg;
                                                gn += neg;
                                                Va = lv_add(Va, V);
                                                Vn = lv_add_if(Vn, V, neg);
                                            }
                                            bs += lv_sum(Va) - 2 * lv_sum(Vn);
                                        } else
    #endif
                                        for (unsigned i = 0; i < nb; ++i) {
                                            const uint64_t ph = phi_rel(bv[i]);
                                            const uint64_t neg = be[i] > 0 ? ~uint64_t{0} : 0; // -mu(n) = -1
                                            bs += (ph ^ neg) - neg;
                                            gn += neg;
                                        }
                                        sum += term<T>(bs) + T(A[l]) * term<T>(nb + 2 * gn);
                                        gs += nb + 2 * gn;
                                        hard += nb;
                                    };
    #if LMO_VGATHER_SET
                                    if constexpr (NARROW) {
    #if defined(LMO_VPOPCNT_ON)
                                        // A word at a time: its 64 entries of lm in 4 vectors, from its
                                        // top (k down), the qualifying ones packed. Batches of 64 to 127.
                                        alignas(64) uint32_t bn[LEAF_BATCH + 64 + 16];
                                        alignas(64) int32_t be[LEAF_BATCH + 64 + 16];
                                        uint64_t bv[LEAF_BATCH + 64 + LEAF_LANES];
                                        unsigned nb = 0;
                                        const __m512i rev = _mm512_setr_epi32(15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0);
                                        const __m512i qv = _mm512_set1_epi32(static_cast<int32_t>(qi));
                                        // The numbers of a word's indices, from its top, less its turn base.
                                        // One phase (mod 30) hoists the load out of the word loop as before.
                                        __m512i wd[4];
                                        auto load_w = [&]() __attribute__((always_inline)) {
                                            for (unsigned c = 0; c < 4; ++c)
                                                wd[c] = _mm512_loadu_si512(LM_W64.down[ph] + 16 * c);
                                        };
                                        load_w();
                                        for (;;) {
                                            if (w) {
                                                const __m512i nwv = _mm512_set1_epi32(static_cast<int32_t>(nw));
                                                for (unsigned c = 0; c < 4; ++c) {
                                                    // k = 64 wi + 63 - 16 c - t for lane t: memory [base, base + 16),
                                                    // read up to top only (the last word of lm may be partial).
                                                    const uint64_t base = wi * 64 + 48 - 16 * c;
                                                    const uint64_t lim = top + 1 > base ? std::min<uint64_t>(top + 1 - base, 16) : 0;
                                                    const __mmask16 ml = static_cast<__mmask16>(lim >= 16 ? 0xFFFFu : (1u << lim) - 1);
                                                    const __m512i ev = _mm512_permutexvar_epi32(rev, _mm512_maskz_mov_epi32(ml, lmt.vec16(base)));
                                                    const __mmask16 m = _mm512_mask_cmpgt_epi32_mask(static_cast<__mmask16>(w >> (16 * c)),
                                                                                                     _mm512_abs_epi32(ev), qv);
                                                    _mm512_storeu_si512(bn + nb, _mm512_maskz_compress_epi32(m, _mm512_add_epi32(nwv, wd[c])));
                                                    _mm512_storeu_si512(be + nb, _mm512_maskz_compress_epi32(m, ev));
                                                    nb += static_cast<unsigned>(__builtin_popcount(static_cast<unsigned>(m)));
                                                }
                                            }
                                            const bool end = wi == il;
                                            if (nb >= LEAF_BATCH || (end && nb)) {
                                                process(bn, be, bv, nb);
                                                nb = 0;
                                            }
                                            if (end) break;
                                            --wi;
                                            ph = ph ? ph - 1 : static_cast<unsigned>(LM_PHASES - 1);
                                            nw -= LM_W64.step[ph];
                                            if constexpr (LM_PHASES > 1) load_w();
                                            w = b[wi] & (wi == il ? mlo : ~uint64_t{0});
                                        }
    #else
                                        // A word at a time: its 64 entries of lm in 8 vectors, from its
                                        // top (k down), the qualifying ones packed by PACK8, highest lane
                                        // first. Batches of 64 to 127.
                                        alignas(32) uint32_t bn[LEAF_BATCH + 64 + 8];
                                        alignas(32) int32_t be[LEAF_BATCH + 64 + 8];
                                        uint64_t bv[LEAF_BATCH + 64 + LEAF_LANES];
                                        unsigned nb = 0;
                                        const __m256i qv = _mm256_set1_epi32(static_cast<int32_t>(qi)),
                                                      lanes = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
                                        __m256i wu[8]; // a word's indices 8 c to 8 c + 7, less its turn base
                                        auto load_w = [&]() __attribute__((always_inline)) {
                                            for (unsigned c = 0; c < 8; ++c)
                                                wu[c] = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(LM_W64.up[ph] + 8 * c));
                                        };
                                        load_w();
                                        for (;;) {
                                            if (w) {
                                                const __m256i nwv = _mm256_set1_epi32(static_cast<int32_t>(nw));
                                                for (unsigned c = 8; c-- > 0;) {
                                                    // k = 64 wi + 8 c + t for lane t, its tier bit 63 - 8 c - t:
                                                    // byte 7 - c of w, reversed. Read up to top only (the last
                                                    // word of lm may be partial).
                                                    const uint64_t base = wi * 64 + 8 * c;
                                                    const __m256i raw = lmt.vec8(base);
                                                    const __m256i ev =
                                                        base + 8 <= top + 1
                                                            ? raw
                                                            : _mm256_and_si256(raw, _mm256_cmpgt_epi32(_mm256_set1_epi32(static_cast<int32_t>(
                                                                                              top + 1 > base ? top + 1 - base : 0)),
                                                                                          lanes));
                                                    const unsigned m =
                                                        static_cast<unsigned>(_mm256_movemask_ps(_mm256_castsi256_ps(
                                                            _mm256_cmpgt_epi32(_mm256_abs_epi32(ev), qv)))) &
                                                        PACK8.rev[(w >> (56 - 8 * c)) & 0xFF];
                                                    const __m256i pm = _mm256_cvtepu8_epi32(
                                                        _mm_loadl_epi64(reinterpret_cast<const __m128i*>(PACK8.pack[m])));
                                                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(be + nb), _mm256_permutevar8x32_epi32(ev, pm));
                                                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(bn + nb),
                                                                        _mm256_permutevar8x32_epi32(_mm256_add_epi32(nwv, wu[c]), pm));
                                                    nb += static_cast<unsigned>(__builtin_popcount(m));
                                                }
                                            }
                                            const bool end = wi == il;
                                            if (nb >= LEAF_BATCH || (end && nb)) {
                                                process(bn, be, bv, nb);
                                                nb = 0;
                                            }
                                            if (end) break;
                                            --wi;
                                            ph = ph ? ph - 1 : static_cast<unsigned>(LM_PHASES - 1);
                                            nw -= LM_W64.step[ph];
                                            if constexpr (LM_PHASES > 1) load_w();
                                            w = b[wi] & (wi == il ? mlo : ~uint64_t{0});
                                        }
    #endif
                                    } else
    #endif
                                    {
                                        uint64_t ke = (wi << 6) + 63; // word wi's top entry of lm, counting down
                                        for (bool more = true; more;) {
                                            LeafN bn[LEAF_BATCH];
                                            int32_t be[LEAF_BATCH];
                                            uint64_t bv[LEAF_BATCH];
                                            unsigned nb = 0;
                                            do {
                                                if (!w) { // the next word down
                                                    if (wi == il) {
                                                        more = false;
                                                        break;
                                                    }
                                                    --wi;
                                                    ph = ph ? ph - 1 : static_cast<unsigned>(LM_PHASES - 1);
                                                    nw -= LM_W64.step[ph];
                                                    ke -= 64;
                                                    w = b[wi] & (wi == il ? mlo : ~uint64_t{0});
                                                    continue;
                                                }
                                                const unsigned j = static_cast<unsigned>(__builtin_ctzll(w));
                                                w &= w - 1;
                                                const int32_t e = lmt[ke - j];
                                                bn[nb] = static_cast<LeafN>(nw + LM_W64.down[ph][j]);
                                                be[nb] = e;
                                                nb += static_cast<uint64_t>(e < 0 ? -e : e) > qi;
                                            } while (nb < LEAF_BATCH);
                                            if (!nb) break;
                                            process(bn, be, bv, nb);
                                        }
                                    }
                                    G[l] += gs;
                                    settle(l, lo);
                                };
                                if constexpr (WIDE<T>) {
                                    if (narrow_ok && (!NBASE || ((top >> 6) - il + 1) * 240 < (uint64_t{1} << LMO_LEAF_SPAN_BITS_SET)))
                                        walk(std::true_type{}, std::bool_constant<NBASE>{});
                                    else
                                        walk(std::false_type{}, std::false_type{});
                                } else {
                                    walk(std::true_type{}, std::false_type{});
                                }
                            }
                            A[l] += cnt;
                            if constexpr (COUNT_D_LEVELS_SET) lv[l] += sum - sum_l;
                            if (l < last) { // cross off p_(b+1) for the next level
                                const uint64_t q = h.p;
                                uint64_t removed = 0;
                                if (q < LMO_MASK_Q) {
                                    const uint64_t* const M = mw[l].data();
                                    uint64_t r = b0 % q * inv8[l] % q; // word 0's mask
                                    for (uint64_t blk = 0; blk < W / LMO_BLOCK_WORDS; ++blk) {
#if LMO_VCROSS_SET && defined(LMO_VPOPCNT_ON)
                                        __m512i acc = _mm512_setzero_si512();
                                        for (uint64_t i = blk * LMO_BLOCK_WORDS; i < (blk + 1) * LMO_BLOCK_WORDS; i += 8) {
                                            const __m512i m = _mm512_loadu_si512(M + r), old = _mm512_loadu_si512(words.data() + i);
                                            _mm512_storeu_si512(words.data() + i, _mm512_andnot_si512(m, old));
                                            acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(_mm512_and_si512(old, m)));
                                            r += 8;
                                            r = r >= q ? r - q : r;
                                        }
                                        const uint64_t run = static_cast<uint64_t>(_mm512_reduce_add_epi64(acc));
#elif LMO_VCROSS_SET
                                        __m256i acc = _mm256_setzero_si256(); // by bytes
                                        for (uint64_t i = blk * LMO_BLOCK_WORDS; i < (blk + 1) * LMO_BLOCK_WORDS; i += 8) {
                                            __m256i* const o = reinterpret_cast<__m256i*>(words.data() + i);
                                            const __m256i m0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(M + r)),
                                                          m1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(M + r + 4)),
                                                          o0 = _mm256_loadu_si256(o), o1 = _mm256_loadu_si256(o + 1);
                                            _mm256_storeu_si256(o, _mm256_andnot_si256(m0, o0));
                                            _mm256_storeu_si256(o + 1, _mm256_andnot_si256(m1, o1));
                                            acc = _mm256_add_epi8(acc, _mm256_add_epi8(popcount_bytes(_mm256_and_si256(o0, m0)),
                                                                                       popcount_bytes(_mm256_and_si256(o1, m1))));
                                            r += 8;
                                            r = r >= q ? r - q : r;
                                        }
                                        const uint64_t run = sum_epi64(sum_bytes(acc));
#else
                                        uint64_t run = 0;
                                        for (uint64_t i = blk * LMO_BLOCK_WORDS; i < (blk + 1) * LMO_BLOCK_WORDS; i += 8) {
                                            const uint64_t* const m = M + r;
                                            for (uint64_t t = 0; t < 8; ++t) {
                                                const uint64_t old = words[i + t];
                                                run += static_cast<uint64_t>(__builtin_popcountll(old & m[t]));
                                                words[i + t] = old & ~m[t];
                                            }
                                            r += 8;
                                            r = r >= q ? r - q : r;
                                        }
#endif
                                        ctr[blk] -= static_cast<uint32_t>(run);
                                        removed += run;
                                    }
                                } else if (q >= LMO_DIRECT_Q && LMO_UNROLL) {
                                    const WheelPrime& P = wp[l];
                                    const uint64_t end = b0 + SB;
                                    uint64_t tb = turn_byte[l], jj = turn_pos[l];
                                    auto cross = [&](uint64_t byte, uint8_t mk) __attribute__((always_inline)) {
                                        uint8_t& bt = B[byte - b0];
                                        const uint64_t hit = (bt & mk) != 0;
                                        bt = static_cast<uint8_t>(bt & ~mk);
                                        ctr[(byte - b0) / LMO_BLOCK_BYTES] -= static_cast<uint32_t>(hit);
                                        removed += hit;
                                    };
                                    // The offsets grow along the turn: the first one past the
                                    // segment ends it. The turn under way first, then whole
                                    // turns, then the last one's multiples inside the segment.
                                    bool open = true;
                                    if (jj) {
                                        for (; jj < WHEEL_SIZE && (open = tb + P.off[jj] < end); ++jj)
                                            cross(tb + P.off[jj], P.bit[jj]);
                                        if (open) {
                                            jj = 0;
                                            tb += q;
                                        }
                                    }
                                    if (open) {
                                        const uint64_t o0 = P.off[0], o1 = P.off[1], o2 = P.off[2], o3 = P.off[3];
                                        const uint64_t o4 = P.off[4], o5 = P.off[5], o6 = P.off[6], o7 = P.off[7];
                                        for (; tb + o7 < end; tb += q) {
                                            cross(tb + o0, P.bit[0]);
                                            cross(tb + o1, P.bit[1]);
                                            cross(tb + o2, P.bit[2]);
                                            cross(tb + o3, P.bit[3]);
                                            cross(tb + o4, P.bit[4]);
                                            cross(tb + o5, P.bit[5]);
                                            cross(tb + o6, P.bit[6]);
                                            cross(tb + o7, P.bit[7]);
                                        }
                                        for (; tb + P.off[jj] < end; ++jj) cross(tb + P.off[jj], P.bit[jj]); // stops by jj = 7
                                    }
                                    turn_byte[l] = tb;
                                    turn_pos[l] = static_cast<uint8_t>(jj);
                                } else if (q >= LMO_DIRECT_Q) {
                                    const WheelPrime& P = wp[l];
                                    const uint64_t end = b0 + SB;
                                    uint64_t tb = turn_byte[l], jj = turn_pos[l];
                                    uint64_t byte = tb + P.off[jj];
                                    while (byte < end) {
                                        uint8_t& bt = B[byte - b0];
                                        const uint8_t mk = P.bit[jj];
                                        const uint64_t hit = (bt & mk) != 0;
                                        bt = static_cast<uint8_t>(bt & ~mk);
                                        ctr[(byte - b0) / LMO_BLOCK_BYTES] -= static_cast<uint32_t>(hit);
                                        removed += hit;
                                        if (++jj == WHEEL_SIZE) {
                                            jj = 0;
                                            tb += q;
                                        }
                                        byte = tb + P.off[jj];
                                    }
                                    turn_byte[l] = tb;
                                    turn_pos[l] = static_cast<uint8_t>(jj);
                                } else {
                                    // Multiple by multiple, block by block: the
                                    // bits a block loses add up in a register
                                    // and its counter is written once.
                                    const WheelPrime& P = wp[l];
                                    const uint64_t end = b0 + SB;
                                    uint64_t tb = turn_byte[l], jj = turn_pos[l];
                                    uint64_t byte = tb + P.off[jj];
                                    while (byte < end) {
                                        const uint64_t blk = (byte - b0) / LMO_BLOCK_BYTES;
                                        const uint64_t bend = std::min(end, b0 + (blk + 1) * LMO_BLOCK_BYTES);
                                        uint64_t run = 0;
                                        do {
                                            uint8_t& bt = B[byte - b0];
                                            const uint8_t mk = P.bit[jj];
                                            run += (bt & mk) != 0;
                                            bt = static_cast<uint8_t>(bt & ~mk);
                                            if (++jj == WHEEL_SIZE) {
                                                jj = 0;
                                                tb += q;
                                            }
                                            byte = tb + P.off[jj];
                                        } while (byte < bend);
                                        ctr[blk] -= static_cast<uint32_t>(run);
                                        removed += run;
                                    }
                                    turn_byte[l] = tb;
                                    turn_pos[l] = static_cast<uint8_t>(jj);
                                }
                                cnt -= removed;
                            }
                        }
                    }
                    };
#if LMO_VWALK_SET == 2
                    if (!here.shared_l2) segments.template operator()<true>();
                    else segments.template operator()<false>();
#else
                    segments.template operator()<LMO_VWALK_SET != 0>();
#endif
                    chunk_sum[k] = sum;
                    chunk_hard[k] = hard;
                }
            } catch (...) {
                errors[w] = std::current_exception();
            }
        };
        run_workers(workers, work);
        for (auto& e : errors)
            if (e) std::rethrow_exception(e);
        if constexpr (COUNT_TABLE_CHECK_SET) {
            uint64_t changed = 0;
            for (const TableSum& t : tsum) {
                if (table_sum(t.p, t.bytes, threads) == t.sum) continue;
                ++changed;
                std::fprintf(stderr, "            the %s CHANGED during the hard leaves (%s bytes)\n", t.name,
                             thousands(t.bytes).c_str());
            }
            std::fprintf(stderr, "            %llu of %zu tables changed during the hard leaves\n",
                         static_cast<unsigned long long>(changed), tsum.size());
        }
        std::vector<uint64_t> before(nl, 0); // each level's numbers left in the chunks before k
        std::vector<T> dsv(COUNT_D_LEVELS_SET ? nl : 0), dhy(COUNT_D_LEVELS_SET ? nl : 0); // per level: the sieve's part, the closing term
        if constexpr (COUNT_D_LEVELS_SET)
            for (unsigned w = 0; w < workers; ++w)
                for (uint64_t l = 0; l < nl; ++l) dsv[l] += dlev[size_t{w} * nl + l];
        for (uint64_t k = 0; k < nchunks; ++k) {
            phi += chunk_sum[k];
            r.hard += chunk_hard[k];
            r.segments += chunk_segs[k];
            r.hyp_events += chunk_ev[k];
            for (uint64_t l = 0; l < nl; ++l) {
                if (L[l].hu) {
                    HypQ& z = hq[l];
                    if (z.kg == k) z.g += before[l];
                    if (z.kh == k) z.h += before[l];
                    if (z.ku == k) z.u += before[l];
                }
                phi += T(before[l]) * term<T>(sgn[k * nl + l]);
                if constexpr (COUNT_D_LEVELS_SET) dsv[l] += T(before[l]) * term<T>(sgn[k * nl + l]);
                before[l] += acc[k * nl + l];
            }
        }
        // - Phi(G) M(U) + M(H) Phi(H), M = Phi - E.
        for (uint64_t l = 0; l < nl; ++l) {
            const HardLevel& h = L[l];
            if (!h.hu) continue;
            const HypQ& z = hq[l];
            if (z.kg == UINT64_MAX || z.kh == UINT64_MAX || z.ku == UINT64_MAX)
                throw std::logic_error("count: a hyperbola query was missed");
            phi += term<T>(z.h - E(h, h.hh)) * z.h - T(z.g) * term<T>(z.u - E(h, h.hu));
            if constexpr (COUNT_D_LEVELS_SET) dhy[l] = term<T>(z.h - E(h, h.hh)) * z.h - T(z.g) * term<T>(z.u - E(h, h.hu));
        }
        if constexpr (COUNT_D_LEVELS_SET) {
            auto sdec = [](T v) { // signed, mod 2^64 or 2^128
                const u128 u = WIDE<T> ? static_cast<u128>(v) : static_cast<u128>(static_cast<int64_t>(static_cast<uint64_t>(v)));
                const bool neg = (u >> 127) != 0;
                return (neg ? std::string("-") : std::string()) + to_dec(neg ? u128{0} - u : u);
            };
            const char* const env = std::getenv("COUNT_D_LEVELS");
            const std::string path = env && *env ? env : "d_levels.txt";
            std::FILE* const f = std::fopen(path.c_str(), "w");
            if (!f) throw std::runtime_error("count: cannot write " + path);
            std::fprintf(f, "# D = %s, before the hard leaves %s\n", sdec(phi).c_str(), sdec(phi_easy).c_str());
            std::fprintf(f, "# level prime flags sieve_part closing_term primes_E Phi(G) Phi(H) Phi(U)\n");
            for (uint64_t l = 0; l < nl; ++l) {
                const HardLevel& h = L[l];
                const HypQ& z = hq[l];
                std::fprintf(f, "%llu %llu %s %s %s %s %llu %llu %llu\n", static_cast<unsigned long long>(l),
                             static_cast<unsigned long long>(h.p), h.hu ? (h.hw ? "hw" : "h") : "-", sdec(dsv[l]).c_str(),
                             sdec(dhy[l]).c_str(), sdec(dpre[l]).c_str(), static_cast<unsigned long long>(z.g), static_cast<unsigned long long>(z.h),
                             static_cast<unsigned long long>(z.u));
            }
            std::fclose(f);
        }
    }
    r.hard_s = lap();
    r.phi = phi;
    return r;
}

// Gourdon's algorithm (X. Gourdon, 2001) as primecount implements it, with
// z = y: pi(N) = A - B + C + D + Phi0 + Sigma. y runs from N^(1/3) to sqrt(N)
// like LMO's cut, but the special leaves split by their prime p:
//   Phi0   LMO's ordinary leaves, at k = pi(N^(1/4)) (at most 8) primes;
//   D      the hard leaves (v >= p^2, so p <= N^(1/4)): LMO's hard sieve,
//          from level k on, the leaves below y by the hyperbola;
//   C      the easy leaves of the p past (N/y)^(1/3) up to x* =
//          max(N / y^2, N^(1/4)): pi(v) - b + 2, b = pi(p);
//   A      past x* up to N^(1/3), only their pi(v), weighted 1 or 2;
//   B      sum over y < p <= sqrt(N) of pi(N / p): the P2 sieve pass;
//   Sigma  closed forms for the rest (the value-one leaves, the -b + 2).
// The leaves of A and C read pi(v) for every v below sqrt(N), so they are
// visited segment by segment of v, each segment's slice of the count index
// staying in cache. Every term can be checked against
// `primecount N -a ALPHA --Sigma` (--Phi0, --B, --AC, --D) at the same y.

// phi(t, k) for k <= 8: the primorial table up to p_6 = 13, then 17 and 19.
template <typename T>
T phi_k(const Counter& C, T t, uint64_t k) {
    if constexpr (WIDE<T>)
        if (t <= UINT64_MAX) return phi_k<uint64_t>(C, static_cast<uint64_t>(t), k);
    if (k <= TINY) return tiny_at(C.tiny, t, k);
    if (k == 7) return tiny_at(C.tiny, t, TINY) - tiny_at(C.tiny, t / 17, TINY);
    return phi_k(C, t, 7) - phi_k(C, t / 19, 7);
}

// y = alpha N^(1/3) with alpha = 1.1 (log10 N - 11)^2, at least 1 and at
// most N^(1/6) (y <= sqrt(N)): the best alpha on the i5-11400F (12
// threads) was ~5, 8, 15-20, 20-25, 30, 55 at 1e13..1e18, flat within a
// few % around it. primecount's own default (20, 26, 33, 40, 51, 67 there)
// suits its algorithm, whose B and D cost differently.
double alpha_gourdon(u128 n) {
    const double x = static_cast<double>(n), d = std::max(0.0, std::log10(std::max(x, 2.0)) - 11);
    return std::clamp(1.1 * d * d, 1.0, std::max(1.0, std::pow(x, 1.0 / 6)));
}

struct GourdonTerms {
    uint64_t k = 0, x_star = 0;
    u128 sigma = 0, phi0 = 0; // mod 2^64 for a 64-bit N, as every sum here
    double sigma_s = 0, phi0_s = 0;
};

// Sigma and Phi0 for y in (N^(1/3), sqrt(N)]; lm = mu_lpf_table(y).
template <typename T>
GourdonTerms gourdon_terms(T N, uint64_t y, const Counter& C, const LmTable& lm, unsigned threads) {
    GourdonTerms g;
    const uint64_t x13 = icbrt(N), x14 = isqrt(isqrt(N)), sqrtx = isqrt(N), ny = div64(N, y);
    const uint64_t a = C.upto(y), pi_sqrtx = C.pi_at(sqrtx);
    g.k = std::min<uint64_t>(C.upto(x14), 8);
    g.x_star = std::clamp<uint64_t>(std::max(ny / y, x14), 1, y);
    auto t0 = std::chrono::steady_clock::now();

    // Sigma0..Sigma6, exact in 128 bits (some parts go negative).
    {
        using I = __int128;
        const I A = a, B = C.upto(x13), Cc = C.upto(isqrt(ny)), D = C.upto(g.x_star), P = pi_sqrtx;
        I s = A - 1 + P * (P - 1) / 2 - A * (A - 1) / 2;                          // Sigma0
        s += (A - B) * (A - B - 1) / 2;                                             // Sigma1
        s += A * (B - Cc - Cc * (Cc - 3) / 2 + D * (D - 3) / 2);                    // Sigma2
        s += B * (B - 1) * (2 * B - 1) / 6 - B - D * (D - 1) * (2 * D - 1) / 6 + D; // Sigma3
        // Sigma4: a * pi(N / (p y)) (as (N / y) / p, no product p y), x* < p <= sqrt(N / y); Sigma5: pi(N / p^2),
        // sqrt(N / y) < p <= N^(1/3); Sigma6: -pi(sqrt(N / p))^2, x* < p <= N^(1/3).
        const uint64_t sqrt_xy = isqrt(ny);
        I s4 = 0, s5 = 0, s6 = 0;
        for (uint64_t i = C.upto(g.x_star); i < C.n && C.p[i] <= x13; ++i) {
            const uint64_t p = C.p[i];
            if (p <= sqrt_xy)
                s4 += C.upto(ny / p);
            else
                s5 += C.upto(static_cast<uint64_t>(N / p / p));
            const I u = C.upto(isqrt(N / p));
            s6 += u * u;
        }
        s += A * s4 + s5 - s6;
        g.sigma = static_cast<T>(s);
    }
    g.sigma_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    // Phi0: mu(n) phi(N / n, k) over squarefree n <= y whose primes are all
    // past p_k, n = 1 included (LMO's ordinary leaves, at k).
    t0 = std::chrono::steady_clock::now();
    {
        const uint64_t K = g.k, ky = lm.size(); // p_k >= p_(LM_B): N >= GOURDON_MIN
        const uint64_t blocks = std::max<uint64_t>(1, std::min<uint64_t>(y / 4096, uint64_t{threads} * 16));
        std::atomic<uint64_t> next{0};
        Progress pg("Phi0", next, blocks);
        const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), blocks));
        std::vector<T> sums(workers, 0);
        const uint64_t nhi = static_cast<uint64_t>(u128{N} >> 64); // n <= nhi: N / n past 2^64
        auto work = [&](unsigned w) {
            T s = 0;
            for (uint64_t bk; (bk = next.fetch_add(1, std::memory_order_relaxed)) < blocks;) {
                // n = lm_number(k): lm leaves out the n with a factor <= p_k.
                const uint64_t from = std::max<uint64_t>(1, ky * bk / blocks), to = ky * (bk + 1) / blocks;
                for (uint64_t k = from; k < to; ++k) {
                    const int32_t e = lm[k];
                    if (static_cast<uint64_t>(e < 0 ? -e : e) <= K) continue; // lpf(n) <= p_k
                    const uint64_t n = lm_number(k);
                    T v;
                    if constexpr (WIDE<T>)
                        v = n > nhi ? T(phi_k(C, div64(N, n), K)) : phi_k(C, N / n, K);
                    else
                        v = phi_k(C, N / n, K);
                    s += e > 0 ? v : -v;
                }
            }
            sums[w] = s;
        };
        run_workers(workers, work);
        T s = phi_k(C, N, K);
        for (const T& v : sums) s += v;
        g.phi0 = s;
    }
    g.phi0_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return g;
}


// The A + C segment size, in count-index words (240 numbers each).
#ifndef AC_SEG_WORDS_SET
#define AC_SEG_WORDS_SET 512
#endif
constexpr uint64_t AC_SEG_WORDS = AC_SEG_WORDS_SET;
static_assert(AC_SEG_WORDS * 64 < 65536, "PiPairs counts a segment's primes in 16 bits");
// The reads crowd the lowest v (at 1e14 the first two of 82 segments took 58%
// of A + C's time, one thread each), so a segment spans at most 1/AC_GROWTH
// of the v before it, from AC_SEG_MIN_WORDS up to AC_SEG_WORDS (0: all
// segments of AC_SEG_WORDS).
#ifndef AC_GROWTH_SET
#define AC_GROWTH_SET 4
#endif
#ifndef AC_SEG_MIN_WORDS_SET
#define AC_SEG_MIN_WORDS_SET 32
#endif
constexpr uint64_t AC_GROWTH = AC_GROWTH_SET, AC_SEG_MIN_WORDS = AC_SEG_MIN_WORDS_SET;
static_assert(AC_SEG_MIN_WORDS >= 1 && AC_SEG_MIN_WORDS <= AC_SEG_WORDS, "the smallest segment within the default");

// X's bits from which A + C reads by div_fp (Prime): 64, lower only to test
// those reads at small N.
#ifndef AC_WIDE_BITS_SET
#define AC_WIDE_BITS_SET 64
#endif

struct AcStats {
    uint64_t c_primes = 0, a_primes = 0;
    uint64_t leaves = 0;     // pi(v) reads in the segments
    uint64_t c1_leaves = 0;  // C's leaves p q r, read from the whole index
    uint64_t segments = 0;
};

// A + C. For a prime p = p_b of C, X = N / p, its leaves with a prime m = q
// are q in (lo, hi], lo = max(p, N / p^3) (v < p^2), hi = y: the sparse ones
// q <= c0 = max(lo, sqrt(X)) each read pi(X / q); the clustered ones q > c0
// (X / q < q, many q per v) are counted from the other side, by the primes
// r <= X / q:
//   sum over q in (c0, hi] of pi(X / q) = pi(X / hi) (pi(hi) - pi(c0))
//     + sum over r in (X / hi, X / (c0 + 1)] of (pi(X / r) - pi(c0)),
// so each p reads pi(X / p_j) for j in two ranges of primes (where they
// overlap, once with weight 2). Below sqrt(y) a leaf's m can also be q r,
// p < q < r: those v < p^2 <= y are read from the index directly.
template <typename T>
T gourdon_ac(T N, uint64_t y, uint64_t k, uint64_t x_star, const Counter& C, unsigned threads, AcStats& st) {
    struct Range {
        uint64_t lo, hi, w; // pi(X / p_j), j in [lo, hi), times w
    };
    // X = N / p passes 2^64 from ~6e23 (C's smallest p, ~(N / y)^(1/3)):
    // then wide, its quotients by div_cap and its reads by div_fp (xd, X's
    // low 64 bits in X); every quotient it is read at is below 2^64.
    struct Prime {
        uint64_t X = 0;
        T XT = 0;
        double xd = 0;
        bool wide = false;
        uint64_t vmin = UINT64_MAX, vmax = 0; // its leaves' v
        void set(T x) {
            XT = x;
            X = static_cast<uint64_t>(x);
            xd = static_cast<double>(x);
            wide = !fits64(x) || (AC_WIDE_BITS_SET < 64 && x >> (AC_WIDE_BITS_SET % 64) != 0);
        }
        uint64_t q(uint64_t d, uint64_t cap = UINT64_MAX) const { return wide ? div_cap(XT, d, cap) : std::min(X / d, cap); }
        Range r[3];
        unsigned nr = 0;
        void add(uint64_t lo, uint64_t hi, uint64_t w) {
            if (lo < hi) r[nr++] = {lo, hi, w};
        }
    };
    const uint64_t sqrtx = isqrt(N), x13 = icbrt(N);
    const uint64_t pi_xs = C.upto(x_star), pi_x13 = C.upto(x13), pi_sqrty = C.upto(isqrt(y));
    const uint64_t i_c = std::max(k, C.upto(icbrt(div64(N, y)))); // C: p_(i+1), i in [i_c, pi(x*))
    T fixed = 0;                                                  // the terms without a pi(v) read
    std::vector<Prime> P;
    for (uint64_t i = i_c; i < pi_xs; ++i) {
        const uint64_t p = C.p[i], b = i + 1;
        Prime e;
        e.set(N / p);
        const uint64_t lo = std::max(p, static_cast<uint64_t>(e.XT / p / p)), hi = e.q(p, y); // N / p^3 <= y
        if (lo < hi) {
            const uint64_t c0 = std::clamp(isqrt(e.XT), lo, hi);
            const uint64_t j_lo = C.upto(lo), j_hi = C.upto(hi), j_c0 = C.upto(c0);
            // The reflected range, empty at c0 = hi; else X / hi < X / c0 <= sqrt(X) < y.
            const uint64_t r_lo = c0 < hi ? C.upto(e.q(hi)) : 0, r_hi = c0 < hi ? std::max(r_lo, C.upto(e.q(c0 + 1))) : 0;
            fixed += (T(2) - b) * (j_hi - j_lo) + T(r_lo) * (j_hi - j_c0) - T(j_c0) * (r_hi - r_lo);
            // The sparse range [j_lo, j_c0) and the reflected [r_lo, r_hi).
            const uint64_t a0 = std::min(j_lo, r_lo), a1 = std::max(j_lo, r_lo);
            const uint64_t z0 = std::min(j_c0, r_hi), z1 = std::max(j_c0, r_hi);
            if (a1 < z0) { // overlapping
                e.add(a0, a1, 1);
                e.add(a1, z0, 2);
                e.add(z0, z1, 1);
            } else {
                e.add(j_lo, j_c0, 1);
                e.add(r_lo, r_hi, 1);
            }
        }
        P.push_back(e);
    }
    const uint64_t nc = P.size();
    st.c_primes = nc;
    // A: p in (x*, N^(1/3)], q in (p, sqrt(X)], weight 1 up to q <= X / y, then 2.
    for (uint64_t i = pi_xs; i < pi_x13; ++i) {
        const uint64_t p = C.p[i];
        Prime e;
        e.set(N / p);
        const uint64_t s = isqrt(e.XT);
        const uint64_t j2 = std::max(i + 1, C.upto(s)), j1 = std::clamp(C.upto(e.q(y, s)), i + 1, j2);
        e.add(i + 1, j1, 1);
        e.add(j1, j2, 2);
        P.push_back(e);
    }
    st.a_primes = P.size() - nc;
    mem_note("primos de A + C", P.capacity() * sizeof(Prime));
    for (Prime& e : P)
        for (unsigned t = 0; t < e.nr; ++t) {
            e.vmax = std::max(e.vmax, e.q(C.p[e.r[t].lo]));
            e.vmin = std::min(e.vmin, e.q(C.p[e.r[t].hi - 1]));
        }

    // Reciprocals for every p_j a read divides by (the C1 leaves p q r
    // divide by smaller r, up to y / q).
    uint64_t jmax = C.upto(std::min(y, y / C.p[std::min(i_c + 1, C.n - 1)]));
    for (const Prime& e : P)
        for (unsigned t = 0; t < e.nr; ++t) jmax = std::max(jmax, e.r[t].hi);
    const Recips R = make_recips(C, jmax, threads);
    mem_note("reciprocos", R.m.capacity() * 8 + R.sh.capacity());
    constexpr uint64_t WORD = 64 / WHEEL_SIZE * WHEEL_MOD; // 240 numbers
    const uint64_t SEG = AC_SEG_WORDS * WORD, end = sqrtx + 1;
    // Segments below zb read the count index; past it (limit < top) come
    // windows of it (see the workers below).
    const uint64_t zb = C.limit < C.top ? std::min(end, (C.limit + 1) / WORD * WORD) : end;
    if (zb < end && !AC_PI_SEG) throw std::logic_error("count: A + C past the count index needs AC_PI_SEG");
    std::vector<uint64_t> sb{0}; // segment i: v in [sb[i], sb[i + 1])
    auto cut = [&](uint64_t stop) {
        while (sb.back() < stop) {
            const uint64_t at = sb.back();
            const uint64_t len =
                AC_GROWTH ? std::clamp(at / std::max<uint64_t>(AC_GROWTH, 1) / WORD * WORD, AC_SEG_MIN_WORDS * WORD, SEG) : SEG;
            sb.push_back(std::min(stop, at + len));
        }
    };
    cut(zb);
    std::vector<uint64_t> phase{0, sb.size() - 1}; // phase i: segments [phase[i], phase[i + 1]); 0 on the index
    const uint64_t win_n = pi_window_words(C, threads) * WORD;
    mem_note("ventanas del indice", 2 * (win_n / WORD + 1) * 10);
    for (uint64_t at = zb; at < end; at += win_n) {
        cut(std::min(end, at + win_n));
        phase.push_back(sb.size() - 1);
    }
    const uint64_t nseg = sb.size() - 1;
    st.segments = nseg;
    mem_note("cortes de segmento", sb.capacity() * 8);
    const uint64_t i_c1 = std::min(pi_xs, pi_sqrty); // C's leaves p q r: i in [i_c, i_c1)
    const uint64_t n1 = i_c1 > i_c ? i_c1 - i_c : 0; // the p q r first: the longest
    // The tasks in one order (the C1 leaves, the index's segments, then the
    // windows'), with no barrier between windows: window k (segments
    // [phase[k + 1], phase[k + 2])) goes into buffer k % 2, sieved by the
    // worker that takes window k - 1's first segment (window 0 before they
    // start) once window k - 2's segments are all done, on `threads` threads
    // of its own: one alone falls behind the others' segments of window k. A
    // worker taking a segment of window k waits until it is sieved. The others
    // go on meanwhile.
    std::atomic<uint64_t> next{0};
    // The C1 leaves are the long tasks and they go first, so each kind
    // gets its own percentage: with one, 8,265 leaves read as 0.0% of
    // 25.7 million tasks at 1e25 for hours.
    Progress pg(n1 ? "A + C leaves" : "A + C", next, n1 + nseg);
    pg.split_at(n1, "A + C segments");
    // And a segment's cost is the reads it makes, not its existence: the
    // reads crowd the low v, so at 1e22 the first 0.8% of the segments took
    // 79% of the pass and counting them put the estimate at 56 h for 345 s.
    // The read density goes about as 1/v, flattening below a segment's own
    // width, so the work up to segment k goes as log((v_k + SEG)/SEG): each
    // segment's own log telescopes into that, leaving nothing to store.
    pg.weigh([&sb, n1, SEG](uint64_t d) {
        if (d <= n1) return static_cast<double>(d);
        return static_cast<double>(n1) +
               std::log(static_cast<double>(sb[d - n1] + SEG) / static_cast<double>(SEG));
    });
    const uint64_t nwin = phase.size() - 2;
    PiWindow buf[2];
    uint64_t base_next = 0; // the bitmap primes before the next window to sieve
    std::vector<std::atomic<uint64_t>> done(nwin);
    std::vector<uint8_t> ready(nwin, 0); // under mu
    std::mutex mu;
    std::condition_variable cv;
    auto fill = [&](uint64_t k, unsigned th) {
        if (k >= 2) {
            const uint64_t want = phase[k] - phase[k - 1]; // window k - 2's segments
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&] { return done[k - 2].load(std::memory_order_acquire) == want; });
        }
        const uint64_t wa = sb[phase[k + 1]] / WORD, wb = (sb[phase[k + 2]] + WORD - 1) / WORD;
        if (k == 0) base_next = C.before(wa);
        buf[k % 2].fill(C, wa, wb, base_next, th);
        base_next += buf[k % 2].total;
        std::lock_guard<std::mutex> lk(mu);
        ready[k] = 1;
        cv.notify_all();
    };
    const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), std::max<uint64_t>(1, n1 + nseg)));
    std::vector<T> sums(workers, 0);
    std::vector<uint64_t> reads(workers, 0), reads3(workers, 0);
    auto work = [&](unsigned w) {
        T sum = 0;
        uint64_t nr = 0, nr3 = 0;
        PiPairs pairs;
        for (uint64_t t; (t = next.fetch_add(1, std::memory_order_relaxed)) < n1 + nseg;) {
            if (t < n1) { // C's leaves p q r of one p: -(pi(v) - b + 2)
                const uint64_t i = i_c + t, p = C.p[i], b = i + 1;
                const T X = N / p;
                const uint64_t m_min = static_cast<uint64_t>(X / p / p); // N / p^3 <= y
                T s = 0;
                uint64_t cnt = 0;
                for (uint64_t jq = i + 1; C.p[jq + 1] <= y / C.p[jq]; ++jq) { // p_jq p_(jq+1) <= y
                    const uint64_t q = C.p[jq];
                    const uint64_t lo = C.upto(std::max(q, m_min / q)), hi = C.upto(y / q);
                    if (lo >= hi) continue;
                    const T xq = X / q; // past 2^64 only from ~6e23, as Prime's X
                    s += fits64(xq) && (AC_WIDE_BITS_SET >= 64 || xq >> (AC_WIDE_BITS_SET % 64) == 0)
                             ? sum_pi_quot(C, R, static_cast<uint64_t>(xq), lo, hi)
                                    : sum_pi_quot_fp(C, static_cast<double>(xq), static_cast<uint64_t>(xq), lo, hi);
                    cnt += hi - lo;
                }
                sum -= s + (T(2) - b) * cnt;
                nr3 += cnt;
                continue;
            }
            const uint64_t sg = t - n1, low = sb[sg], high = sb[sg + 1];
            const PiWindow* win = nullptr; // the segment's window, or the index
            uint64_t k = 0;
            if (sg >= phase[1]) {
                k = static_cast<uint64_t>(std::upper_bound(phase.begin() + 2, phase.end(), sg) - (phase.begin() + 2));
                {
                    std::unique_lock<std::mutex> lk(mu);
                    cv.wait(lk, [&] { return ready[k] != 0; });
                }
                if (sg == phase[k + 1] && k + 1 < nwin) fill(k + 1, threads); // the next window, by this worker
                win = &buf[k % 2];
            }
            const bool by_seg = AC_PI_SEG && low > 0; // the first segment's v < 7 need upto's own count
            if (by_seg) {
                const uint64_t w0 = low / WORD;
                if (win) pairs.build(win->at(w0), win->before(w0), low, high);
                else pairs.build(C.bits.data() + w0, C.before(w0), low, high);
            }
            auto visit = [&](const Prime& e) {
                if (e.vmax < low || e.vmin >= high) return;
                const uint64_t X = e.X;
                const uint64_t j0 = C.upto(e.q(high, C.limit));       // v < high: p_j > X / high
                const uint64_t j1 = low ? C.upto(e.q(low, C.limit)) : C.n; // v >= low: p_j <= X / low
                for (unsigned r = 0; r < e.nr; ++r) {
                    const uint64_t lo = std::max(e.r[r].lo, j0), hi = std::min(e.r[r].hi, j1);
                    if (lo >= hi) continue;
                    uint64_t s;
                    if (e.wide)
                        s = by_seg ? sum_pi_pairs_fp(pairs, C.p, e.xd, X, lo, hi)
                                   : sum_pi_quot_fp(C, e.xd, X, lo, hi);
                    else if (by_seg && hi <= R.size())
                        s = X < (uint64_t{1} << RECIP_BITS) ? sum_pi_pairs<false>(pairs, R, C.p, X, lo, hi)
                                                            : sum_pi_pairs<true>(pairs, R, C.p, X, lo, hi);
                    else if (!win)
                        s = sum_pi_quot(C, R, X, lo, hi);
                    else // make_recips covers every range's hi: never past the index
                        throw std::logic_error("count: A + C read past the count index");
                    sum += T(e.r[r].w) * s;
                    nr += hi - lo;
                }
            };
            for (uint64_t i = 0; i < nc; ++i) visit(P[i]);
            // A's p with a leaf here: sqrt(N / p) < high and N / p^2 > low.
            const uint64_t ia = std::max(pi_xs, C.upto(div_cap(N / high, high, x13)));
            const uint64_t ib = low ? std::min(pi_x13, C.upto(std::min(isqrt(N / low), x13))) : pi_x13;
            for (uint64_t i = ia; i < ib; ++i) visit(P[nc + i - pi_xs]);
            if (win && done[k].fetch_add(1, std::memory_order_acq_rel) + 1 == phase[k + 2] - phase[k + 1]) {
                std::lock_guard<std::mutex> lk(mu); // a sieving worker may wait for it
                cv.notify_all();
            }
        }
        sums[w] += sum;
        reads[w] += nr;
        reads3[w] += nr3;
    };
    if (nwin) fill(0, threads);
    run_workers(workers, work);
    T ac = fixed;
    for (unsigned w = 0; w < workers; ++w) {
        ac += sums[w];
        st.leaves += reads[w];
        st.c1_leaves += reads3[w];
    }
    return ac;
}

struct GourdonRun {
    GourdonTerms g;
    AcStats ac_st;
    LmoStats lmo; // D: its hard sieve
    P2Pass pass;  // B
    uint64_t a = 0;
    u128 ac = 0, b = 0, d = 0, pi = 0; // mod 2^64 for a 64-bit N
    bool wide = false;                 // N's arithmetic on 128 bits
    double lm_s = 0, ac_s = 0, d_s = 0, b_s = 0;
};

// Tests: 1 leaves A + C and B out (0, so pi(N) is wrong), for D alone at large N.
#ifndef COUNT_D_ONLY_SET
#define COUNT_D_ONLY_SET 0
#endif
template <typename T>
GourdonRun pi_gourdon(T N, uint64_t y, const Counter& C, unsigned threads, uint64_t seg_bits, uint64_t seg_max_bits) {
    GourdonRun R;
    R.wide = WIDE<T>;
    auto t0 = std::chrono::steady_clock::now();
    auto lap = [&]() {
        const auto t1 = std::chrono::steady_clock::now();
        const double s = std::chrono::duration<double>(t1 - t0).count();
        t0 = t1;
        return s;
    };
    const uint64_t a = C.upto(y), pi_sqrtx = C.pi_at(isqrt(N));
    R.a = a;
    const LmTable lm = mu_lpf_table(y, C, threads);
    mem_note("tabla mu/lpf", lm.bytes());
    R.lm_s = lap();
    R.g = gourdon_terms(N, y, C, lm, threads);
    lap();
    const T ac = COUNT_D_ONLY_SET ? T(0) : gourdon_ac(N, y, R.g.k, R.g.x_star, C, threads, R.ac_st);
    R.ac_s = lap();
    const uint64_t d_from = std::max<uint64_t>(R.g.k, TINY);
    if constexpr (WIDE<T>)
        R.lmo = y > LMO_NBASE_FROM_SET ? phi_lmo<T, true>(N, a, y, C, lm, threads, seg_bits, seg_max_bits, d_from)
                              : phi_lmo<T, false>(N, a, y, C, lm, threads, seg_bits, seg_max_bits, d_from);
    else
        R.lmo = phi_lmo(N, a, y, C, lm, threads, seg_bits, seg_max_bits, d_from);
    const T d = static_cast<T>(R.lmo.phi);
    R.d_s = lap();
    // B = sum over y < p <= sqrt(N) of pi(N / p) = P2 + the pi(p - 1) it
    // subtracts: pi(p_i - 1) = i for i in [a, pi(sqrt N)).
    if (!COUNT_D_ONLY_SET) R.pass = p2_by_sieve(N, a, pi_sqrtx, C, threads);
    const T b = COUNT_D_ONLY_SET ? T(0) : static_cast<T>(R.pass.p2) + T(a + pi_sqrtx - 1) * (pi_sqrtx - a) / 2;
    R.b_s = lap();
    R.ac = ac;
    R.b = b;
    R.d = d;
    R.pi = ac - b + d + static_cast<T>(R.g.phi0) + static_cast<T>(R.g.sigma);
    return R;
}

// pi(N)'s parts, for the breakdown.
struct Parts {
    uint64_t t = 0;  // |T(N)|
    uint64_t s = 0;  // |S(N)|
    uint64_t m = 0;  // M(N)
    uint64_t p2 = 0; // P2(N)
    uint64_t pi = 0;
};

// pi(N) on `threads` threads. The work is one list of tasks, handed out
// largest first: the subtrees of phi(N, |T(N)|) below `cut` (the nodes above
// it are added here) and, for each p in S(N), its pi(N / p), solved by
// pi_rec on one thread.
struct Result {
    Parts parts;
    Stats stats;
    uint64_t tasks = 0;
    double tasks_s = 0; // the task list (phi of N, and with --p2-rec every pi(N / p))
    P2Pass pass;        // without --p2-rec
    double pass_s = 0;
    LmoStats lmo;       // phi(N, a) by LMO (--lmo)
    bool by_lmo = false;
};
Result pi_parallel(uint64_t n, uint64_t y, const Counter& C, unsigned threads, bool p2_rec, bool lmo,
                   uint64_t seg_bits, uint64_t seg_max_bits) {
    Result r;
    if (n <= C.limit) {
        r.parts.pi = C.upto(n);
        return r;
    }
    const uint64_t a = C.upto(y); // T(N) = p[0..a), the primes up to y
    const uint64_t b = C.upto(isqrt(n));
    const PrimeList& p = C.p;

    struct Task {
        uint64_t x;   // also its size: the larger, the longer it takes
        uint64_t i;   // phi: --groups' next prime index, or Legendre's b; pi(N / p): p's index
        int32_t kind; // +1 / -1: a phi subtree with that sign; 0: pi(N / p)
    };
    std::vector<Task> tasks;
    uint64_t phi_top = 0; // the nodes above the cut, mod 2^64
    auto add = [&](uint64_t v, int32_t sign) { phi_top += sign > 0 ? v : -v; };
    const uint64_t cut = threads <= 1 ? n : std::max<uint64_t>(1, n / (16 * uint64_t{threads}));
    // The same walks as Counter::g and Counter::phi, down to the cut.
    auto expand_groups = [&](auto& self, uint64_t x, uint64_t i, int32_t sign) -> void {
        if (x < cut || threads <= 1) {
            tasks.push_back({x, i, sign});
            return;
        }
        add(x, sign);
        ++r.stats.nodes_n;
        for (uint64_t j = i; j < a && p[j] <= x; ++j) self(self, x / p[j], j + 1, -sign);
    };
    auto expand_legendre = [&](auto& self, uint64_t x, uint64_t bb, int32_t sign) -> void {
        if (x < cut || threads <= 1) {
            tasks.push_back({x, bb, sign});
            return;
        }
        ++r.stats.nodes_n;
        uint64_t v;
        if (C.shortcut(x, bb, v)) {
            add(v, sign);
            return;
        }
        add(C.tiny(x, TINY), sign);
        for (uint64_t i = TINY + 1; i <= bb; ++i) {
            const uint64_t q = p[i - 1], y = x / q;
            if (y < q) {
                add(C.tail_ones(x, i, bb), -sign);
                break;
            }
            self(self, y, i - 1, -sign);
        }
    };
    if (lmo) {
        const auto t_lm = std::chrono::steady_clock::now();
        const LmTable lm = mu_lpf_table(y, C, threads);
        mem_note("tabla mu/lpf", lm.bytes());
        const double lm_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_lm).count();
        r.lmo = phi_lmo(n, a, y, C, lm, threads, seg_bits, seg_max_bits);
        r.lmo.ordinary_s += lm_s;
        r.by_lmo = true;
        phi_top = static_cast<uint64_t>(r.lmo.phi);
    } else if (C.groups) {
        expand_groups(expand_groups, n, 0, +1);
    } else {
        expand_legendre(expand_legendre, n, a, +1);
    }
    if (p2_rec)
        for (uint64_t k = a; k < b; ++k) tasks.push_back({n / p[k], k, 0});
    std::sort(tasks.begin(), tasks.end(), [](const Task& u, const Task& v) { return u.x > v.x; });
    r.tasks = tasks.size();

    const unsigned workers = static_cast<unsigned>(std::min<uint64_t>(std::max(1u, threads), std::max<size_t>(1, tasks.size())));
    std::atomic<size_t> next{0};
    struct Out {
        uint64_t phi = 0, p2 = 0;
        Stats st;
    };
    std::vector<Out> outs(workers);
    std::vector<std::exception_ptr> errors(workers);
    auto t0 = std::chrono::steady_clock::now();
    auto work = [&](unsigned w) {
        try {
            Out o; // local: the workers' slots share cache lines
            for (size_t k; (k = next.fetch_add(1, std::memory_order_relaxed)) < tasks.size();) {
                const Task& t = tasks[k];
                if (t.kind != 0) {
                    const uint64_t v = C.groups ? C.g_any(t.x, t.i, a, o.st.nodes_n) : C.phi_any(t.x, t.i, o.st.nodes_n);
                    o.phi += t.kind > 0 ? v : -v;
                } else {
                    if (t.x <= C.limit) ++o.st.trivial; else ++o.st.recursive;
                    o.p2 += pi_rec(t.x, C, o.st) - t.i;
                }
            }
            outs[w] = o;
        } catch (...) {
            errors[w] = std::current_exception();
        }
    };
    run_workers(workers, work);
    for (auto& e : errors)
        if (e) std::rethrow_exception(e);

    r.tasks_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    uint64_t phi_n = phi_top, p2 = 0;
    if (!p2_rec) {
        t0 = std::chrono::steady_clock::now();
        r.pass = p2_by_sieve(n, a, b, C, threads);
        r.pass_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        p2 = static_cast<uint64_t>(r.pass.p2);
    }
    for (const Out& o : outs) {
        phi_n += o.phi;
        p2 += o.p2;
        r.stats.nodes_n += o.st.nodes_n;
        r.stats.nodes_rec += o.st.nodes_rec;
        r.stats.recursive += o.st.recursive;
        r.stats.trivial += o.st.trivial;
        r.stats.lookups += o.st.lookups;
    }
    const uint64_t m = n - phi_n;
    r.parts = {a, b - a, m, p2, n - 1 - (m - a + p2)};
    return r;
}

// y = alpha N^(1/3) in [N^(1/3), sqrt(N)]; alpha <= 0: alpha_default(N).
// Measured on an i5-11400F, 12 threads: the best alpha is 1-1.5 at 1e11-1e12,
// 2.5 at 1e13, 4.5-5 at 1e14-1e15, 6-7 at 1e16, 8-10 at 1e17 and 9-14 at
// 1e18 (flat around it).
double alpha_default(uint64_t n) {
    return std::max(1.0, 1.5 * std::log10(static_cast<double>(n)) - 17);
}
// On 64 bits at most Y_MAX: the hard leaves' fast division (leaf_bits) takes
// 31-bit divisors. On the 128-bit path (wide) y may reach sqrt(N).
constexpr uint64_t Y_MAX = INT32_MAX;
uint64_t cut_y(u128 n, double alpha, bool wide) {
    const uint64_t c3 = icbrt(n), top = wide ? isqrt(n) : std::min(isqrt(n), Y_MAX);
    const long double y = static_cast<long double>(alpha) * static_cast<long double>(c3);
    if (y >= static_cast<long double>(top)) return top;
    return std::max(c3, static_cast<uint64_t>(y));
}

void usage(const char* prog) {
    std::fprintf(stderr,
                 "Usage: %s N [-t THREADS] [--lmo | --legendre | --groups] [--p2-rec] [--seg KIB] [--alpha A]\n"
                 "       [--int128]\n"
                 "  pi(N), by default by Gourdon's algorithm (A - B + C + D + Phi0 + Sigma, as\n"
                 "  primecount implements it), cut at y = alpha N^(1/3), N^(1/3) < y <= sqrt(N).\n"
                 "  N accepts k/m/b/g/t suffixes and 1e12 notation, up to 2^104 - 1 (~2.0e31);\n"
                 "  past 2^64 Gourdon's algorithm runs on 128-bit arithmetic. Its memory grows\n"
                 "  with y (the mu/lpf table, the primes up to y): ~5 GiB at 10^22.\n"
                 "  pi(N) goes to stdout; the breakdown and the times to stderr.\n"
                 "  --lmo, --legendre, --groups and --p2-rec take the other way, pi(N) as\n"
                 "  N - 1 - c(1, N): the composites up to N, by inclusion-exclusion over the\n"
                 "  primes up to y plus the products p*q of two primes above y, whose pi(N/p)\n"
                 "  come from one pass of eratostenes' segmented sieve over (N^(1/2), N/y];\n"
                 "  no table past N^(1/2) is kept.\n"
                 "  -t, --threads N   threads (default: all hardware threads)\n"
                 "  --lmo             phi(N, a), the numbers left by the primes up to y, by\n"
                 "                    Lagarias-Miller-Odlyzko: Legendre's tree cut at y, its\n"
                 "                    special leaves from one sieve: same result\n"
                 "  --legendre        the whole of Legendre's tree, with its shortcuts (primorial\n"
                 "                    table, pi(x) - b + 1): same result\n"
                 "  --groups          the inclusion-exclusion group by group, without Legendre's\n"
                 "                    shortcuts: same result\n"
                 "  --p2-rec          each pi(N/p) solved again by the formula instead of the\n"
                 "                    sieve pass (phi by LMO unless --legendre or --groups):\n"
                 "                    same result\n"
                 "  --seg KIB         the hard leaves' sieve segment in KiB (Gourdon's D, LMO's;\n"
                 "                    power of 2, 1..1024; default 32 growing to a quarter of\n"
                 "                    the L2, at most 128; 32 where cores share an L2)\n"
                 "  --alpha A         the cut y = A N^(1/3), A >= 1, at most sqrt(N) (and 2^31 - 1\n"
                 "                    below 2^64)\n"
                 "                    (default: by N, 1 with --legendre and --groups): same result\n"
                 "  --int128          Gourdon's algorithm on 128-bit arithmetic below 2^64 too\n"
                 "                    (to check it): same result\n"
                 "  --selftest-pi     check the streaming pi(v) (segmented, no table) against the\n"
                 "                    count index over [1, sqrt(N)]; prints OK/FAIL and exits\n"
                 "  --stream-sigma    compute Sigma from one segmented pi(v) sweep (no table) and\n"
                 "                    from the index, report whether they agree; exits\n",
                 prog);
}

// Below this, the default (Gourdon) falls back to LMO: p_(LM_B)^4, from which
// k = pi(N^(1/4)) >= LM_B, so Phi0's n have none of the leaf wheel's primes
// as a factor and mu_lpf_table need not keep them. 625 at mod 30 (k >= 3, no
// factor 2, 3 or 5), 14641 at mod 2310 (k >= 5, none up to 11).
constexpr uint64_t GOURDON_MIN = LM_PRIME * LM_PRIME * LM_PRIME * LM_PRIME;

double seconds_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// --selftest-pi: segmented_pi (no table) must match Counter::upto (the table)
// at a spread of v across [1, sqrt(N)] -- small values, scattered decades, the
// ends, and a pseudo-random sample.
bool run_selftest_pi(const Counter& C, uint64_t sq, unsigned threads) {
    std::vector<uint64_t> qs;
    for (uint64_t v = 1; v <= 64 && v <= sq; ++v) qs.push_back(v);
    for (uint64_t base = 100; base <= sq; base *= 10)
        for (uint64_t d : {uint64_t(1), uint64_t(2), uint64_t(3), uint64_t(7), uint64_t(9)}) {
            if (base * d <= sq) qs.push_back(base * d);
            if (base >= d + 1) qs.push_back(base - d);
        }
    uint64_t r = 0x9e3779b97f4a7c15ull;
    for (int i = 0; i < 4000; ++i) {
        r = r * 6364136223846793005ull + 1442695040888963407ull;
        qs.push_back(1 + r % sq);
    }
    qs.push_back(sq);
    if (sq) qs.push_back(sq - 1);
    std::sort(qs.begin(), qs.end());
    qs.erase(std::unique(qs.begin(), qs.end()), qs.end());

    const auto t0 = std::chrono::steady_clock::now();
    const std::vector<uint64_t> got = segmented_pi(sq, qs, threads);
    const double s = seconds_since(t0);
    uint64_t bad = 0;
    for (size_t j = 0; j < qs.size(); ++j) {
        const uint64_t want = C.upto(qs[j]);
        if (got[j] != want) {
            if (bad < 10)
                std::fprintf(stderr, "  MISMATCH pi(%llu): stream %llu != table %llu\n",
                             (unsigned long long)qs[j], (unsigned long long)got[j], (unsigned long long)want);
            ++bad;
        }
    }
    std::fprintf(stderr, "selftest-pi: %zu points up to %llu, %llu mismatches   %.3fs -> %s\n",
                 qs.size(), (unsigned long long)sq, (unsigned long long)bad, s, bad ? "FAIL" : "OK");
    return bad == 0;
}

// Sigma0..6 (gourdon_terms' closed forms) given a pi(v) function and the
// Sigma4..6 prime range p[i0, i1) (x_star < p <= N^(1/3)). Shared by the
// table path (pi = Counter::upto) and the streaming path (pi from a sweep),
// so --stream-sigma can check the two agree.
template <typename T, typename PiF>
u128 sigma_formula(T N, uint64_t y, const Counter& C, uint64_t x_star, size_t i0, size_t i1, PiF pi) {
    using I = __int128;
    const uint64_t x13 = icbrt(N), sqrtx = isqrt(N), ny = div64(N, y), sqrt_xy = isqrt(ny);
    const I A = pi(y), B = pi(x13), Cc = pi(sqrt_xy), D = pi(x_star), P = pi(sqrtx);
    I s = A - 1 + P * (P - 1) / 2 - A * (A - 1) / 2;                          // Sigma0
    s += (A - B) * (A - B - 1) / 2;                                             // Sigma1
    s += A * (B - Cc - Cc * (Cc - 3) / 2 + D * (D - 3) / 2);                    // Sigma2
    s += B * (B - 1) * (2 * B - 1) / 6 - B - D * (D - 1) * (2 * D - 1) / 6 + D; // Sigma3
    const PrimeList& p = C.p;
    I s4 = 0, s5 = 0, s6 = 0;
    for (size_t i = i0; i < i1; ++i) {
        const uint64_t pp = p[i];
        if (pp <= sqrt_xy) s4 += I(pi(ny / pp));
        else s5 += I(pi(static_cast<uint64_t>(N / pp / pp)));
        const I u = pi(isqrt(N / pp));
        s6 += u * u;
    }
    s += A * s4 + s5 - s6;
    return static_cast<T>(s);
}

// --stream-sigma: compute Sigma both from the count index and from one
// segmented pi(v) sweep (no table), and report whether they agree. Proves one
// Gourdon term goes table-free on the streaming primitive.
template <typename T>
void run_stream_sigma(T N, uint64_t y, const Counter& C, unsigned threads) {
    const uint64_t x13 = icbrt(N), x14 = isqrt(isqrt(N)), ny = div64(N, y), sqrtx = isqrt(N), sqrt_xy = isqrt(ny);
    const uint64_t x_star = std::clamp<uint64_t>(std::max(ny / y, x14), 1, y);
    const PrimeList& p = C.p;
    const size_t i0 = static_cast<size_t>(C.p.lower_bound(x_star + 1, C.n));
    size_t i1 = i0;
    while (i1 < C.n && p[i1] <= x13) ++i1;

    auto t0 = std::chrono::steady_clock::now();
    const u128 st = sigma_formula(N, y, C, x_star, i0, i1, [&](uint64_t v) { return C.upto(v); });
    const double ts = seconds_since(t0);

    // Sigma's query points -> one sweep up to sqrt(N) -> the same formula.
    t0 = std::chrono::steady_clock::now();
    std::vector<uint64_t> qs = {y, x13, sqrt_xy, x_star, sqrtx};
    for (size_t i = i0; i < i1; ++i) {
        const uint64_t pp = p[i];
        qs.push_back(pp <= sqrt_xy ? ny / pp : static_cast<uint64_t>(N / pp / pp));
        qs.push_back(isqrt(N / pp));
    }
    std::sort(qs.begin(), qs.end());
    qs.erase(std::unique(qs.begin(), qs.end()), qs.end());
    const std::vector<uint64_t> piv = segmented_pi(sqrtx, qs, threads);
    const u128 ss = sigma_formula(N, y, C, x_star, i0, i1, [&](uint64_t v) {
        return piv[static_cast<size_t>(std::lower_bound(qs.begin(), qs.end(), v) - qs.begin())];
    });
    const double tss = seconds_since(t0);

    std::fprintf(stderr, "stream-sigma: table %s (%.3fs), stream %s (%.3fs), %zu sweep points -> %s\n",
                 thousands(st).c_str(), ts, thousands(ss).c_str(), tss, qs.size(),
                 st == ss ? "MATCH" : "DIFFER");
}

} // namespace

int main(int argc, char** argv) {
    u128 n = 0;
    bool have_n = false, groups = false, p2_rec = false, legendre = false, lmo_only = false, int128 = false;
    bool selftest_pi = false, stream_sigma = false;
    uint64_t seg_kib = 0; // 0: from 32 KiB up to lmo_seg_max_kib()
    double alpha = 0; // 0: the default
    unsigned threads = std::max(1u, std::thread::hardware_concurrency());
    try {
        for (int i = 1; i < argc; ++i) {
            const std::string a = argv[i];
            if (a == "-h" || a == "--help") {
                usage(argv[0]);
                return 0;
            } else if (a == "-t" || a == "--threads") {
                if (i + 1 >= argc) throw std::runtime_error(a + " needs a value");
                threads = std::max(1u, parse_threads(argv[++i]));
            } else if (a == "--groups") {
                groups = true;
            } else if (a == "--legendre") {
                legendre = true;
            } else if (a == "--seg") {
                if (i + 1 >= argc) throw std::runtime_error(a + " needs a value");
                seg_kib = parse_size(argv[++i]);
                if (seg_kib == 0 || seg_kib > 1024 || (seg_kib & (seg_kib - 1)))
                    throw std::runtime_error("--seg: a power of 2 from 1 to 1024 (KiB)");
            } else if (a == "--alpha") {
                if (i + 1 >= argc) throw std::runtime_error(a + " needs a value");
                const std::string v = argv[++i];
                size_t used = 0;
                try {
                    alpha = std::stod(v, &used);
                } catch (...) {
                    used = 0;
                }
                if (used != v.size() || !(alpha >= 1 && alpha <= 1e6))
                    throw std::runtime_error("--alpha: a number from 1 to 1e6");
            } else if (a == "--p2-rec") {
                p2_rec = true;
            } else if (a == "--lmo") {
                lmo_only = true;
            } else if (a == "--int128") {
                int128 = true;
            } else if (a == "--selftest-pi") {
                selftest_pi = true;
            } else if (a == "--stream-sigma") {
                stream_sigma = true;
            } else if (!have_n) {
                n = parse_size_wide(a);
                if (n > COUNT_MAX)
                    throw std::runtime_error("N out of range: " + a + " (at most " + to_dec(COUNT_MAX) +
                                             " = 2^104 - 1; past it A + C's quotients, up to sqrt(N), pass "
                                             "2^52 and its floating-point division, see count.cpp)");
                have_n = true;
            } else {
                throw std::runtime_error("unexpected argument: " + a);
            }
        }
        if (!have_n) throw std::runtime_error("missing N");
        if (n > UINT64_MAX && (lmo_only || groups || legendre || p2_rec))
            throw std::runtime_error("past 2^64 - 1 only Gourdon's algorithm (the default) counts: no --lmo, "
                                     "--legendre, --groups or --p2-rec");
        if (int128 && (lmo_only || groups || legendre || p2_rec))
            throw std::runtime_error("--int128 is for Gourdon's algorithm (the default) only");
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Error: %s\n", e.what());
        usage(argv[0]);
        return 1;
    }

    const auto t_start = std::chrono::steady_clock::now();
    const uint64_t sq = isqrt(n);
    const bool lmo = !groups && !legendre;
    const bool gourdon = !lmo_only && !groups && !legendre && !p2_rec && n >= GOURDON_MIN;
    const bool wide = gourdon && (int128 || n > UINT64_MAX); // N's arithmetic on 128 bits
    if (alpha <= 0) alpha = gourdon ? alpha_gourdon(n) : lmo ? alpha_default(static_cast<uint64_t>(n)) : 1;
    uint64_t y = cut_y(n, alpha, wide);
    if (gourdon) y = std::min(wide ? sq : std::min(sq, Y_MAX), std::max(y, icbrt(n) + 1)); // Gourdon: N^(1/3) < y <= sqrt(N)
    mem_y = y;
    // N / y is B's sieve range and D's largest v: at most the sieve's own
    // MAX_LIMIT (just under 2^64), so y > N / MAX_LIMIT (binds only past ~7.9e28
    // with --alpha 1; the default alpha keeps N / y far below up to 2^104).
    if (gourdon && n / MAX_LIMIT >= y) y = static_cast<uint64_t>(n / MAX_LIMIT) + 1;
    if (gourdon)
        std::fprintf(stderr, "count: pi(N) by Gourdon's algorithm, N = %s%s\n", thousands(n).c_str(),
                     wide ? " (128-bit arithmetic)" : "");
    else
    std::fprintf(stderr, "count: pi(N) = N - 1 - c(1, N), N = %s\n  M %s; P2 %s\n", thousands(n).c_str(),
                 groups ? "group by group (--groups)"
                 : legendre ? "by Legendre's whole tree (--legendre)"
                            : "by LMO (Legendre's tree cut at y, special leaves sieved)",
                 p2_rec ? "by recursion (--p2-rec)" : "by one sieve pass");
    std::fprintf(stderr, "  N^(1/3) = %s, N^(1/2) = %s; y = %s (alpha %g)\n", thousands(icbrt(n)).c_str(),
                 format_thousands(sq).c_str(), format_thousands(y).c_str(), alpha);

    // The sieve of every prime up to sqrt(N). Gourdon lists them only up to
    // max(y, N^(3/8)), the largest prime it reads by index (A's q <= sqrt(N /
    // p), p > N^(1/4)), and keeps the count index only that far (at least
    // PI_INDEX_MIN_SET): A + C and B read the rest from windows (PiWindow),
    // pi(sqrt(N)) from one sweep of them. The other modes, and the self-tests,
    // keep it up to sqrt(N).
    auto t0 = std::chrono::steady_clock::now();
    const uint64_t list_to = gourdon ? std::min(sq, std::max(y, isqrt(n / std::max<uint64_t>(1, isqrt(sq))))) : sq;
    const uint64_t index_to = gourdon && !selftest_pi && !stream_sigma ? std::min(sq, std::max<uint64_t>(list_to, PI_INDEX_MIN_SET)) : sq;
    Counter C;
    C.limit = index_to;
    C.top = sq;
    C.groups = groups;
    {
        C.presieve = std::make_shared<const Presieve>(build_presieve(PRESIEVE_GROUPS));
        const Presieve& presieve = *C.presieve;
        if (index_to < sq) C.sp = base_crossing_primes(sq, presieve);
        BasePrimes base = sieve_base_primes(index_to, presieve, threads, (wheel_count_upto(index_to) + 63) / 64 + 1);
        C.p.reserve(gourdon ? 0 : base.count + 1);
        for (uint64_t q : WHEEL_PRIMES)
            if (q <= sq) C.p.push_back(q);
        base.for_each(0, list_to + 1, [&](uint64_t q) { C.p.push_back(q); });
        C.n = C.p.size();
        // The bitmap moved in, the sentinel in the room the sieve left for it;
        // each block's counts in parallel, then the blocks' prefix sums.
        const uint64_t W = base.bits.size() + 1, nb = (W + PI_BLOCK - 1) / PI_BLOCK;
        C.bits = std::move(base.bits);
        C.bits.push_back(0);
        C.rel.resize(W);
        C.blk.assign(nb + 1, 0);
        std::atomic<uint64_t> nx{0};
        Progress pg("count index", nx, nb);
        run_workers(std::max(1u, threads), [&](unsigned) {
            for (uint64_t b; (b = nx.fetch_add(1, std::memory_order_relaxed)) < nb;) {
                uint64_t c = 0;
                for (uint64_t i = b * PI_BLOCK; i < std::min(W, (b + 1) * PI_BLOCK); ++i) {
                    C.rel[i] = static_cast<uint16_t>(c);
                    c += static_cast<uint64_t>(__builtin_popcountll(C.bits[i]));
                }
                C.blk[b + 1] = c;
            }
        });
        for (uint64_t b = 0; b < nb; ++b) C.blk[b + 1] += C.blk[b];
        C.blk.pop_back();
    }
    mem_note("indice de recuento", C.bits.capacity() * 8 + C.rel.capacity() * 2 + C.blk.capacity() * 8);
    mem_note("lista de primos", C.p.bytes());
    mem_note("primos de tachado", C.sp.capacity() * 8);
    C.pi_top = index_to < sq ? pi_points(C, {sq}, threads)[0] : C.upto(sq);
    std::fprintf(stderr, "  sieve up to %s (eratostenes base sieve): %s primes, listed up to %s, indexed up to %s   %.3fs\n",
                 thousands(sq).c_str(), thousands(C.pi_top).c_str(), thousands(list_to).c_str(), thousands(index_to).c_str(),
                 seconds_since(t0));

    if (selftest_pi) return run_selftest_pi(C, sq, threads) ? 0 : 1;
    if (stream_sigma) {
        if (!gourdon) {
            std::fprintf(stderr, "--stream-sigma needs Gourdon's algorithm (the default)\n");
            return 1;
        }
        if (wide) run_stream_sigma<u128>(n, y, C, threads);
        else run_stream_sigma<uint64_t>(static_cast<uint64_t>(n), y, C, threads);
        return 0;
    }

    const uint64_t seg_lo = seg_kib ? seg_kib : 32, seg_hi = seg_kib ? seg_kib : lmo_seg_max_kib();
    if (gourdon) {
        const GourdonRun G = wide ? pi_gourdon<u128>(n, y, C, threads, seg_lo * 8192, seg_hi * 8192)
                                  : pi_gourdon<uint64_t>(static_cast<uint64_t>(n), y, C, threads, seg_lo * 8192, seg_hi * 8192);
        const LmoStats& L = G.lmo;
        auto th = [](u128 v) { return thousands(v); };
        auto sg = [&](u128 v) { return thousands_signed(v, G.wide); };
        std::fprintf(stderr, "  Gourdon: pi(N) = A - B + C + D + Phi0 + Sigma, k = %s, x* = %s\n"
                             "    mu/lpf table up to y   %.3fs\n"
                             "    Sigma = %s   %.3fs\n"
                             "    Phi0  = %s   %.3fs\n"
                             "    A + C = %s: %s + %s primes, %s reads in %s segments, %s leaves p q r   %.3fs\n"
                             "    B     = %s: one sieve pass over (%s, %s]   %.3fs\n"
                             "    D     = %s: %s hard leaves on %s levels (primes up to %s), sieve over [1, %s):\n"
                             "            %s segments of %s KiB in %s chunks; hyperbola on %s levels: %s primes, %s events   %.3fs\n",
                     th(G.g.k).c_str(), th(G.g.x_star).c_str(), G.lm_s, sg(G.g.sigma).c_str(), G.g.sigma_s,
                     sg(G.g.phi0).c_str(), G.g.phi0_s, sg(G.ac).c_str(), th(G.ac_st.c_primes).c_str(),
                     th(G.ac_st.a_primes).c_str(), th(G.ac_st.leaves).c_str(), th(G.ac_st.segments).c_str(),
                     th(G.ac_st.c1_leaves).c_str(), G.ac_s,
                     sg(G.b).c_str(), th(sq).c_str(), th(G.pass.top).c_str(), G.b_s,
                     sg(G.d).c_str(), th(L.hard).c_str(), th(L.levels).c_str(),
                     th(L.top_prime).c_str(), th(L.top).c_str(), th(L.segments).c_str(), seg_range(L).c_str(),
                     th(L.chunks).c_str(), th(L.hyp_levels).c_str(), th(L.hyp_primes).c_str(),
                     th(L.hyp_events).c_str(), G.d_s);
        std::fprintf(stderr, "Done. pi(%s) = %s\n" "  total: %.3fs (%u threads)\n", th(n).c_str(), th(G.pi).c_str(),
                     seconds_since(t_start), threads);
        std::printf("%s\n", to_dec(G.pi).c_str());
        return 0;
    }
    const uint64_t n64 = static_cast<uint64_t>(n); // below 2^64 here
    const Result r = pi_parallel(n64, y, C, threads, p2_rec, lmo, seg_lo * 8192, seg_hi * 8192);
    const Parts& q = r.parts;
    if (n64 > sq) {
        std::fprintf(stderr, "  TN: %s primes <= y;  SN: %s primes in (y, N^(1/2)]\n",
                     format_thousands(q.t).c_str(), format_thousands(q.s).c_str());
        std::fprintf(stderr, "  M  = multiples of TN in [1, N]:  %s\n", format_thousands(q.m).c_str());
        std::fprintf(stderr, "  P2 = sum over SN of pi(N/p) - pi(p-1):  %s\n", format_thousands(q.p2).c_str());
        if (p2_rec) {
            std::fprintf(stderr, "       pi(N/p): %s solved again by the formula, %s read from the count index\n",
                         format_thousands(r.stats.recursive).c_str(), format_thousands(r.stats.trivial).c_str());
            std::fprintf(stderr, "       inside those: %s more values read from it\n",
                         format_thousands(r.stats.lookups - r.stats.trivial).c_str());
        } else if (r.pass.top > sq) {
            std::fprintf(stderr, "       pi(N/p): one sieve pass over (%s, %s], %s base primes, %s chunks of %s KiB segments   %.3fs\n",
                         format_thousands(sq).c_str(), format_thousands(r.pass.top).c_str(),
                         format_thousands(r.pass.base_primes).c_str(), format_thousands(r.pass.chunks).c_str(),
                         format_thousands(r.pass.segment_bytes / 1024).c_str(), r.pass_s);
        }
        std::fprintf(stderr, "  c(1, N) = M - |TN| + P2 = %s\n", format_thousands(q.m - q.t + q.p2).c_str());
        if (r.by_lmo) {
            const LmoStats& L = r.lmo;
            std::fprintf(stderr, "  phi(N, |TN|) = N - M by LMO, cut at y = %s:\n", format_thousands(L.y).c_str());
            std::fprintf(stderr, "    ordinary leaves: %s   %.3fs\n", format_thousands(L.ordinary).c_str(), L.ordinary_s);
            std::fprintf(stderr, "    easy special leaves (pi(v) - b + 1): %s   %.3fs\n", format_thousands(L.easy).c_str(),
                         L.easy_s);
            std::fprintf(stderr, "    hard special leaves: %s on %s levels (primes up to %s), sieve over [1, %s):\n"
                                 "      %s segments of %s KiB in %s chunks   %.3fs\n",
                         format_thousands(L.hard).c_str(), format_thousands(L.levels).c_str(),
                         format_thousands(L.top_prime).c_str(), format_thousands(L.top).c_str(),
                         format_thousands(L.segments).c_str(), seg_range(L).c_str(),
                         format_thousands(L.chunks).c_str(), L.hard_s);
        }
        if (p2_rec)
            std::fprintf(stderr, "  %s: %s for N, %s for its pi(N/p)   %.3fs (%s tasks)\n",
                         groups ? "inclusion-exclusion terms" : "phi nodes", format_thousands(r.stats.nodes_n).c_str(),
                         format_thousands(r.stats.nodes_rec).c_str(), r.tasks_s, format_thousands(r.tasks).c_str());
        else if (!r.by_lmo)
            std::fprintf(stderr, "  %s: %s for N   %.3fs (%s tasks)\n",
                         groups ? "inclusion-exclusion terms" : "phi nodes", format_thousands(r.stats.nodes_n).c_str(),
                         r.tasks_s, format_thousands(r.tasks).c_str());
    }
    std::fprintf(stderr, "Done. pi(%s) = %s\n  total: %.3fs (%u threads)\n", format_thousands(n64).c_str(),
                 format_thousands(q.pi).c_str(), seconds_since(t_start), threads);
    std::printf("%llu\n", static_cast<unsigned long long>(q.pi));
    return 0;
}
