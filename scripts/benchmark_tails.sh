#!/bin/bash
# Top-of-range comparison against primesieve: the last WIDTH numbers below
# each N (default: the last 1e11 below 1e13 .. 1e18), counted by both
# programs with the same thread count.
# Every window has the same width, so each run costs about the same while N
# grows: what changes is the height -- how many base primes are active and
# which tiers they fall in (the sparse tier dominates from ~1e14 up) -- which
# is exactly what a full run at that N can't show in reasonable time.
#
# eratostenes runs as `eratostenes N --start N-WIDTH` (count-only; see
# --start in src/arg_parser.hpp), primesieve as `primesieve N-WIDTH N -c`
# (N-WIDTH rounded down to a multiple of 240, see below).
# Both counts must match each other, or the script stops: there is no known
# pi() table for these windows, so primesieve is the cross-check.
#
# Each run's peak resident memory is sampled as it goes (run_mem in
# scripts/lib.sh) and reported next to its time, which also puts a measured
# number next to the estimate the memory check below works from.
#
# The machine's identity is printed above the table (scripts/machine_info.sh),
# ready to paste into docs/BENCHMARK.md.
#
# Usage: bash scripts/benchmark_tails.sh   (or: make benchmark-tails)
# Env overrides:
#   THREADS  thread count for both programs (default: nproc)
#   REPS     runs per program and N, as interleaved pairs alternating which
#            one goes first (era/ps, ps/era, ...); the table shows each
#            one's mean (default: 1). See benchmark.sh for why pairs and
#            means.
#   NS       space-separated N list, integers, 1eX or 1.8e19, up to
#            eratostenes' ceiling 2^64 - 2^32 * 16 - 1 = 18446744004990074879
#            (src/arg_parser.hpp MAX_LIMIT; default: "1e13 1e14 1e15 1e16
#            1e17 1e18"). Memory grows with pi(sqrt N) in both programs, per
#            thread: ~1.6 GB each at the ceiling (203M base primes), ~1.2 GB
#            at 1e19 (152M), ~0.4 GB at 1e18.
#   WIDTH    window width, integer or 1eX (default: 1e11)
#   SEGMENT  forced -s for eratostenes (default: unset, the CLI's auto width)
#   WARMUP   seconds of sieving on every thread before the first pair
#            (default: 30; 0 = none), see warm_up in scripts/lib.sh
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=./eratostenes
# Windows (MSYS2): name the .exe, or a leftover Linux build called
# `eratostenes` in the same folder would be taken (and can't run there).
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) BIN=./eratostenes.exe ;; esac
THREADS="${THREADS:-$(nproc)}"
REPS="${REPS:-1}"
NS="${NS:-1e13 1e14 1e15 1e16 1e17 1e18}"
WIDTH="${WIDTH:-1e11}"
SEGMENT="${SEGMENT:-}"   # forced -s for eratostenes (default: the CLI's own auto width)
WARMUP="${WARMUP:-30}"

if ! command -v primesieve >/dev/null 2>&1; then
    echo "primesieve is not on the PATH -- install it (docs/ISSUES.md: the same version on every machine)." >&2
    exit 1
fi
if [ ! -x "$BIN" ]; then
    echo "$BIN not found -- build it first (make)." >&2
    exit 1
fi

# Numbers stay decimal strings: N goes up to 2^64 - 1, and bash arithmetic
# stops at 2^63 - 1 (1e19 overflowed it).
source scripts/lib.sh # to_dec, dec_sub, dec_mod, num_lt, mean_of, warm_up, clock_start/stop, table_*

width=$(to_dec "$WIDTH")
for n in $NS; do to_dec "$n" >/dev/null || exit 1; done # a typo stops here, not after the warm-up
warm_up "$BIN" "$THREADS" "$WARMUP"
clock_start

run_era() { # stop start -> sets t_e, c_e, m_e
    local out
    seg_args=()
    [ -n "$SEGMENT" ] && seg_args=(-s "$SEGMENT")
    run_mem "$BIN" "$1" --start "$2" -t "$THREADS" "${seg_args[@]}" || { echo "$RUN_OUT" >&2; exit 1; }
    out=$RUN_OUT; m_e=$PEAK_KB
    t_e=$(echo "$out" | sed -nE 's/.*total: *([0-9.]+)s.*/\1/p')
    c_e=$(echo "$out" | sed -nE 's/.*Done\. ([0-9,]+) primes.*/\1/p' | tr -d ',')
}
run_ps() { # stop start -> sets t_p, c_p, m_p
    local out
    run_mem primesieve "$2" "$1" --count -t "$THREADS" --time -q || { echo "$RUN_OUT" >&2; exit 1; }
    out=$RUN_OUT; m_p=$PEAK_KB
    t_p=$(echo "$out" | sed -nE 's/^Seconds: *([0-9.]+)$/\1/p')
    c_p=$(echo "$out" | grep -oE '^[0-9]+$' | head -1 || true)
}
table_start "$THREADS" \
    "| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |" \
    "|---|---:|---:|---:|---:|---:|---:|"
