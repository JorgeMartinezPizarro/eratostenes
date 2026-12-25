#!/bin/bash
# Shared helpers for the benchmark scripts (benchmark.sh, benchmark_tails.sh,
# benchmark_count.sh, benchmark_ab.sh): `source scripts/lib.sh` after the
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


# --- peak memory --------------------------------------------------------
#
# What a run needs in RAM is worth as much as what it costs in time -- cores
# can be rented, memory per node can't -- so every measured run is sampled
# while it lives and the tables carry the peak next to the time.
#
# The peak comes out of /proc, the only source present on both Linux and
# Windows (MSYS2) without installing anything: neither has GNU time, and
# MSYS2's getrusage leaves ru_maxrss empty. What /proc offers differs, so
# the number means a slightly different thing on each:
#   Linux    VmHWM, the kernel's own high-water mark of the resident set.
#            It only ever grows, so no sample can overstate it.
#   Windows  VmRSS only (MSYS2 publishes no VmHWM): the working set at the
#            instant of the sample, and the largest sample is the peak.
#            Checked against Windows' own PeakWorkingSet64 over the same
#            eratostenes 1e12 run: 24.9 MiB sampled vs 24.3 MiB reported.
# Either way it is a sampled peak, so memory a process holds for less than
# one sampling interval can slip between two samples. Both programs here
# allocate early and then sit on a plateau, which is the shape sampling
# handles well; a brief late spike is what it would miss.
#
# And a run can simply be too short to measure: the first sample often lands
# while the child is still the forked shell, before it has grown into the
# program, so a run of a few milliseconds gets one sample of a few MiB and
# nothing else. Reporting that as the peak would be a lie dressed as a
# number (a 12 ms eratostenes read 0.0 MiB against a real 19.6), so run_mem
# reports nothing at all -- "?" in the tables -- under MEM_MIN_SAMPLES looks
# at the process. At the 0.01 s interval it starts with, that is everything
# under ~50 ms, which is below the point where the time itself means much.

# mem_sample PID [DEPTH] -> sets MEM_KB: the peak resident memory, in kB, of
# PID and of its descendants down to DEPTH (3 levels), 0 when /proc says
# nothing. Descendants, because a run can sit under a wrapper (perf stat
# BIN), where the memory that matters is the wrapped program's.
# Pure bash on purpose: this runs a few times a second for hours, and a fork
# per sample would land right next to the thing being measured.
mem_sample() {
    local k v h= r= c= kid best=0 depth=${2:-0}
    { while read -r k v _; do
          case "$k" in VmHWM:) h=$v ;; VmRSS:) r=$v ;; esac
      done < "/proc/$1/status"; } 2>/dev/null || { MEM_KB=0; return 0; }
    v=${h:-$r}
    if [[ "$v" =~ ^[0-9]+$ ]]; then best=$v; fi
    if [ "$depth" -lt 3 ]; then
        # `children` ends without a newline, so read reports EOF having
        # already assigned: keep what it read instead of clearing it.
        { read -r c < "/proc/$1/task/$1/children"; } 2>/dev/null || :
        for kid in $c; do
            mem_sample "$kid" "$(( depth + 1 ))"
            if [ "$MEM_KB" -gt "$best" ]; then best=$MEM_KB; fi
        done
    fi
    MEM_KB=$best
    return 0
}

# run_mem CMD...: runs CMD with stdout and stderr captured, sampling its peak
# resident memory as it goes. Sets RUN_OUT (the output, carriage returns
# stripped, as the Windows builds print them) and PEAK_KB, and returns CMD's
# own exit status so the caller keeps its own error handling.
# The interval backs off -- 0.01 s over the first second, then 0.1 s, then
# 1 s, then 5 s past two minutes -- because a measured run here lasts
# anything from 40 ms to 19 hours.
MEM_MIN_SAMPLES=5
run_mem() {
    local f pid rc=0 e n_ok=0 t0=$SECONDS
    f=$(mktemp)
    "$@" >"$f" 2>&1 &
    pid=$!
    PEAK_KB=0
    while kill -0 "$pid" 2>/dev/null; do
        mem_sample "$pid"
        if [ "$MEM_KB" -gt 0 ]; then n_ok=$(( n_ok + 1 )); fi
        if [ "$MEM_KB" -gt "$PEAK_KB" ]; then PEAK_KB=$MEM_KB; fi
        e=$(( SECONDS - t0 ))
        if   (( e < 1 ));   then sleep 0.01
        elif (( e < 10 ));  then sleep 0.1
        elif (( e < 120 )); then sleep 1
        else sleep 5
        fi
    done
    # Too few looks at it to call any of them a peak.
    if [ "$n_ok" -lt "$MEM_MIN_SAMPLES" ]; then PEAK_KB=0; fi
    wait "$pid" || rc=$?
    RUN_OUT=$(tr -d '\r' < "$f")
    rm -f "$f"
    return $rc
}

# mem_fmt KB -> "54.88 GiB" / "24.9 MiB" / "?" when nothing was sampled (a
# run too short for even one sample).
mem_fmt() {
    awk -v k="${1:-0}" 'BEGIN {
        if (k <= 0) printf "?";
        else if (k >= 1048576) printf "%.2f GiB", k / 1048576;
        else printf "%.1f MiB", k / 1024;
    }'
}

