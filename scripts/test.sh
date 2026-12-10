#!/bin/bash
# Regression test, in seven parts:
#   1. pi(N) against primecount (--nth-prime/plain, independent of this
#      project -- see https://github.com/kimwalisch/primecount) for
#      N = 1e8..1e11, count mode.
#   2. --print: every prime up to 1e5, 1e6 and 2e6 against a plain sieve in
#      awk (independent of this project), and at 1e9 (many chunks, written
#      in order) the number of lines, their order and a random sample of
#      positions against primecount --nth-prime.
#   3. Several combinations of -t/-s/--l1-bytes/--l2-bytes/--tune at once
#      (not one by one) at a small N (1e7): none should change the count,
#      nor a single byte of --print.
#   4. Count mode at N=1e10 against primecount on the paths that only show
#      up at a large N or a small -s (forced sparse tier; no med64; lowered
#      cutoffs, combined), and --start over several ranges (the count is
#      pi(N) - pi(N0 - 1)), one of them above 2^53 (exact parsing of N).
#   5. Small limits (N < 2, N < 7) counted and printed, arguments that must
#      be rejected, and the segment sizing rules read from the startup log
#      with forced --l1-bytes/--l2-bytes (deterministic).
#   6. Ranges (--start): printed tails of [0, 2e6] against the same tail of
#      the awk sieve, and ranges in the real sparse regime (the last 1e8 and
#      1e7 below 1e15) counted and printed against primecount.
#   7. count (src/count/count.cpp), the other program: pi(N) at small N
#      at the cubes and squares of primes and next to them, and at
#      N = 1e9..1e15 (Gourdon, the default, and --lmo, --legendre, --groups,
#      --p2-rec, other alphas and the smallest segment), against primecount,
#      on one thread and on all.
# The expected values come from primecount and the awk sieve, not from
# hardcoded constants -- primecount must be installed (Debian/Ubuntu:
# package primecount-bin; see docker/Dockerfile, stage "dev").
# Meant for `make test`, but it also runs on its own (./scripts/test.sh)
# once the binary is built.
set -u
cd "$(dirname "$0")/.."

BIN=./eratostenes
COUNT=./count
# Windows (MSYS2): name the .exe, or a leftover Linux build called
# `eratostenes` in the same folder would be taken (and can't run there).
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) BIN=./eratostenes.exe; COUNT=./count.exe ;; esac
PRIMECOUNT=${PRIMECOUNT:-primecount}
THREADS=${THREADS:-$(nproc 2>/dev/null || echo 4)}

if [ ! -x "$BIN" ]; then
    echo "Error: $BIN not built. Run 'make' first." >&2
    exit 1
fi
if ! command -v "$PRIMECOUNT" >/dev/null 2>&1; then
    echo "Error: '$PRIMECOUNT' not found (package primecount-bin) -- this test's" >&2
    echo "       expected values come from it, not from hardcoded constants." >&2
    exit 1
fi

WORKDIR=$(mktemp -d)
trap 'rm -rf "$WORKDIR"' EXIT

fail=0

random_positions() {
    local count="$1" n="$2"
    shuf -i "1-$n" -n "$count" 2>/dev/null || \
        awk -v n="$n" -v s="$count" 'BEGIN { srand(); for (i = 0; i < s; i++) print int(rand() * n) + 1 }'
}

# Runs eratostenes N in count mode (with extra args, e.g. -t/-s) and compares
# against the expected count. Used by parts 1, 4, 5 and 6.
check_count_only() {
    local n="$1" expected="$2" label="$3"; shift 3
    local output actual
    output=$("$BIN" "$n" "$@" 2>&1)
    actual=$(echo "$output" | sed -nE 's/Done\. ([0-9,]+) primes.*/\1/p' | tr -d ',')
    if [ "$actual" == "$expected" ]; then
        printf "OK   %-40s pi(N)=%s\n" "$label" "$actual"
    else
        printf "FAIL %-40s expected=%s got=%s\n" "$label" "$expected" "${actual:-<no output>}"
        echo "--- full output ---"
        echo "$output"
        echo "-------------------"
        fail=1
    fi
}

