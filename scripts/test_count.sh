#!/bin/bash
# count (src/count/count.cpp) term by term, on the paths that by default only
# run at large N. Every variant below is built from the same source and run
# on every case; for each case:
#   - pi(N) equals primecount's;
#   - each term (Sigma, Phi0, A + C, B, D) is the same in every variant and
#     thread count: a term is one number however it is computed, so a variant
#     that differs names the path that is wrong;
#   - B, Phi0 and Sigma equal primecount's (--B, --Phi0, --Sigma -s) at the
#     same alpha, when its y is count's. primecount splits A + C and D
#     differently (the same sum), so those two are checked by the variants.
# The variants, as the build allows (by -march=native's macros):
#   default    -march=native
#   nowalk     no walk by vectors (LMO_VWALK_SET=0), where it is on
#   avx2       AVX2 only, on an AVX-512 machine
#   avx2walk   AVX2 with the walk by vectors, as on a hybrid's P-cores
#   hybrid     a hybrid's D (LMO_SEG_MIX_SET): the odd chunks as an E-core
#              cluster's (32 KiB segments, no walk), the others as a P-core's
#              (the walk with AVX2, leaves by scalar division as with AVX-VNNI)
#   scalar     no AVX2 or AVX-512
#   nohyp      no hyperbola in D (LMO_HYPERBOLA=0)
#   kernels    the other kernels: events by E(t), the pre-pass by pi(X / p)
#              quotients, leaves by divq (A + C's by Counter::upto stops at
#              the count index's windows, from N ~1.15e18, so it is left out)
#   small      every size threshold lowered, so the paths of ~1e20-1e24 run
#              here: the hyperbola and A + C past 2^36 by div_fp (2^64), the
#              big reciprocals past 2^24 (2^60), the count index's windows
#              past 480 (2^30), the mu/lpf cap at 16383, NBASE past y = 65535
#              (2^31 - 1, with --int128) and its narrow walk up to 2^16 numbers
#              (2^32), small A + C segments, tiers by 2, blocks of 16 words,
#              masks below 32 and direct crossing from 64, segments to 256 KiB
#              (32 KiB in the odd chunks, as hybrid)
# What no threshold fakes: a quotient path past 2^64 runs here with X's high
# word 0; X truly past 2^64 needs N from ~4e22 (D's hyperbola) or ~6e23
# (A + C). Run those by CASES on a machine with the memory (see below).
#
# Usage: bash scripts/test_count.sh   (or: make test-count)
# Env overrides:
#   CASES     ";"-separated cases, each "N [count options]" (default: the
#             list below, ~1e12-1e19); DEEP=1 adds 1e20-1e21
#   VARIANTS  space-separated subset of the variants above (default: all the
#             build allows)
#   THREADS   count's and primecount's thread count (default: nproc); the
#             cases marked "-t 1" also run on one thread
#   TERMS     0 skips primecount's B, Phi0 and Sigma (default: 1)
#   DIR       where the variants are built (default: obj/test-count)
# Example, the server's 1e23 and 1e24 (~1 h and ~4 h per variant):
#   CASES="1e23; 1e24" VARIANTS="default nowalk" TERMS=0 make test-count
set -uo pipefail
cd "$(dirname "$0")/.."
source scripts/lib.sh

CXX=${CXX:-g++}
THREADS=${THREADS:-$(nproc)}
PRIMECOUNT=${PRIMECOUNT:-primecount}
TERMS=${TERMS:-1}
EXTRA=${EXTRA:-} # extra compiler flags for every variant, e.g. -DLM_B_SET=5
DIR=${DIR:-obj/test-count}
EXE=
STATIC=
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) EXE=.exe; STATIC=-static ;; esac

if ! command -v "$PRIMECOUNT" >/dev/null 2>&1; then
    echo "Error: '$PRIMECOUNT' not found (package primecount-bin)" >&2
    exit 1
fi

# pi(10^k) for k = 19..24 (OEIS A006880): primecount takes from minutes to
# hours there. Every other N asks primecount.
known_pi() {
    case "$1" in
        10000000000000000000) echo 234057667276344607 ;;
        100000000000000000000) echo 2220819602560918840 ;;
        1000000000000000000000) echo 21127269486018731928 ;;
        10000000000000000000000) echo 201467286689315906290 ;;
        100000000000000000000000) echo 1925320391606803968923 ;;
        1000000000000000000000000) echo 18435599767349200867866 ;;
        *) return 1 ;;
    esac
}

