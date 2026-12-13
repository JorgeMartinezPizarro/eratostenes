#pragma once
// The base primes up to sqrt(N), kept as a bitmap on the wheel (BasePrimes),
// sieved straight into that bitmap with the main sieve's own pieces: the
// pre-sieve pattern and the small tier's whole-turn kernel.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include "erat_small.hpp"
#include "presieve.hpp"
#include "wheel.hpp"

// Exact integer square root (avoids double-rounding errors from sqrt() for
// large numbers). Compared by division: (s+1)*(s+1) wraps to 0 at s+1 = 2^32,
// i.e. for any n from (2^32-1)^2 up.
inline uint64_t isqrt(uint64_t n) {
    if (n == 0) return 0;
    uint64_t s = static_cast<uint64_t>(std::sqrt(static_cast<long double>(n)));
    while (s > 0 && s > n / s) --s;
    while (s + 1 <= n / (s + 1)) ++s;
    return s;
}

// The sparse tier's primes (tuning.hpp's classify): the run [k_begin, k_end) of
// a BasePrimes bitmap, which SegmentSieve's activation walks in increasing
// order.
struct SparsePrimes {
    const uint64_t* words = nullptr;
    uint64_t k_begin = 0;
    uint64_t k_end = 0;
    uint64_t count = 0; // primes in the run
    bool empty() const { return count == 0; }
    uint64_t size() const { return count; }
};

// Every prime <= limit (= isqrt(N)), as a bitmap on the wheel: bit k is set
// when wheel_number(k) is a prime, for every k with wheel_number(k) <= limit.
// WHEEL_SIZE bits per WHEEL_MOD numbers: 33 MB for limit 1e9 (N = 1e18),
// against 406 MB as a list of uint64_t. The wheel's own primes
// (WHEEL_PRIMES) aren't in the bitmap; `count` includes them.
struct BasePrimes {
    static constexpr uint64_t RANK_WORDS = 64; // words per rank block

    uint64_t limit = 0;
    uint64_t k_end = 0;         // wheel_count_upto(limit)
    uint64_t count = 0;         // every prime <= limit, the wheel's own included
    std::vector<uint64_t> bits; // (k_end + 63) / 64 words
    std::vector<uint64_t> rank; // bitmap primes before each block of RANK_WORDS words

    // Bitmap primes (the wheel's own excluded) with wheel index < k.
    uint64_t rank_k(uint64_t k) const {
        k = std::min(k, k_end);
        const uint64_t w = k >> 6, b = w / RANK_WORDS;
        uint64_t r = rank[b];
        for (uint64_t i = b * RANK_WORDS; i < w; ++i) r += static_cast<uint64_t>(__builtin_popcountll(bits[i]));
        if (k & 63) r += static_cast<uint64_t>(__builtin_popcountll(bits[w] & ((uint64_t{1} << (k & 63)) - 1)));
        return r;
    }

    // Every prime <= x, the wheel's own included.
    uint64_t count_upto(uint64_t x) const {
        uint64_t c = 0;
        for (uint64_t p : WHEEL_PRIMES) c += (p <= x && p <= limit);
        if (x < FIRST_WHEEL_PRIME) return c;
        return c + rank_k(wheel_count_upto(std::min(x, limit)));
    }

    // f(p) for every bitmap prime p in [lo, hi), in increasing order.
    template <typename F>
    void for_each(uint64_t lo, uint64_t hi, F&& f) const {
        if (hi == 0) return;
        const uint64_t k0 = lo ? wheel_count_upto(lo - 1) : 0;
        const uint64_t k1 = wheel_count_upto(std::min(hi - 1, limit));
        for (uint64_t k = k0; k < k1;) {
            const uint64_t wi = k >> 6;
            uint64_t w = bits[wi] & (~uint64_t{0} << (k & 63));
            const uint64_t word_end = std::min((wi + 1) << 6, k1);
            while (w) {
                const uint64_t kk = (wi << 6) + static_cast<uint64_t>(__builtin_ctzll(w));
                if (kk >= word_end) break;
                f(wheel_number(kk));
                w &= w - 1;
            }
            k = word_end;
        }
    }