# Reads a --print output on stdin: `expected` lines, each above the one
# before, and `sample` random positions against primecount --nth-prime
# (position `offset` + i for line i, so a --start range is checked too).
# Fed with < <(...), not a pipe: a pipe would run it in a subshell and lose
# `fail`.
check_print_stream() {
    local expected="$1" sample="$2" offset="$3" label="$4"
    local pos got ok=1
    mapfile -t pos < <(random_positions "$sample" "$expected" | sort -n)
    got=$(awk -v list="${pos[*]}" 'BEGIN { n = split(list, w, " "); for (i = 1; i <= n; i++) want[w[i]] = 1 }
              NR > 1 && $1 <= prev { bad++ } { prev = $1 } (NR in want) { print NR, $1 }
              END { print "lines", NR, "unordered", bad + 0 }')
    [ "$(echo "$got" | tail -1)" == "lines $expected unordered 0" ] || ok=0
    while read -r p val; do
        [ "$p" == "lines" ] && continue
        [ "$("$PRIMECOUNT" $((offset + p)) --nth-prime)" == "$val" ] || ok=0
    done <<< "$got"
    if [ "$ok" -eq 1 ]; then
        printf "OK   %-40s %s primes, in order, %s positions (vs primecount)\n" "$label" "$expected" "${#pos[@]}"
    else
        printf "FAIL %-40s %s (expected %s lines)\n" "$label" "$(echo "$got" | tail -1)" "$expected"
        fail=1
    fi
}

# --- 1: pi(N) in count mode, against primecount ---
NS=(100000000 1000000000 10000000000 100000000000)

for n in "${NS[@]}"; do
    expected=$("$PRIMECOUNT" "$n")
    start=$(date +%s.%N)
    check_count_only "$n" "$expected" "N=$n" -t "$THREADS"
    end=$(date +%s.%N)
    awk -v a="$start" -v b="$end" -v n="$n" 'BEGIN { printf "       (%.2fs)\n", b - a }'
done

# --- 2: --print against an independent sieve, and at 1e9 ---
# Reference: every prime up to 2e6 from a plain sieve in awk (~2 s), its
# count checked against primecount. Parts 3 and 6 reuse it.
REF="$WORKDIR/ref2e6.txt"
awk 'BEGIN { n = 2000000; for (i = 2; i * i <= n; i++) if (!(i in c)) for (j = i * i; j <= n; j += i) c[j] = 1
             for (i = 2; i <= n; i++) if (!(i in c)) print i }' > "$REF"
if [ "$(wc -l < "$REF" | tr -d ' ')" != "$("$PRIMECOUNT" 2000000)" ]; then
    echo "FAIL awk reference sieve: $(wc -l < "$REF") primes up to 2e6, primecount says $("$PRIMECOUNT" 2000000)"
    fail=1
fi
for n in 100000 1000000 2000000; do
    if "$BIN" "$n" -t "$THREADS" --print 2>/dev/null | cmp -s - <(awk -v n="$n" '$1 <= n' "$REF"); then
        printf "OK   --print N=%-25s every prime (vs awk sieve)\n" "$n"
    else
        printf "FAIL --print N=%-25s differs from the awk sieve\n" "$n"
        fail=1
    fi
done

# --print at 1e9: dozens of chunks sieved in parallel and written in order.
N2=1000000000
check_print_stream "$("$PRIMECOUNT" "$N2")" 20 0 "--print N=$N2" < <("$BIN" "$N2" -t "$THREADS" --print 2>/dev/null)

# --- 3: parameter combinations at a small N (1e7) -- not a larger N, but a
# good variety of -t/-s/--l1-bytes/--l2-bytes/--tune combinations, ALL AT
# ONCE (not one by one), that must still give the right count and the same
# --print, byte for byte, as the default run (itself checked first). One
# line per combination.
N3=10000000
expected_pi_1e7=$("$PRIMECOUNT" "$N3")
PRINT3="$WORKDIR/print1e7.txt"
"$BIN" "$N3" -t "$THREADS" --print > "$PRINT3" 2>/dev/null
check_print_stream "$expected_pi_1e7" 20 0 "--print N=$N3 (combinations' reference)" < "$PRINT3"

check_combo() {
    local label="$1"; shift
    local out actual ok=1
    out=$("$BIN" "$N3" "$@" 2>&1)
    actual=$(echo "$out" | sed -nE 's/Done\. ([0-9,]+) primes.*/\1/p' | tr -d ',')
    [ "$actual" == "$expected_pi_1e7" ] || ok=0
    "$BIN" "$N3" "$@" --print 2>/dev/null | cmp -s - "$PRINT3" || ok=0
    if [ "$ok" -eq 1 ]; then
        printf "OK   %s\n" "$label"
    else
        printf "FAIL %s (count=%s, or --print differs)\n" "$label" "$actual"
        fail=1
    fi
}