# Cases: "N [count options]"; "-t 1" among the options also runs the case on
# one thread (and on THREADS).
# y near sqrt(N) costs most (A + C): on the dev PC (i5-11400F, 12 threads, 8
# variants) the default list takes ~6 min with the builds, DEEP's
# 1e18-1e19 large alphas 3-13 min each.
DEFAULT_CASES="1e12 -t 1; 1e14 --seg 1 -t 1; 1e15; 1e16 --alpha 3; 1e16 --alpha 400; 12345678901234567 --alpha 25 -t 1;
1e17 --int128 -t 1; 1e17 --int128 --alpha 300; 1e18; 1e19 --int128"
[ "${DEEP:-0}" = 1 ] && DEFAULT_CASES="$DEFAULT_CASES; 1e18 --alpha 900; 1e18 --int128 --alpha 900;
1e19 --int128 --alpha 1400; 1e20; 1e20 --alpha 900; 1e21"
CASES=${CASES:-$DEFAULT_CASES}

MACROS=$(echo | "$CXX" -march=native -dM -E -x c++ - 2>/dev/null)
has() { grep -q "#define $1 " <<< "$MACROS"; }
declare -A FLAGS
ALL="default"
FLAGS[default]=""
if has __AVX512VPOPCNTDQ__ || { has __AVX2__ && has __AVXVNNI__; }; then
    ALL="$ALL nowalk"; FLAGS[nowalk]="-DLMO_VWALK_SET=0"
fi
if has __AVX512F__ && has __AVX2__; then
    ALL="$ALL avx2"; FLAGS[avx2]="-mno-avx512f"
fi
if has __AVX2__; then
    ALL="$ALL avx2walk hybrid scalar"
    FLAGS[avx2walk]="-mno-avx512f -DLMO_VWALK_SET=1"
    FLAGS[hybrid]="-mno-avx512f -DLMO_VWALK_SET=2 -DLMO_VLEAF_SET=0 -DLMO_SEG_MIX_SET=1"
    FLAGS[scalar]="-mno-avx512f -mno-avx2"
else
    ALL="$ALL hybrid"
    FLAGS[hybrid]="-DLMO_SEG_MIX_SET=1"
fi
ALL="$ALL nohyp kernels small"
FLAGS[nohyp]="-DLMO_HYPERBOLA=0"
FLAGS[kernels]="-DLMO_HYP_EV_SET=0 -DLMO_HYP_DESC_SET=0 -DLMO_FPDIV_SET=0"
FLAGS[small]="-DLMO_HYP_WIDE_BITS_SET=36 -DAC_WIDE_BITS_SET=36 -DRECIP_BITS_SET=24 -DPI_INDEX_MIN_SET=480
 -DPI_WINDOW_WORDS_SET=2048 -DLM_CAP_SET=16383 -DLMO_NBASE_FROM_SET=65535 -DLMO_LEAF_SPAN_BITS_SET=16
 -DAC_SEG_WORDS_SET=64 -DAC_SEG_MIN_WORDS_SET=1 -DLMO_TIER_STEP_SET=2 -DLMO_BLOCK_WORDS_SET=16
 -DLMO_MASK_Q_SET=32 -DLMO_DIRECT_Q_SET=64 -DLMO_SEG_MAX_KIB_SET=256 -DLMO_SEG_MIX_SET=1"
VARIANTS=${VARIANTS:-$ALL}
for v in $VARIANTS; do
    if [ -z "${FLAGS[$v]+x}" ]; then
        echo "Error: unknown or unavailable variant '$v' (this build: $ALL)" >&2
        exit 1
    fi
done

# The variants, built side by side.
mkdir -p "$DIR"
echo "Building: $VARIANTS"
pids=()
for v in $VARIANTS; do
    # shellcheck disable=SC2086
    "$CXX" -std=c++20 -O3 -march=native -pthread $STATIC $EXTRA ${FLAGS[$v]} -Isrc src/count/count.cpp \
        -o "$DIR/count_$v$EXE" 2> "$DIR/build_$v.log" &
    pids+=($!)
done
built=1
i=0
for v in $VARIANTS; do
    if ! wait "${pids[$i]}"; then
        echo "FAIL build $v (${FLAGS[$v]}):"; cat "$DIR/build_$v.log"
        built=0
    fi
    i=$((i + 1))
done
[ "$built" = 1 ] || exit 1

# "A+C=... B=... D=... Phi0=... Sigma=..." from count's report (stderr).
terms_of() {
    awk '/^ +(Sigma|Phi0|A \+ C|B|D) +=/ {
        n = $0; sub(/^ +/, "", n); sub(/ +=.*/, "", n); gsub(/ /, "", n)
        v = $0; sub(/^[^=]*= */, "", v); sub(/[: ].*/, "", v); gsub(/,/, "", v)
        t[n] = v
    } END { printf "A+C=%s B=%s D=%s Phi0=%s Sigma=%s", t["A+C"], t["B"], t["D"], t["Phi0"], t["Sigma"] }' "$1"
}
term() { tr ' ' '\n' <<< "$1" | sed -n "s/^$2=//p"; }