    // The primes >= lo, for the sparse tier.
    SparsePrimes from(uint64_t lo) const {
        SparsePrimes s;
        s.words = bits.data();
        s.k_begin = std::min(lo ? wheel_count_upto(lo - 1) : 0, k_end);
        s.k_end = k_end;
        s.count = rank_k(k_end) - rank_k(s.k_begin);
        return s;
    }
};

// sieve_base_primes's window: by default 64 KiB of bitmap (~2M numbers),
// crossed off in halves of 32 KiB, an L1d-sized slice like the small tier's
// sub-block. The window must hold the largest crossing-off prime's turn (p
// bytes), up to isqrt(limit): for limit <= 2^32 that is <= 65,536 and the
// window stays 64 KiB (the main sieve's case, unchanged); past 2^32 (count's
// N > 2^64) it grows to the next power of two >= isqrt(limit).
constexpr uint64_t BASE_WINDOW_MIN = 64 * 1024;
inline uint64_t base_window_bytes(uint64_t limit) {
    uint64_t w = BASE_WINDOW_MIN;
    const uint64_t root = isqrt(limit); // the largest possible crossing prime
    while (w < root) w <<= 1;
    return w;
}

// The crossing-off primes for numbers up to limit: past the pre-sieve's
// largest, up to isqrt(limit), from a plain odd sieve of [3, isqrt(limit)].
inline std::vector<uint64_t> base_crossing_primes(uint64_t limit, const Presieve& presieve) {
    const uint64_t presieve_max = presieve.self_k.empty() ? 0 : wheel_number(presieve.max_self_k);
    const uint64_t root = isqrt(limit);
    std::vector<uint64_t> sp;
    std::vector<uint8_t> comp(root / 2 + 1, 0); // comp[i]: the odd number 2i+1
    for (uint64_t p = 3; p <= root; p += 2) {
        if (comp[p / 2]) continue;
        if (p > presieve_max && p >= FIRST_WHEEL_PRIME) sp.push_back(p);
        for (uint64_t m = p * p; m <= root; m += 2 * p) comp[m / 2] = 1;
    }
    return sp;
}