check_combo "combo default"                    -t "$THREADS"
check_combo "combo 1t/small cache"             -t 1 -s 2000 --l1-bytes 16384 --l2-bytes 131072
check_combo "combo 2t/large segment"           -t 2 -s 5000000
check_combo "combo large forced cache"         -t "$THREADS" --l1-bytes 1048576 --l2-bytes 8388608
check_combo "combo smallest segment"           -t "$THREADS" -s 64
check_combo "combo sparse"                     -t 3 -s 2000
check_combo "combo lowered cutoffs"            -t "$THREADS" -s 100000 --tune small=1/2 --tune med64=1/8 --tune sparse=1/2
check_combo "combo no med64/sparse"            -t 2 -s 2000 --tune med64=0
check_combo "combo forced medium NTA"          -t "$THREADS" -s 100000 --tune medium_nta=1
check_combo "combo half sub-block"             -t 1 --tune subblock=1/2

# --- 4: large-N paths and --start, count mode, against primecount ---
N4=10000000000
expected_pi_1e10=$("$PRIMECOUNT" "$N4")
check_count_only "$N4" "$expected_pi_1e10" "forced sparse"                 -t "$THREADS" -s 100000
check_count_only "$N4" "$expected_pi_1e10" "no med64, forced sparse"       -t 5 -s 500000 --tune med64=0
check_count_only "$N4" "$expected_pi_1e10" "small/med64/sparse cutoffs"    -t "$THREADS" --tune small=1/8 --tune med64=1/6 --tune sparse=1/4
check_count_only "$N4" "$expected_pi_1e10" "forced medium NTA on"          -t "$THREADS" --tune medium_nta=1
check_count_only "$N4" "$expected_pi_1e10" "forced medium NTA off"         -t "$THREADS" -s 100000 --tune medium_nta=0
check_count_only "$N4" "$expected_pi_1e10" "sparse ring: huge pages on"    -t "$THREADS" -s 100000 --tune huge=1
check_count_only "$N4" "$expected_pi_1e10" "sparse ring: huge pages off"   -t 2 -s 100000 --tune huge=0

# --start N0: the count is the range [N0, N]'s, pi(N) - pi(N0 - 1).
check_start() {
    local n="$1" n0="$2"; shift 2
    local expected=$(( $("$PRIMECOUNT" "$n") - $("$PRIMECOUNT" $(( n0 - 1 ))) ))
    check_count_only "$n" "$expected" "--start $n0 (N=$n) $*" --start "$n0" "$@"
}
check_start "$N4" 9000000000 -t "$THREADS"
check_start "$N4" 9999000001 -t 3 -s 100000
check_start 1000000 2 -t "$THREADS"
check_start 100000000 7 -t 2 -s 20000
# Above 2^53 (~9.007e15): 9007199254740997 is prime and = 1 mod 4, so reading
# it through a double rounded it to ...996 and the range lost that prime.
check_start 9007199254740997 9007199254739761 -t "$THREADS"
# A start not aligned to 64 wheel indices (19999900000000000 = 10 mod 30):
# split_ranges rounds it down, and the primes of that head must not count.
check_start 20000000000000000 19999900000000000 -t 2
check_start 20000000000000000 19999900000000000 -t 1
# A starting prime whose wheel index is 63 mod 64 (239 -> 63, 2399 -> 639)
# must be in the first chunk; 240 with --start 239 is not an empty range.
check_start 1000000 239 -t 2
check_start 1000000 2399 -t 1
check_start 240 239
check_start 241 239
# The same case with a large N0 = 240j - 1 (prime), and with N = N0 + 1.
check_start 1000000099599 999999999599 -t "$THREADS"
check_start 240000000 239999999 -t 2


# --- 5: small limits, rejections and sizing rules (all instant) ---

