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
#   NS          space-separated N list, integers or 1eX (default: "1e17 1e18
#               1e19 1e20 1e21"). It starts at 1e17 because below it the runs
#               are too short for the memory sampler to take its five samples,
#               so the RAM columns only say `?`, and it reaches 1e21 because
#               that is where the mu/lpf table becomes the larger half of the
#               peak. On the tower (i5-11400F, 12 threads, native) 1e18 costs
#               ~4 s for count and ~5 s for primecount 9.1 per pair, 1e20
#               about 70 s and 79 s.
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
#   VERBOSE     1 to print a line per run as well (default: none; the table
#               fills in on its own, a row per N).
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=./count
# Windows (MSYS2): name the .exe, or a leftover Linux build called `count`
# in the same folder would be taken (and can't run there).
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) BIN=./count.exe ;; esac
THREADS="${THREADS:-$(nproc)}"
REPS="${REPS:-1}"
WARMUP="${WARMUP:-30}"
read -ra NS <<< "${NS:-1e17 1e18 1e19 1e20 1e21}"
read -ra EXTRA <<< "${COUNT_ARGS:-}"

source scripts/lib.sh # to_dec, mean_of, clock_start/stop, table_start/add/finish
export MACHINE_REF=primecount # the reference named above the table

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
table_start "$THREADS" \
    "| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |" \
    "|---|---:|---:|---:|---:|---:|---:|"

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

# The row as it stands after the reps so far: the means of what has been
# measured, so the figures settle as the N's reps land.
row() {
    local tc tp mc mp ratio
    tc=$(mean_of 3 "${times_c[@]}")
    tp=$(mean_of 3 "${times_p[@]}")
    mc=$(max_of "${mems_c[@]}")
    mp=$(max_of "${mems_p[@]}")
    # Two decimals, as in benchmark.sh; N/A when primecount's time rounds to
    # 0.000 s (small N), where a ratio means nothing.
    ratio=$(awk -v a="$tc" -v b="$tp" 'BEGIN{if (b > 0) printf "%.2fx", a/b; else printf "N/A"}')
    printf '| %s | %ss | %ss | %s | %s | %s | %s |' "$n" "$tc" "$tp" "$ratio" \
        "$(mem_fmt "$mc")" "$(mem_fmt "$mp")" "$(mem_ratio "$mc" "$mp")"
}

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
        [ -n "${VERBOSE:-}" ] &&
            echo "  n=$n rep=$r count=${t_c}s/$(mem_fmt "$m_c") primecount=${t_p}s/$(mem_fmt "$m_p") pi=$pi_c [ok]" >&2
        table_put "$(row)"
    done
    table_commit
done

clock_stop
note="mean of $REPS, pairs interleaved; RAM: peak resident, largest of the $REPS; $CLOCK"
[ -n "${COUNT_ARGS:-}" ] && note="count $COUNT_ARGS; $note"
table_note "$note"
table_finish