// The base primes up to limit, sieved into the wheel bitmap itself, one window
// at a time: the pre-sieve fill marks the multiples of 7..163 (and leaves
// those primes themselves alone, see Presieve::self_k), then every prime from
// 167 to isqrt(limit) is crossed off by whole mod-30 turns
// (erat::cross_turns_class), the primes up to half a window a half-window at a
// time and the rest over the whole window, and each word goes into the bitmap
// inverted (set bit = prime). A turn's last hits land in the next half or in a
// spill area after the window, which the next window ORs in after its fill.
// The windows are split into contiguous parts, handed out to `threads` workers
// and sieved in parallel; a part's last spill is dropped, since the next part
// starts every prime from its own first hit. A part spans at most PART_CAP
// bytes so a prime's position within it (DenseState's 32-bit pos, relative to
// the part start) never overflows -- the bitmap passes 2 GiB once sqrt(N)
// passes ~6e10 (N ~ 4e21). See
// docs/RESEARCH.md#the-base-prime-sieve-by-whole-mod-30-turns-in-64-kib-windows-kept-2026-12-02.
// The wheel indices [k_begin, k_stop) sieved into out, (k_stop - k_begin + 63)
// / 64 words, set bit = prime (not the number 1), the bits past k_stop clear;
// k_begin a multiple of 64, sp = base_crossing_primes of the range's last
// number or of any larger limit (the primes past its root are skipped).
// sieve_base_primes's bitmap is the range from 0; count's windows of its index
// past list_to are later ones.
inline void sieve_bitmap_range(uint64_t k_begin, uint64_t k_stop, const Presieve& presieve,
                               const std::vector<uint64_t>& sp, unsigned threads, uint64_t* out) {
    const uint64_t nwords = (k_stop - k_begin + 63) / 64;
    const uint64_t limit = wheel_number(k_stop - 1);
    if (limit < FIRST_WHEEL_PRIME) {
        std::memset(out, 0, nwords * 8);
        return;
    }
    {
        const uint64_t W = base_window_bytes(limit);        // window bytes
        const uint64_t HALF = W / 2;
        const uint64_t WK = W * 8;                          // window wheel indices (bits)
        const uint64_t total_k = nwords * 64;
        const uint64_t windows = (total_k + WK - 1) / WK;
        // Each part at most PART_CAP bytes (DenseState's pos is 32-bit, relative
        // to the part), and at least `threads` parts for parallelism when the
        // bitmap allows it.
        constexpr uint64_t PART_CAP = uint64_t{1} << 30; // 1 GiB, safely < 2^31
        const uint64_t cap_win = std::max<uint64_t>(1, PART_CAP / W);
        const uint64_t want = std::max<uint64_t>(1, (windows + std::max(1u, threads) - 1) / std::max(1u, threads));
        const uint64_t win_per_part = std::min(want, cap_win);
        const uint64_t parts = (windows + win_per_part - 1) / win_per_part;
        auto run = [&](uint64_t t) {
            const uint64_t k_lo = k_begin + t * win_per_part * WK;
            const uint64_t k_hi = k_begin + std::min(total_k, (t + 1) * win_per_part * WK);
            // Each prime's first hit at or past the part's start (and its
            // square). A turn wholly inside the part starts at its base: the
            // hits before the first one are multiples p*m with m < p, composite
            // all the same. A turn that began before the part is finished in
            // the first window (pend), then aligned.
            std::vector<erat::DenseState> lo[8], hi[8], pend;
            const uint64_t low_n = wheel_number(k_lo), high_n = wheel_number(k_hi - 1);
            for (uint64_t p : sp) {
                // A square past the part: nothing to cross here, and its first
                // hit's pos would pass 2^31 from the part start once the bitmap
                // does (sqrt(N) past ~6.4e10), read back as a negative pend.
                if (p * p > high_n) break; // sp ascending
                const erat::DenseState d = erat::small_state(p, std::max(p * p, low_n), k_lo);
                const uint64_t qp = d.qw >> 6, pr = (d.qw >> 3) & 7;
                const int64_t base = static_cast<int32_t>(d.pos);
                if (base < 0) { pend.push_back(d); continue; }
                (p <= HALF ? lo : hi)[pr].push_back(
                    {static_cast<uint32_t>((qp << 6) | (pr << 3)), static_cast<uint32_t>(base)});
            }
            std::vector<uint64_t> win(2 * W / 8, 0); // the window, then its spill area
            uint8_t* const s = reinterpret_cast<uint8_t*>(win.data());
            for (uint64_t k = k_lo; k < k_hi; k += WK) {
                const uint64_t count = std::min(WK, k_hi - k); // a multiple of 64
                const uint64_t bytes = count / 8;
                presieve.fill(win.data(), k, count);
                if (k != k_lo)
                    for (uint64_t w = 0; w < bytes / 8; ++w) win[w] |= win[W / 8 + w]; // the previous window's spill
                std::memset(s + W, 0, W);
                if (k == k_lo) {
                    for (const erat::DenseState& d : pend) {
                        const uint64_t qp = d.qw >> 6, pr = (d.qw >> 3) & 7, j = d.qw & 7;
                        uint64_t base = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(d.pos)));
                        for (uint64_t h = j; h < 8; ++h)
                            s[base + erat::small_offset(qp, pr, h)] |=
                                static_cast<uint8_t>(1u << WHEEL_POS[WHEEL_R[pr] * WHEEL_R[h] % WHEEL_MOD]);
                        base += 30 * qp + WHEEL_R[pr];
                        (30 * qp + WHEEL_R[pr] <= HALF ? lo : hi)[pr].push_back(
                            {static_cast<uint32_t>((qp << 6) | (pr << 3)), static_cast<uint32_t>(base)});
                    }
                }
                for (uint64_t h = 0; h < bytes; h += HALF) {
                    const uint64_t e = std::min(h + HALF, bytes);
                    const uint64_t rb = e == bytes ? bytes : 0;
                    erat::cross_turns_class<0>(s, e, lo[0].data(), lo[0].data() + lo[0].size(), rb);
                    erat::cross_turns_class<1>(s, e, lo[1].data(), lo[1].data() + lo[1].size(), rb);
                    erat::cross_turns_class<2>(s, e, lo[2].data(), lo[2].data() + lo[2].size(), rb);
                    erat::cross_turns_class<3>(s, e, lo[3].data(), lo[3].data() + lo[3].size(), rb);
                    erat::cross_turns_class<4>(s, e, lo[4].data(), lo[4].data() + lo[4].size(), rb);
                    erat::cross_turns_class<5>(s, e, lo[5].data(), lo[5].data() + lo[5].size(), rb);
                    erat::cross_turns_class<6>(s, e, lo[6].data(), lo[6].data() + lo[6].size(), rb);
                    erat::cross_turns_class<7>(s, e, lo[7].data(), lo[7].data() + lo[7].size(), rb);
                }
                erat::cross_turns_class<0>(s, bytes, hi[0].data(), hi[0].data() + hi[0].size(), bytes);
                erat::cross_turns_class<1>(s, bytes, hi[1].data(), hi[1].data() + hi[1].size(), bytes);
                erat::cross_turns_class<2>(s, bytes, hi[2].data(), hi[2].data() + hi[2].size(), bytes);
                erat::cross_turns_class<3>(s, bytes, hi[3].data(), hi[3].data() + hi[3].size(), bytes);
                erat::cross_turns_class<4>(s, bytes, hi[4].data(), hi[4].data() + hi[4].size(), bytes);
                erat::cross_turns_class<5>(s, bytes, hi[5].data(), hi[5].data() + hi[5].size(), bytes);
                erat::cross_turns_class<6>(s, bytes, hi[6].data(), hi[6].data() + hi[6].size(), bytes);
                erat::cross_turns_class<7>(s, bytes, hi[7].data(), hi[7].data() + hi[7].size(), bytes);
                if (k == 0) win[0] |= 1; // the number 1
                uint64_t* const o = out + (k - k_begin) / 64;
                for (uint64_t w = 0; w < count / 64; ++w) o[w] = ~win[w];
                if (k + count == k_begin + total_k && (k_stop & 63)) // past limit in the last word
                    o[count / 64 - 1] &= (uint64_t{1} << (k_stop & 63)) - 1;
            }
        };
        const uint64_t workers = std::min<uint64_t>(std::max(1u, threads), parts);
        if (workers == 1) {
            for (uint64_t t = 0; t < parts; ++t) run(t);
        } else {
            // parts may exceed workers when the window-size cap forces more
            // parts than threads: hand them out from a shared counter.
            std::atomic<uint64_t> next{0};
            std::vector<std::thread> pool;
            for (uint64_t w = 0; w < workers; ++w)
                pool.emplace_back([&]() {
                    for (uint64_t t = next.fetch_add(1); t < parts; t = next.fetch_add(1)) run(t);
                });
            for (auto& th : pool) th.join();
        }
    }
}