# mem_ratio A B -> "1.42x", or "N/A" when either side went unsampled.
mem_ratio() {
    awk -v a="${1:-0}" -v b="${2:-0}" \
        'BEGIN{ if (a > 0 && b > 0) printf "%.2fx", a / b; else printf "N/A" }'
}

# max_of v1 v2 ...: the largest. Peaks across reps are reported as the
# largest, not the mean: a peak is what the machine had to hold, and
# averaging it away would hide the round that needed the most.
max_of() { printf '%s\n' "$@" | awk 'NR == 1 || $1 > m { m = $1 } END { print m + 0 }'; }

# --- the benchmark tables, filled in as the round goes --------------------
#
# What is wanted on screen while a round runs is the table itself, growing:
# the whole block -- the two machine lines, the header, every row -- is kept
# here and redrawn in place, and what is left at the end is exactly what goes
# in BENCHMARK.md, clock and all. The row of the N being measured is there
# from its first rep and is rewritten as each one lands (table_put), so the
# figures move until that N is done and the row is fixed (table_commit).
# Redrawing wants a terminal whose lines do not wrap; with stdout redirected
# (or a narrow one) there is nothing to rewrite, so a row appears on stderr
# once it is final and stdout gets the finished table at the end -- `... >
# table.md` is clean either way. VERBOSE=1 keeps the old line per run, on
# stderr, for a round that is being debugged rather than recorded.

# table_start THREADS HEADER SEPARATOR -- MACHINE_REF as the caller sets it.
table_start() {
    TBL_MACH=$(bash scripts/machine_info.sh "$1")
    TBL_HEAD=$2
    TBL_SEP=$3
    TBL_ROWS=()
    TBL_NOTE=
    TBL_PROV=0 # 1 while the last row is still collecting its reps
    TBL_SAID=()
    TBL_SHOWN=0 # lines of the block on screen; 0 while none are
    TBL_LIVE=0
    # A line per run (VERBOSE) would land inside the block and throw the
    # redraw off, so the two are exclusive: then the table prints at the end.
    if [ -t 1 ] && [ -z "${VERBOSE:-}" ]; then
        local cols wide
        cols=$(tput cols 2>/dev/null || echo 0)
        wide=$(printf '%s\n%s\n' "$TBL_MACH" "$TBL_HEAD" | awk '{if (length > m) m = length} END {print m + 0}')
        if (( cols > 0 && cols >= wide )); then TBL_LIVE=1; fi
    fi
    # Not the `(( )) && TBL_LIVE=1` one-liner this was: a narrow terminal made
    # that the function's last command, a false test returned 1, and `set -e`
    # killed the round right after the warm-up without printing a thing.
    return 0
}

table_note() { TBL_NOTE=$1; } # the line above the table, once the clock is known

# table_say MSG: something that is not a row (an N skipped for memory, the
# counts a round checked). Live it would land in the middle of the block and
# throw the redraw off by a line, so it waits and follows the finished table;
# otherwise it goes to stderr as it happens.
table_say() {
    if (( TBL_LIVE )); then TBL_SAID+=("$1"); else printf '%s\n' "$1" >&2; fi
}

table_body() {
    printf '%s%s\n\n%s\n%s\n' "$TBL_MACH" "${TBL_NOTE:+; $TBL_NOTE}" "$TBL_HEAD" "$TBL_SEP"
    (( ${#TBL_ROWS[@]} )) && printf '%s\n' "${TBL_ROWS[@]}"
    return 0
}

table_draw() { # over the block already on screen
    (( TBL_SHOWN )) && printf '\033[%dA\033[J' "$TBL_SHOWN"
    table_body
    TBL_SHOWN=$(( 5 + ${#TBL_ROWS[@]} ))
    return 0
}

# table_put ROW: the row of the N being measured, as it stands after this rep.
# Live it replaces the one on screen; redirected it only waits, since a line
# already printed cannot be taken back.
table_put() {
    if (( TBL_PROV )); then TBL_ROWS[${#TBL_ROWS[@]} - 1]=$1; else TBL_ROWS+=("$1"); TBL_PROV=1; fi
    (( TBL_LIVE )) && table_draw
    return 0
}

# table_commit: that N is done, so its row is final and the next table_put
# starts another. Redirected, this is where the row reaches stderr.
table_commit() {
    (( TBL_PROV )) || return 0
    TBL_PROV=0
    (( TBL_LIVE )) || printf '%s\n' "${TBL_ROWS[${#TBL_ROWS[@]} - 1]}" >&2
    return 0
}

table_add() { table_put "$1"; table_commit; } # a row with no reps to watch

# table_finish: the block with its note. Live it is already there and only the
# note is new, so it is redrawn; redirected, this is the only time it prints.
table_finish() {
    if (( TBL_LIVE )); then table_draw; else table_body; fi
    (( ${#TBL_SAID[@]} )) && printf '%s\n' "${TBL_SAID[@]}" >&2
    return 0
}
