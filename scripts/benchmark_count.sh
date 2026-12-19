#!/bin/bash
# count against primecount (https://github.com/kimwalisch/primecount): pi(N)
# at each N of NS, both programs with the same thread count, as interleaved
# pairs. Prints a markdown table of the mean times and their ratio, with the
# machine's identity above it (scripts/machine_info.sh), the same layout as
# benchmark.sh's eratostenes-vs-primesieve table.
#
# Each run's peak resident memory is sampled as it goes (run_mem in
# scripts/lib.sh) and reported next to its time: for counting past 1e25 the
# RAM per node is the binding constraint, not the cores.
#
# Every pair is cross-checked: count's pi(N) must equal primecount's, or the
# script stops. Works on Linux and on Windows (MSYS2 UCRT64, count.exe and
# the mingw-w64-ucrt-x86_64-primecount package).
#
# Usage: bash scripts/benchmark_count.sh   (or: make benchmark-count)
#   NS="1e16 1e17" REPS=3 make benchmark-count
# Env overrides:
#   NS          space-separated N list, integers or 1eX (default: "1e10 1e11
#               1e12 1e13 1e14 1e15 1e16 1e17 1e18"). On the tower (i5-11400F,
#               12 threads) 1e18 costs ~7 s for count and ~4 s for
#               primecount 9.1 per pair.
#   REPS        runs per program and N, as interleaved pairs alternating which
#               one goes first (count/primecount, primecount/count, ...); the
#               table shows each one's mean (default: 1). See benchmark.sh for
#               why pairs and means.
#   THREADS     thread count for both programs (default: nproc)
#   COUNT_ARGS  extra options for count, e.g. "--alpha 30" or "--lmo"
#               (default: none, count's own automatic choices); printed on the
#               line above the table.
#   WARMUP      seconds of counting on every thread before the first pair
#               (default: 30; 0 = none), for the same reason as warm_up in
#               scripts/lib.sh: the first pairs then run at the same clock as
#               the rest.
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=./count
# Windows (MSYS2): name the .exe, or a leftover Linux build called `count`
# in the same folder would be taken (and can't run there).
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) BIN=./count.exe ;; esac
THREADS="${THREADS:-$(nproc)}"
REPS="${REPS:-1}"
WARMUP="${WARMUP:-30}"
read -ra NS <<< "${NS:-1e15 1e16 1e17 1e18 1e19 1e20}"
read -ra EXTRA <<< "${COUNT_ARGS:-}"

source scripts/lib.sh # to_dec, mean_of, clock_start, clock_stop

[[ "$REPS" =~ ^[1-9][0-9]*$ ]] || { echo "REPS: a positive integer, not '$REPS'" >&2; exit 1; }
[[ "$THREADS" =~ ^[1-9][0-9]*$ ]] || { echo "THREADS: a positive integer, not '$THREADS'" >&2; exit 1; }
(( ${#NS[@]} > 0 )) || { echo "NS: no values" >&2; exit 1; }
# Both programs get N as plain digits; the table shows it as written.
DEC=()
for n in "${NS[@]}"; do DEC+=("$(to_dec "$n")"); done

if ! command -v primecount >/dev/null 2>&1; then
    echo "primecount is not on the PATH -- install it (README: primecount-bin on Debian," >&2
    echo "mingw-w64-ucrt-x86_64-primecount on MSYS2) for the comparison column." >&2
    exit 1
fi
if [ ! -x "$BIN" ]; then
    echo "$BIN not found -- build it first (make count)." >&2
    exit 1
fi

if (( WARMUP > 0 )); then
    echo "Warming up for ~${WARMUP}s..." >&2
    end=$(( SECONDS + WARMUP ))
    while (( SECONDS < end )); do
        "$BIN" 1000000000000000 -t "$THREADS" >/dev/null 2>&1 || { echo "warm-up run failed: $BIN" >&2; exit 1; }
    done
fi
clock_start

run_count() { # n -> sets t_c, pi_c, m_c
    local out
    run_mem "$BIN" "$1" -t "$THREADS" "${EXTRA[@]}" || { echo "$RUN_OUT" >&2; exit 1; }
    out=$RUN_OUT; m_c=$PEAK_KB
    t_c=$(echo "$out" | sed -nE 's/.*total: *([0-9.]+)s.*/\1/p')
    pi_c=$(echo "$out" | tail -1)
    [ -n "$t_c" ] || { echo "n=$1: no time in count's output:" >&2; echo "$out" >&2; exit 1; }
}
run_pc() { # n -> sets t_p, pi_p, m_p
    local out
    run_mem primecount "$1" -t "$THREADS" --time || { echo "$RUN_OUT" >&2; exit 1; }
    out=$RUN_OUT; m_p=$PEAK_KB
    t_p=$(echo "$out" | sed -nE 's/^Seconds: *([0-9.]+).*$/\1/p')
    pi_p=$(echo "$out" | grep -oE '^[0-9]+$' | head -1 || true)
    [ -n "$t_p" ] || { echo "n=$1: no time in primecount's output:" >&2; echo "$out" >&2; exit 1; }
}

declare -A COUNT_TIME PC_TIME COUNT_MEM PC_MEM
for i in "${!NS[@]}"; do
    n="${NS[$i]}"
    d="${DEC[$i]}"
    times_c=() times_p=() mems_c=() mems_p=()
    for ((r = 1; r <= REPS; r++)); do
        if (( r % 2 )); then run_count "$d"; run_pc "$d"
        else run_pc "$d"; run_count "$d"; fi
        if [ "$pi_c" != "$pi_p" ]; then
            echo "n=$n: count WRONG: got $pi_c, primecount says $pi_p" >&2
            exit 1
        fi
        times_c+=("$t_c"); times_p+=("$t_p")
        mems_c+=("$m_c"); mems_p+=("$m_p")
        echo "  n=$n rep=$r count=${t_c}s/$(mem_fmt "$m_c") primecount=${t_p}s/$(mem_fmt "$m_p") pi=$pi_c [ok]" >&2
    done
    COUNT_TIME["$n"]=$(mean_of 3 "${times_c[@]}")
    PC_TIME["$n"]=$(mean_of 3 "${times_p[@]}")
    COUNT_MEM["$n"]=$(max_of "${mems_c[@]}")
    PC_MEM["$n"]=$(max_of "${mems_p[@]}")
done

clock_stop
note="mean of $REPS, pairs interleaved; RAM: peak resident, largest of the $REPS; $CLOCK"
[ -n "${COUNT_ARGS:-}" ] && note="count $COUNT_ARGS; $note"
echo >&2
MACHINE_REF=primecount bash scripts/machine_info.sh "$THREADS" "$note"
echo
echo "| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |"
printf "|---|---:|---:|---:|---:|---:|---:|\n"
for n in "${NS[@]}"; do
    tc="${COUNT_TIME[$n]}"
    tp="${PC_TIME[$n]}"
    # Two decimals, as in benchmark.sh; N/A when primecount's time rounds to
    # 0.000 s (small N), where a ratio means nothing.
    ratio=$(awk -v a="$tc" -v b="$tp" 'BEGIN{if (b > 0) printf "%.2fx", a/b; else printf "N/A"}')
    printf "| %s | %ss | %ss | %s | %s | %s | %s |\n" "$n" "$tc" "$tp" "$ratio" \
        "$(mem_fmt "${COUNT_MEM[$n]}")" "$(mem_fmt "${PC_MEM[$n]}")" \
        "$(mem_ratio "${COUNT_MEM[$n]}" "${PC_MEM[$n]}")"
done