// capacity: words to reserve for the bitmap, so a caller may reshape it in
// place (count's index) without a copy.
inline BasePrimes sieve_base_primes(uint64_t limit, const Presieve& presieve, unsigned threads = 1,
                                    uint64_t capacity = 0) {
    BasePrimes b;
    b.limit = limit;
    b.k_end = wheel_count_upto(limit);
    b.bits.reserve(std::max(capacity, (b.k_end + 63) / 64));
    b.bits.assign((b.k_end + 63) / 64, 0);
    for (uint64_t p : WHEEL_PRIMES) b.count += p <= limit;
    if (limit >= FIRST_WHEEL_PRIME)
        sieve_bitmap_range(0, b.k_end, presieve, base_crossing_primes(limit, presieve), threads, b.bits.data());

    b.rank.assign(b.bits.size() / BasePrimes::RANK_WORDS + 1, 0);
    uint64_t r = 0;
    for (size_t i = 0; i < b.bits.size(); ++i) {
        if (i % BasePrimes::RANK_WORDS == 0) b.rank[i / BasePrimes::RANK_WORDS] = r;
        r += static_cast<uint64_t>(__builtin_popcountll(b.bits[i]));
    }
    if (b.bits.size() % BasePrimes::RANK_WORDS == 0) b.rank[b.bits.size() / BasePrimes::RANK_WORDS] = r;
    b.count += r; // the bitmap's primes, after the wheel's own
    return b;
}