# The row as it stands after the reps so far (see benchmark_count.sh). Same
# layout as README.md's tail table: the window width goes in the line above it,
# and the counts -- checked below, equal or the script stopped -- follow the
# table on one line rather than taking one per run.
row() {
    local te tp me mp ratio
    te=$(mean_of 3 "${times_e[@]}")
    tp=$(mean_of 3 "${times_p[@]}")
    me=$(max_of "${mems_e[@]}")
    mp=$(max_of "${mems_p[@]}")
    ratio=$(awk -v a="$te" -v b="$tp" 'BEGIN{printf "%.2f", a / b}')
    printf '| %s | %ss | %ss | %sx | %s | %s | %s |' "$n" "$te" "$tp" "$ratio" \
        "$(mem_fmt "$me")" "$(mem_fmt "$mp")" "$(mem_ratio "$me" "$mp")"
}

counts=
for n in $NS; do
    stop=$(to_dec "$n")
    # Both programs keep an 8-byte entry per base prime in each thread's
    # bucket ring: skip an N that doesn't fit in memory instead of swapping
    # (or the OOM killer). eratostenes would run on fewer threads by itself
    # (--max-mem), primesieve wouldn't.
    need_kb=$(awk -v n="$stop" -v t="$THREADS" 'BEGIN{r = sqrt(n); printf "%d", (t + 1) * 8 * 1.15 * r / log(r) / 1024}')
    # MSYS2's /proc/meminfo has no MemAvailable: its MemFree is Windows'
    # available physical memory.
    avail_kb=$(sed -nE 's/^MemAvailable: *([0-9]+) kB$/\1/p' /proc/meminfo 2>/dev/null || true)
    [ -n "$avail_kb" ] || avail_kb=$(sed -nE 's/^MemFree: *([0-9]+) kB$/\1/p' /proc/meminfo 2>/dev/null || true)
    if [ -n "$avail_kb" ] && [ "$need_kb" -gt "$avail_kb" ]; then
        table_say "  N=$n: skipped, needs ~$(awk -v k="$need_kb" 'BEGIN{printf "%.1f", k / 1048576}') GiB with $THREADS threads and MemAvailable is $(awk -v k="$avail_kb" 'BEGIN{printf "%.1f", k / 1048576}') GiB (try fewer THREADS)"
        continue
    fi
    if ! diff=$(dec_sub "$stop" "$width") || [ "$diff" = 0 ]; then
        echo "WIDTH=$WIDTH doesn't fit below N=$n" >&2
        exit 1
    fi
    # --start rounds down to a multiple of 64 wheel indices (8 * 30 = 240
    # numbers, src/main.cpp split_ranges), so primesieve gets that same start
    # or the counts differ by the few primes in between. The default windows
    # (N - 1e11) are already multiples of 240.
    start=$(dec_sub "$diff" "$(dec_mod "$diff" 240)")
    times_e=() times_p=() mems_e=() mems_p=() count=""
    for ((r = 1; r <= REPS; r++)); do
        if (( r % 2 )); then run_era "$stop" "$start"; run_ps "$stop" "$start"
        else run_ps "$stop" "$start"; run_era "$stop" "$start"; fi
        if [ -z "$c_e" ] || [ "$c_e" != "$c_p" ]; then
            echo "N=$n rep=$r: the counts differ: eratostenes=${c_e:-?} primesieve=${c_p:-?}" >&2
            exit 1
        fi
        count="$c_e"
        times_e+=("$t_e"); times_p+=("$t_p")
        mems_e+=("$m_e"); mems_p+=("$m_p")
        [ -n "${VERBOSE:-}" ] &&
            echo "  N=$n rep=$r eratostenes=${t_e}s/$(mem_fmt "$m_e") primesieve=${t_p}s/$(mem_fmt "$m_p") ($count primes) [ok]" >&2
        table_put "$(row)"
    done
    table_commit
    counts="$counts $n=$count"
done

clock_stop
table_note "last $WIDTH below N, mean of $REPS, pairs interleaved; RAM: peak resident, largest of the $REPS; $CLOCK"
[ -n "$counts" ] && table_say "primes counted (both programs agreed):$counts"
table_finish