# N < 2 and N < 7 (main's short paths) and a small regular N, counted and
# printed; the printed primes against the awk sieve.
check_tiny() {
    local n="$1" expected="$2" out c
    out=$("$BIN" "$n" 2>&1)
    c=$(echo "$out" | sed -nE 's/.*Done\. ([0-9]+) prime.*/\1/p')
    [ "$c" == "$expected" ] || { printf "FAIL tiny N=%-4s count=%s expected=%s\n" "$n" "$c" "$expected"; fail=1; return; }
    if ! "$BIN" "$n" --print 2>/dev/null | cmp -s - <(awk -v n="$n" '$1 <= n' "$REF"); then
        printf "FAIL tiny N=%-4s --print differs from the awk sieve\n" "$n"; fail=1; return
    fi
    printf "OK   tiny N=%-4s pi(N)=%-3s (count, --print)\n" "$n" "$expected"
}
check_tiny 0 0
check_tiny 1 0
check_tiny 2 1
check_tiny 6 3
check_tiny 7 4
check_tiny 30 10
check_tiny 100 25

# Arguments that must be rejected before anything is sieved.
expect_reject() {
    local label="$1"; shift
    if "$BIN" "$@" >/dev/null 2>&1; then
        printf "FAIL %-40s should be rejected\n" "$label"; fail=1
    else
        printf "OK   %-40s rejected\n" "$label"
    fi
}
expect_reject "--start = N"              1000000 --start 1000000
expect_reject "--start > N"              1000000 --start 2000000
expect_reject "N > MAX_LIMIT"            18446744073709551615
expect_reject "N = 1e20"                 1e20
expect_reject "N = 2.5 (not whole)"      2.5
expect_reject "no N"                     -t 2
expect_reject "second positional N"      1000 2000
expect_reject "-t -1"                    1000 -t -1
expect_reject "-s without a value"       1000 -s
expect_reject "unknown option"           1000 --bogus
expect_reject "unknown --tune key"       1000 --tune foo=1
expect_reject "--tune sparse=2/1"        1000 --tune sparse=2/1
expect_reject "--tune sparse=0"          1000 --tune sparse=0
expect_reject "--tune small=2/1"         1000 --tune small=2/1

