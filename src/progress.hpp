#pragma once

// The progress line of one pass: a thread that prints, every tick, the share
// of the work claimed, the time gone and an estimate of the time left. A pass
// with hours of CPU in it is otherwise silent until it ends, which at 1e24 is
// hours of not knowing whether it is a tenth of the way or nine tenths.
//
// It reads the pass's OWN atomic counter, the one its workers already bump to
// claim their next piece, so a pass needs no change beyond building one of
// these next to that counter. The counter runs ahead of the work finished, by
// at most one piece per thread, which at thousands of pieces does not show.
//
// Quiet where it would only be noise: nothing is printed before QUIET_FOR has
// passed, so the short passes of a small N stay silent, and nothing at all
// when ERA_PROGRESS=0.
//
// On a terminal the line is rewritten in place every 500 ms. Redirected to a
// log it would then be one endless line, so there it prints one line every 30
// s instead: a run of hours leaves a readable trail of a few hundred lines.

#include <atomic>
#include <functional>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>

#include "colors.hpp"
#include "platform.hpp"

namespace progress_detail {

// "45s", "12m34s", "3h07m": two units at most, the large one first.
inline std::string hms(double s) {
    if (s < 0 || s > 1e9) return "?";
    const uint64_t t = static_cast<uint64_t>(s + 0.5);
    char b[32];
    if (t < 60)
        std::snprintf(b, sizeof b, "%llus", static_cast<unsigned long long>(t));
    else if (t < 3600)
        std::snprintf(b, sizeof b, "%llum%02llus", static_cast<unsigned long long>(t / 60),
                      static_cast<unsigned long long>(t % 60));
    else
        std::snprintf(b, sizeof b, "%lluh%02llum", static_cast<unsigned long long>(t / 3600),
                      static_cast<unsigned long long>(t % 3600 / 60));
    return b;
}

// A pass that has no Colors at hand (count's terms) gets this one.
inline const Colors& colors() {
    static const Colors c(stderr_supports_color());
    return c;
}

inline bool wanted() {
    const char* const e = std::getenv("ERA_PROGRESS");
    return !(e && e[0] == '0');
}

} // namespace progress_detail

class Progress {
public:
    // Watches `done` as it climbs to `total`. `label` names the pass. With
    // total 0 only the time gone is printed. `clear_at_end` wipes the line
    // instead of leaving a last one, for a pass that reports itself anyway.
    // A template, because the passes count in atomic<uint64_t> and in
    // atomic<size_t>, which need not be the same type.
    template <class U>
    Progress(const Colors& colors, const char* label, const std::atomic<U>& done, uint64_t total,
             bool clear_at_end = true)
        : C_(colors), label_(label), src_(&done), total_(total), clear_(clear_at_end),
          on_(progress_detail::wanted()), t0_(Clock::now()) {
        read_ = [](const void* p) {
            return static_cast<uint64_t>(static_cast<const std::atomic<U>*>(p)->load(std::memory_order_relaxed));
        };
        if (on_) th_ = std::thread([this] { run(); });
    }
    // The same, for a pass with no counter of its own: it bumps this->k.
    Progress(const Colors& colors, const char* label, uint64_t total, bool clear_at_end = false)
        : C_(colors), label_(label), src_(nullptr), total_(total), clear_(clear_at_end),
          on_(progress_detail::wanted()), t0_(Clock::now()) {
        if (on_) th_ = std::thread([this] { run(); });
    }
    // Wakes the thread at once, so the pass's own reported time does not wait
    // for a tick, and joins it, also while a worker's exception unwinds past.
    ~Progress() {
        if (!on_) return;
        {
            std::lock_guard<std::mutex> lk(mu_);
            done_ = true;
        }
        cv_.notify_all();
        th_.join();
    }
    Progress(const Progress&) = delete;
    Progress& operator=(const Progress&) = delete;

    double seconds() const { return std::chrono::duration<double>(Clock::now() - t0_).count(); }

    // The same two, for a pass with no Colors of its own.
    template <class U>
    Progress(const char* label, const std::atomic<U>& done, uint64_t total, bool clear_at_end = true)
        : Progress(progress_detail::colors(), label, done, total, clear_at_end) {}
    Progress(const char* label, uint64_t total, bool clear_at_end = false)
        : Progress(progress_detail::colors(), label, total, clear_at_end) {}

    // A pass whose tasks come in two kinds, the slower ones first (A + C
    // hands out its C1 leaves before its segments), told apart at `k`:
    // each kind is then reported against its own total. Call it before the
    // pass starts, and never after.
    void split_at(uint64_t k_split, const char* second_label) {
        std::lock_guard<std::mutex> lk(mu_);
        split_ = k_split;
        label2_ = second_label;
    }

    // The tasks of a pass need not cost the same, and then counting them
    // says little: A + C's first segments each do thousands of times the
    // work of its last, so at 1e22 its estimate peaked at 56 h for a pass
    // of 345 s. `prefix(d)` is the work in the pass's first d tasks, in
    // any unit, and the percentage and the estimate then go by it. It is
    // called from the printing thread a few times a second, while the pass
    // runs, so it must be cheap and must not touch the pass's own state.
    // Call it before the pass starts; whatever it reads must outlive this.
    void weigh(std::function<double(uint64_t)> prefix) {
        std::lock_guard<std::mutex> lk(mu_);
        w_ = std::move(prefix);
    }

    std::atomic<uint64_t> k{0}; // the second constructor's counter

private:
    using Clock = std::chrono::steady_clock;