fail=0
IFS=';' read -ra case_list <<< "$(tr '\n' ' ' <<< "$CASES")"
for spec in "${case_list[@]}"; do
    read -ra words <<< "$spec"
    [ "${#words[@]}" -gt 0 ] || continue
    n=$(to_dec "${words[0]}") || { fail=1; continue; }
    opts=()
    tlist="$THREADS"
    for ((k = 1; k < ${#words[@]}; k++)); do
        if [ "${words[$k]}" = "-t" ] && [ "${words[$((k + 1))]:-}" = 1 ]; then
            [ "$THREADS" != 1 ] && tlist="$THREADS 1"
            k=$((k + 1))
        else
            opts+=("${words[$k]}")
        fi
    done
    label="${words[0]}${opts[*]:+ ${opts[*]}}"
    t0=$(date +%s)
    expected=$(known_pi "$n" || "$PRIMECOUNT" "$n" -t "$THREADS")
    ref=""; ref_from=""; y=""; c3=""; alpha=""; bad=()
    runs=0
    for v in $VARIANTS; do
        for t in $tlist; do
            err="$DIR/run.err"
            pi=$("$DIR/count_$v$EXE" "$n" -t "$t" "${opts[@]}" 2> "$err" | tail -1)
            runs=$((runs + 1))
            if [ "$pi" != "$expected" ]; then
                bad+=("$v -t $t: pi=${pi:-<none: $(grep -m1 -i error "$err")>}")
            fi
            terms=$(terms_of "$err")
            if [ -z "$ref" ]; then
                ref="$terms"; ref_from="$v -t $t"
                read -r c3 y <<< "$(sed -n 's/.*N^(1\/3) = \([0-9,]*\),.*; y = \([0-9,]*\) (alpha.*/\1 \2/p' "$err" | tr -d ,)"
                # primecount's y is alpha (cut to 3 decimals) times the integer cube
                # root, rounded down: the alpha k / 1000 that gives count's y, if any
                # (count's default alpha at an N off the powers of 10 has more digits).
                [ -n "$c3" ] && alpha=$(awk -v y="$y" -v c="$c3" 'BEGIN {
                    k = int(1000 * y / c)
                    while (k * c < 1000 * y) k++
                    while (k > 0 && (k - 1) * c >= 1000 * y) k--
                    if (k * c < 1000 * (y + 1)) printf "%.3f", k / 1000 }')
            elif [ "$terms" != "$ref" ]; then
                diff=""
                for name in A+C B D Phi0 Sigma; do
                    [ "$(term "$terms" "$name")" = "$(term "$ref" "$name")" ] || diff="$diff $name"
                done
                bad+=("$v -t $t:$diff differ from $ref_from's: $terms")
            fi
        done
    done
    tnote=""
    if [ "$TERMS" = 1 ] && [ -z "$alpha" ]; then
        tnote=", terms not checked (no alpha to 3 decimals gives count's y ${y:-?})"
    elif [ "$TERMS" = 1 ]; then
        pc=$("$PRIMECOUNT" "$n" --B -a "$alpha" -s -t "$THREADS" 2>&1)
        pcy=$(sed -n 's/^y = //p' <<< "$pc")
        if [ "$pcy" = "$y" ]; then
            for name in B Phi0 Sigma; do
                [ "$name" = B ] || pc=$("$PRIMECOUNT" "$n" --"$name" -a "$alpha" -s -t "$THREADS" 2>&1)
                got=$(sed -n "s/^$name = //p" <<< "$pc")
                [ "$got" = "$(term "$ref" "$name")" ] || bad+=("$name: count $(term "$ref" "$name"), primecount $got")
            done
            tnote=", B/Phi0/Sigma = primecount's"
        else
            tnote=", terms not checked (primecount's y $pcy, count's $y)"
        fi
    fi
    secs=$(( $(date +%s) - t0 ))
    if [ "${#bad[@]}" -eq 0 ]; then
        printf "OK   %-36s pi=%s, terms equal in %d runs%s (%ds)\n" "$label" "$expected" "$runs" "$tnote" "$secs"
    else
        printf "FAIL %-36s expected pi=%s (%ds)\n" "$label" "$expected" "$secs"
        printf "       %s: %s\n" "$ref_from" "$ref"
        for b in "${bad[@]}"; do printf "       %s\n" "$b"; done
        fail=1
    fi
done

if [ "$fail" -eq 0 ]; then
    echo "All count tests OK."
else
    echo "Some count test failed." >&2
fi
exit "$fail"