# Segment sizing rules, read from the startup log of a short tail (instant):
# with --l1-bytes/--l2-bytes forced the decisions don't depend on the
# machine. What sysfs decides (the real L2 share, threads per core) is not
# checked here.
expect_log() {
    local label="$1" pattern="$2"; shift 2
    local out
    out=$("$BIN" "$@" 2>&1 >/dev/null)
    if echo "$out" | grep -qE -- "$pattern"; then
        printf "OK   %-40s %s\n" "$label" "$pattern"
    else
        printf "FAIL %-40s missing '%s'\n" "$label" "$pattern"
        echo "$out" | grep -E "^Starting|^  " | sed 's/^/     /'
        fail=1
    fi
}
# An N or a --start past 64 bits names the largest N, not the 64-bit bound.
MAXN="at most 18446744004990074879"
expect_log "N = 1e20: names the largest N"         "N too large: 1e20 \($MAXN"        1e20
expect_log "N = 2^64: names the largest N"         "N too large: 18446744073709551616 \($MAXN" 18446744073709551616
expect_log "N = largest + 1: names the largest N"  "N too large: 18446744004990074880 \($MAXN" 18446744004990074880
expect_log "--start 1e20: names the largest N"     "start too large: 1e20 .*$MAXN"  1e15 --start 1e20
# The widest segment the tiers support is 16 MiB: -s above it is rejected,
# so are --l1-bytes/--l2-bytes above 1 GiB, and an automatic segment wider
# than 16 MiB is cut down to it (and counts right). -s at the maximum, with
# sparse primes (1.4e8^2 < 2e16), counts right.
expect_log "-s 1e9"                                 "-s too large: 1e9 \(at most 503316480"           1000 -s 1e9
expect_log "--l1-bytes 1e18"                        "--l1-bytes too large: 1e18 \(at most 1073741824" 1000 --l1-bytes 1e18
expect_log "--l2-bytes 2g"                          "--l2-bytes too large: 2g"                        1000 --l2-bytes 2g
expect_log "1 GiB caches: 16 MiB segment"           "16384 KiB instead of .*the widest the tiers support" 1e10 --start 9999000000 --l1-bytes 1g --l2-bytes 1g
check_start 10000000000 9999000000 -t 2 --l1-bytes 1g --l2-bytes 1g
check_start 20000000000000000 19999900000000000 -t 2 -s 503316480
# Memory budget (--max-mem): at 1e15 each thread takes ~33 MB (1.95M base
# primes x 8 B + 16 MiB) and ~66 MB are shared, so 150m leaves 2 threads of
# 4, and 50m not even one (it warns and runs on 1). Fewer threads don't
# change the count.
expect_log "--max-mem: fewer threads"         "memory: 2 threads instead of 4"   1e15 --start 999999999990000 -t 4 --max-mem 150m
expect_log "--max-mem: not even one thread"   "WARNING: .*may not fit"           1e15 --start 999999999990000 -t 4 --max-mem 50m
check_start 1000000000000000 999999999990000 -t 4 --max-mem 150m
T13="10000000000000 --start 9999999000000 -t 2"
T15="1000000000000000 --start 999999999000000 -t 2"
# base 4 MiB from an 8 MiB L2, capped to 32 x 4 KiB = 128 KiB (3932160 numbers)
expect_log "cap 32 x L1d (lying sysfs)"       "cap: 32 x L1d"                   $T13 --l1-bytes 4096 --l2-bytes 8388608
expect_log "cap: 128 KiB segment"             "segment=3932160,"                $T13 --l1-bytes 4096 --l2-bytes 8388608
# 1 MiB base from a 2 MiB L2, doubled in the sparse regime, back to the L2 (1 MiB) by the ceiling
expect_log "ceiling: L2 per thread (sparse)"  "ceiling: the L2 per thread"      $T15 --l1-bytes 32768 --l2-bytes 2097152
expect_log "ceiling: 1 MiB segment"           "segment=31457280,"               $T15 --l1-bytes 32768 --l2-bytes 2097152
# an explicit 1.5 MiB -s rounded down to the power of 2 the sparse tier needs
expect_log "-s rounded to a power of 2"       "a power of 2 for the sparse tier" $T15 -s 47185920
expect_log "-s rounded: 1 MiB"                "segment=31457280,"               $T15 -s 47185920
expect_log "-s kept without a sparse tier"    "segment=47185920,"               $T13 -s 47185920
expect_log "--tune sparse in the log"         "sparse cutoff: 1/2 of the segment \(--tune sparse\)" $T15 --tune sparse=1/2
expect_log "--tune medium_nta forced"         "medium-tier prefetchnta: no \(forced" $T13 --tune medium_nta=0
# med64 = the whole segment on a 256 KiB L2 (tuning.hpp's small-L2 rule), 1/6 on 512 KiB; --tune med64 overrides.
# Few base primes (1e10: 9,592 <= 20,000) and one thread per core: the base is half the whole-L2
# width, on any L2 (128 KiB from 256 KiB; 768 KiB from the 1.5 MiB that 32 x 48 KiB caps a 2 MiB
# L2 to); with more base primes (1e11 tail: 27,293; 1e12 tail: 78,498) the whole width, 1.5 MiB.
expect_log "half L2: small L2, few primes"    "segment: half the whole-L2 width \(one thread per core, 9,592 base primes <= 20,000\)" 10000000000 -t 1 --l1-bytes 32768 --l2-bytes 262144
expect_log "half L2: 128 KiB segment"         "segment=3932160," 10000000000 -t 1 --l1-bytes 32768 --l2-bytes 262144
expect_log "half L2: large L2, few primes"    "segment=23592960," 10000000000 -t 1 --l1-bytes 49152 --l2-bytes 2097152
expect_log "whole L2: 27,293 base primes"     "segment: whole L2 per core" 100000000000 --start 99999000000 -t 1 --l1-bytes 49152 --l2-bytes 2097152
expect_log "whole L2: large L2, many primes"  "segment: whole L2 per core" 1000000000000 --start 999999000000 -t 1 --l1-bytes 49152 --l2-bytes 2097152
expect_log "whole L2: 1.5 MiB segment"        "segment=47185920," 1000000000000 --start 999999000000 -t 1 --l1-bytes 49152 --l2-bytes 2097152
expect_log "whole-segment med64, 256 KiB L2"  "med64 cutoff: the whole segment \(L2 of 256 KiB or less\)" $T13 --l1-bytes 32768 --l2-bytes 262144
expect_log "whole-segment med64: population"  "med64, 0 medium" $T13 --l1-bytes 32768 --l2-bytes 262144
expect_log "med64 1/6 on a 512 KiB L2"        "^Starting.*[1-9][0-9]* medium" $T13 --l1-bytes 32768 --l2-bytes 524288
# small = the whole sub-block (tuning.hpp): the 16 KiB sub-block of --l1-bytes 32768 --tune
# subblock=1/2 takes the 1,862 primes from 167 to 16,384, --tune small=1/4 the 526 below 4K; one
# thread per core makes the sub-block the whole 32 KiB L1d, 3,474 primes.
expect_log "small: the whole sub-block"       "^Starting.* 1862 small base primes" $T13 --l1-bytes 32768 --l2-bytes 524288 --tune subblock=1/2
expect_log "--tune small takes a/b of it"     "^Starting.* 526 small base primes" $T13 --l1-bytes 32768 --l2-bytes 524288 --tune subblock=1/2 --tune small=1/4
expect_log "--tune small: logged"             "small cutoff: 1/4 of the sub-block \(--tune small\)" $T13 --l1-bytes 32768 --l2-bytes 524288 --tune small=1/4
expect_log "small: the whole L1d, one per core" "^Starting.* 3474 small base primes" $T13 --l1-bytes 32768 --l2-bytes 524288