    uint64_t claimed() const {
        return src_ ? read_(src_) : k.load(std::memory_order_relaxed);
    }

    void run() {
        using namespace std::chrono_literals;
        const bool tty = platform::is_terminal(stderr);
        // Woken often, but printing only every `every` seconds: a terminal
        // takes a rewritten line twice a second, a log one every half minute.
        // The first line comes as soon as QUIET_FOR has passed either way, so
        // a pass of a few seconds says something instead of nothing.
        constexpr double QUIET_FOR = 2.0;
        const double every = tty ? 0.5 : 30.0;
        double rate = 0, last_s = 0, last_print = 0;
        double last_k = 0;
        bool printed = false, was_second = false;
        std::unique_lock<std::mutex> lk(mu_);
        while (!cv_.wait_for(lk, std::chrono::milliseconds(250), [this] { return done_; })) {
            const double s = seconds();
            if (s < QUIET_FOR) continue;
            if (printed && s - last_print < every) continue;
            last_print = s;
            const uint64_t d = claimed();
            // Each kind against its own total, with the rate started over
            // at the boundary: otherwise the first kind's long tasks read
            // as 0.0% of a count that is almost all of the second kind's,
            // and their rate, extrapolated to it, gave an ETA 300 times
            // too long at 1e25 (docs/RESEARCH.md).
            const bool second = split_ && d >= split_;
            const char* const lbl = second ? label2_ : label_;
            const uint64_t lo = second ? split_ : 0;
            const uint64_t hi = second ? total_ : split_ ? split_ : total_;
            // By the caller's weight where it gave one, else by task count.
            const double dd = w_ ? w_(std::min(d, total_)) - w_(lo) : static_cast<double>(d - lo);
            const double tt = w_ ? w_(hi) - w_(lo) : static_cast<double>(hi - lo);
            if (second != was_second) {
                was_second = second;
                rate = 0;
                last_k = dd;
                last_s = s;
                printed = false; // the second kind's first line estimates nothing either
            }
            // The rate, smoothed: a pass whose pieces grow (D's chunks do)
            // would be badly served by the average since the start.
            // The first line does not estimate: its interval starts at 0 and
            // takes in the pass's own setup, so its rate is not the pass's.
            // The rate's window is not the printing interval. On a terminal
            // that interval is half a second, and a pass whose tasks take
            // longer than that would mostly sample windows where nothing
            // finished at all: each of those decays the rate by 0.7, so the
            // estimate climbs by 1.43 every half second until a task lands and
            // it collapses again. At 1e25 A + C swung between 1200 h and
            // 25000 h that way, and printed "?" whenever the rate reached 0.
            // So the window grows until it holds a couple of seconds and a
            // visible piece of the pass. RATE_STALE still reports a pass that
            // has genuinely stopped, after a minute instead of at once.
            constexpr double RATE_SPAN = 2.0, RATE_STALE = 60.0, RATE_PART = 0.002;
            const double span = s - last_s;
            if (printed && span >= RATE_SPAN &&
                (dd - last_k >= RATE_PART * tt || dd >= tt || span >= RATE_STALE)) {
                const double inst = (dd - last_k) / span;
                rate = rate > 0 ? 0.7 * rate + 0.3 * inst : inst;
                last_k = dd;
                last_s = s;
            }
            std::string left = "?";
            if (tt > 0 && rate > 0 && dd < tt)
                left = progress_detail::hms((tt - dd) / rate);
            else if (tt > 0 && dd >= tt)
                left = "0s";
            if (tt > 0)
                std::fprintf(stderr, "%s  %s%s:%s %s%5.1f%%%s  %s, ~%s left%s", tty ? "\r" : "", C_.label, lbl,
                             C_.reset, C_.time, 100.0 * dd / tt, C_.reset,
                             progress_detail::hms(s).c_str(), left.c_str(), tty ? "   " : "");
            else
                std::fprintf(stderr, "%s  %s%s:%s %s%s%s%s", tty ? "\r" : "", C_.label, lbl, C_.reset, C_.time,
                             progress_detail::hms(s).c_str(), C_.reset, tty ? "   " : "");
            if (!tty) std::fputc('\n', stderr);
            std::fflush(stderr);
            printed = true;
        }
        if (!printed && clear_) return; // it never spoke, so it leaves nothing behind
        if (clear_) {
            if (tty) std::fprintf(stderr, "\r%78s\r", "");
        } else if (tty) {
            std::fprintf(stderr, "\r  %s%s:%s %s100.0%%  %s%s   \n", C_.label, label_, C_.reset, C_.time,
                         progress_detail::hms(seconds()).c_str(), C_.reset);
        } else {
            std::fprintf(stderr, "  %s%s:%s %s100.0%%  %s%s\n", C_.label, label_, C_.reset, C_.time,
                         progress_detail::hms(seconds()).c_str(), C_.reset);
        }
        std::fflush(stderr);
    }

    const Colors& C_;
    const char* label_;
    uint64_t split_ = 0;           // tasks of the first kind, 0: one kind only
    const char* label2_ = nullptr; // what to call the second kind
    std::function<double(uint64_t)> w_; // work in the first d tasks, empty: count them
    const void* src_;                             // the pass's own counter, if any
    uint64_t (*read_)(const void*) = nullptr;     // how to read it
    uint64_t total_;
    bool clear_;
    bool on_;
    Clock::time_point t0_;
    std::mutex mu_;
    std::condition_variable cv_;
    bool done_ = false;
    std::thread th_; // last: starts once the members above exist
};
