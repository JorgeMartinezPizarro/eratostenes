#!/bin/bash
# Shared helpers for the benchmark scripts (benchmark.sh, benchmark_tails.sh,
# benchmark_mini.sh, benchmark_ab.sh): `source scripts/lib.sh` after the
# cd to the repo root. Nothing here runs anything.

# "1e13" / "1.8e19" / "100000" -> plain digits (a whole number, as the CLI
# takes it). Numbers stay decimal strings: N goes up to 2^64 - 1, and bash
# arithmetic stops at 2^63 - 1 (1e19 overflowed it).
to_dec() {
    local d frac e
    if [[ "$1" =~ ^([0-9]+)(\.([0-9]*))?[eE]([0-9]+)$ ]]; then
        frac=$(echo "${BASH_REMATCH[3]}" | sed 's/0*$//')
        e=$(( 10#${BASH_REMATCH[4]} - ${#frac} ))
        if (( e < 0 )); then
            echo "invalid value: $1 (not a whole number)" >&2
            return 1
        fi
        d=${BASH_REMATCH[1]}$frac$(printf '%*s' "$e" '' | tr ' ' 0)
    elif [[ "$1" =~ ^[0-9]+$ ]]; then
        d=$1
    else
        echo "invalid value: $1 (use an integer, 1eX or 1.8e19)" >&2
        return 1
    fi
    d=$(echo "$d" | sed 's/^0*//')
    echo "${d:-0}"
}

# Decimal-string arithmetic for N up to 2^64 - 1, past bash's 2^63 - 1.
dec_sub() { # a - b, in 9-digit limbs; fails when b > a
    local a=$1 b=$2 len i x y borrow=0 out="" limb
    len=$(( ${#a} > ${#b} ? ${#a} : ${#b} ))
    len=$(( (len + 8) / 9 * 9 ))
    a=$(printf "%${len}s" "$a" | tr ' ' 0)
    b=$(printf "%${len}s" "$b" | tr ' ' 0)
    for (( i = len - 9; i >= 0; i -= 9 )); do
        x=$(( 10#${a:i:9} )); y=$(( 10#${b:i:9} + borrow ))
        if (( x < y )); then x=$(( x + 1000000000 )); borrow=1; else borrow=0; fi
        printf -v limb '%09d' $(( x - y ))
        out=$limb$out
    done
    (( borrow == 0 )) || return 1
    out=$(echo "$out" | sed 's/^0*//')
    echo "${out:-0}"
}
dec_mod() { # a mod m, m small
    local a=$1 m=$2 r=0 i
    for (( i = 0; i < ${#a}; i++ )); do r=$(( (r * 10 + ${a:i:1}) % m )); done
    echo "$r"
}

# a < b for decimal numbers bash can't compare itself (seconds with a
# fraction): exit status 0 when true.
num_lt() { awk -v a="$1" -v b="$2" 'BEGIN{exit !(a < b)}'; }

# warm_up BIN THREADS SECONDS: sieves on every thread for about SECONDS
# (last 1e11 below 1e13, back to back) before the first measured pair, so
# the first pairs run at the same clock as the rest. 0 skips it.
warm_up() {
    local bin=$1 threads=$2 secs=$3 end
    (( secs > 0 )) || return 0
    echo "Warming up for ~${secs}s..." >&2
    end=$(( SECONDS + secs ))
    while (( SECONDS < end )); do
        "$bin" 10000000000000 --start 9900000000000 -t "$threads" >/dev/null 2>&1 ||
            { echo "warm-up run failed: $bin" >&2; return 1; }
    done
}

# clock_start: samples the clock in the background from here to clock_stop
# (or the end of the script): every 5 s, the fastest thread's MHz in
# /proc/cpuinfo. The fastest, because a thread that is idle at that moment
# says nothing about the clock the others sieve at; on a hybrid CPU that
# makes it the P-cores' clock.
clock_start() {
    CLOCK_FILE=$(mktemp)
    # On Windows (MSYS2) /proc/cpuinfo's MHz is the nominal clock, a fixed
    # number: nothing to sample.
    case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) CLOCK_PID=; return 0 ;; esac
    (
        while sleep 5 && kill -0 $$ 2>/dev/null; do
            awk '/^cpu MHz/ && $4 > m {m = $4} END {if (m) print m}' /proc/cpuinfo >>"$CLOCK_FILE" || true
        done
        rm -f "$CLOCK_FILE"
    ) >/dev/null 2>&1 &
    CLOCK_PID=$!
}

# clock_stop -> sets CLOCK: the mean and the lowest of the samples, for the
# line above the table. The lowest shows a round whose clock fell at some
# point, which the mean alone can hide. "clock ?" under 5 s or without the
# value in /proc/cpuinfo, "clock ? (VM)" in a VM, where that value is a fixed
# number and not the clock (WSL2 shows the CPU's nominal one).
clock_stop() {
    if [ -z "$CLOCK_PID" ]; then CLOCK="clock ? (Windows)"; rm -f "$CLOCK_FILE"; return 0; fi
    kill "$CLOCK_PID" 2>/dev/null || true
    wait "$CLOCK_PID" 2>/dev/null || true
    CLOCK=$(awk '{s += $1; if (NR == 1 || $1 < m) m = $1}
        END {if (NR) printf "clock %.2f GHz (min %.2f)", s / NR / 1000, m / 1000; else printf "clock ?"}' "$CLOCK_FILE")
    grep -qw hypervisor /proc/cpuinfo 2>/dev/null && CLOCK="clock ? (VM)"
    rm -f "$CLOCK_FILE"
}

# mean_of DECIMALS t1 t2 ...: the mean of the times, printed with that many
# decimals (3, as both eratostenes' `total:` and primesieve's `Seconds:`).
mean_of() {
    local prec=$1; shift
    printf '%s\n' "$@" | awk -v p="$prec" '{s += $1; n++} END{printf "%." p "f", s / n}'
}