# The L3 gate (tuning.hpp): 1/4 from 4 MiB of L3 per active thread, also
# below the sparse regime when an octave of base primes lands in the sparse
# tier. Needs the machine's own L3 (sysfs; on Windows, MSYS2's /proc/cpuinfo
# "cache size", the last level), so only where it is >= 4 MiB: at -t 1 the
# whole L3 is one thread's. L1 and L2 are forced, so the segment (256 KiB)
# doesn't depend on the machine: with its own L2 the segment can be wide
# enough (1 MiB on a 3 MiB-L2 Arrow Lake) that no octave reaches the
# sparse tier at 1e13, and the gate rightly changes nothing.
L3_KB=$(cat /sys/devices/system/cpu/cpu0/cache/index3/size 2>/dev/null | tr -d 'K')
L3_LEVEL=$(cat /sys/devices/system/cpu/cpu0/cache/index3/level 2>/dev/null)
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*)
    L3_KB=$(awk -F': *' '/^cache size/ {split($2, a, " "); print a[1]; exit}' /proc/cpuinfo 2>/dev/null)
    L3_LEVEL=3 ;;
esac
if [ -n "$L3_KB" ] && [ "$L3_LEVEL" = "3" ] && [ "$L3_KB" -ge 4096 ]; then
    expect_log "1/4 cutoff by L3 per active thread (-t 1)" "sparse cutoff: 1/4 of the segment \(L3 per active thread >= 4 MiB\)" 10000000000000 --start 9999999000000 -t 1 --l1-bytes 32768 --l2-bytes 262144
    # A 384 KiB segment (3.1M wheel indices, the whole forced L2 with one thread per core):
    # 1/4 of it is below sqrt(1e12) = 1e6 but less than an octave below, so the margin keeps
    # the sparse tier away (--tune sparse=1/4 would put 35,108 primes in it). Fixed sizes: a
    # 256 KiB L2 leaves a 128 KiB segment, where a whole octave does land.
    expect_log "no sparse tier at 1e12 (-t 1, one-octave margin)" "^Starting 1 threads.* 0 sparse" 1000000000000 --start 999999000000 -t 1 --l1-bytes 32768 --l2-bytes 393216
else
    echo "SKIP 1/4 cutoff by L3 per active thread (cpu0's L3 undetected or < 4 MiB)"
fi

# --- 6: ranges (--start), printed, and the real sparse regime ---
# Every printed range of [s, 2e6] must be exactly the awk sieve's tail.
for s6 in 2 7 239 1000000 1999993; do
    exp6="$WORKDIR/exp6.txt"
    awk -v s="$s6" '$1 >= s' "$REF" > "$exp6"
    n6=$(wc -l < "$exp6" | tr -d ' ')
    if "$BIN" 2000000 --start "$s6" -t 3 --print 2>/dev/null | cmp -s - "$exp6"; then
        printf "OK   range %-46s %s primes\n" "[$s6, 2e6] --print" "$n6"
    else
        printf "FAIL range %-46s %s\n" "[$s6, 2e6] --print" "differs from the awk sieve's tail"
        fail=1
    fi
done
# The last 1e8 below 1e15 (1.8M base primes, this machine's automatic
# cutoff) and a narrow window, where almost no base prime has a multiple and
# those that don't are not filed into the ring (set_range_end).
check_start 1000000000000000 999999900000000 -t 2
check_start 1000000000000000 999999999990000 -t 3
check_start 1000000000000000 999999999990000 -t 1
# The last 1e7 below 1e15 printed: lines, order and positions against
# primecount (line i is the (pi(S6 - 1) + i)-th prime).
N6=1000000000000000; S6=999999990000000
pi_before=$("$PRIMECOUNT" $((S6 - 1)))
check_print_stream $(( $("$PRIMECOUNT" "$N6") - pi_before )) 5 "$pi_before" "--print [1e15 - 1e7, 1e15]" \
    < <("$BIN" "$N6" --start "$S6" -t "$THREADS" --print 2>/dev/null)

# --- 7: count, the other program, against primecount ---
# Every N up to 100; the cubes and squares of primes and their neighbours,
# where N^(1/3) or N^(1/2) crosses a prime (a cube p^3 must fall in the
# inclusion-exclusion, not in the pairs); then larger N, where pi(N/p) is
# solved again by the formula, both ways of computing phi.
if [ ! -x "$COUNT" ]; then
    echo "FAIL count: $COUNT not built (make builds it with eratostenes)"
    fail=1
else
    ns7=$(seq 0 100)
    for p in 2 3 5 7 11 13 17 19 23 29 31 37 41 43 47 53 59 61 67 71 73 79 83 89 97; do
        ns7="$ns7 $((p * p - 1)) $((p * p)) $((p * p + 1)) $((p * p * p - 1)) $((p * p * p)) $((p * p * p + 1))"
    done
    bad7=0
    for n in $ns7; do
        expected=$("$PRIMECOUNT" "$n")
        for t in 1 "$THREADS"; do
            for mode in "" --lmo --legendre; do
                actual=$("$COUNT" "$n" -t "$t" $mode 2>/dev/null)
                if [ "$actual" != "$expected" ]; then
                    printf "FAIL count N=%s -t %s %s: expected=%s got=%s\n" "$n" "$t" "$mode" "$expected" "${actual:-<no output>}"
                    bad7=1
                fi
            done
        done
    done
    if [ "$bad7" -eq 0 ]; then
        printf "OK   %-40s %s values, -t 1 and -t %s, Gourdon, --lmo and --legendre\n" "count, small N" "$(echo $ns7 | wc -w)" "$THREADS"
    else
        fail=1
    fi
    # The default (Gourdon's algorithm) on one thread and on all, also with
    # the smallest segment (D's hyperbola queries and events cut by many
    # segment edges) and away from its default alpha; its 128-bit arithmetic
    # (--int128, the same path 2^64 takes); phi by LMO and P2 by
    # one sieve pass (--lmo), also with its smallest segment; the whole
    # Legendre tree (--legendre); group by group (--groups, linear in N: only
    # the smaller N); P2 by recursion (--p2-rec).
    for spec in "1000000000" "12345678901" "100000000000" "1000000000000" "10000000000000" "10000000000000 --seg 1" \
                "100000000000000" "100000000000000 --alpha 2" "1000000000000000 --alpha 30" "1000000000000000 --seg 1" \
                "12345678901 --int128" "1000000000000 --int128" "100000000000000 --int128" \
                "12345678901 --lmo" "1000000000000 --lmo" "10000000000000 --lmo" "12345678901 --lmo --seg 1" \
                "1000000000000 --lmo --alpha 10" "1000000000000 --legendre" "1000000000 --groups" "12345678901 --groups" \
                "12345678901 --p2-rec" "1000000000000 --legendre --p2-rec"; do
        read -r n mode <<< "$spec"
        expected=$("$PRIMECOUNT" "$n")
        for t in 1 "$THREADS"; do
            actual=$("$COUNT" "$n" -t "$t" $mode 2>/dev/null)
            if [ "$actual" == "$expected" ]; then
                printf "OK   %-40s pi(N)=%s\n" "count N=$n -t $t $mode" "$actual"
            else
                printf "FAIL %-40s expected=%s got=%s\n" "count N=$n -t $t $mode" "$expected" "${actual:-<no output>}"
                fail=1
            fi
        done
    done
fi

if [ "$fail" -eq 0 ]; then
    echo "All tests OK."
else
    echo "Some test failed." >&2
fi
exit "$fail"
