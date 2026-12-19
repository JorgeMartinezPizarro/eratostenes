#!/bin/bash
# Interleaved A/B of two eratostenes runs on the tail of one or more N (the
# last WIDTH numbers below each): A B A B ... REPS times per N, then B against
# A. A and B are each a binary plus CLI options (see eratostenes --help: -s,
# --tune key=value, --l1-bytes, ...), so this compares two builds, two
# configurations, or both. Where perf works it measures perf stat's cycles:u
# and instructions:u (what docs/RESEARCH.md trusts over wall time on a busy
# machine) next to the sieve's own `total:` wall time; elsewhere wall time
# only. The interleaving cancels a slow drift of the host, the per-run rows
# show a fast one. Each N gets one row per pair (A, B and B against A for
# every metric) and the comparisons; a summary closes the run, one line per
# N and the geometric mean of B/A. Green: B lower (faster); red: B higher.
#
# Two configurations of the current build:
#   B="--tune sparse=1/2" make benchmark-ab
#   A="--tune sparse=1/1" B="--tune sparse=1/2" REPS=5 make benchmark-ab
# An ERA_* flag build (sparse_tier.hpp) against the default one:
#   make variant DEFS=-DERA_ACT_IDX=0; BIN_B=./eratostenes_variant make benchmark-ab
# Another commit, built in a worktree so src/ stays untouched:
#   git worktree add -f /tmp/era_A <commit> && make -C /tmp/era_A -B eratostenes
#   BIN_A=/tmp/era_A/eratostenes NS="1e15 1e17" make benchmark-ab
#   git worktree remove --force /tmp/era_A    # when done
#
# Env: BIN_A and BIN_B (default ./eratostenes both), A and B (each
#      side's options, default none: the automatic configuration), NS (one or
#      more N, default 1e13; N works too), WIDTH (default 1e10), THREADS
#      (default nproc), REPS (default 3), EVENTS (default
#      cycles:u,instructions:u, at most two), PERF=0 (wall time even where
#      perf works), WARMUP (seconds of sieving before the first pair,
#      default 30; 0 = none; see warm_up in scripts/lib.sh), NO_COLOR /
#      FORCE_COLOR (colors off / on; by default on a terminal only)
set -uo pipefail
cd "$(dirname "$0")/.."

BIN=./eratostenes
# Windows (MSYS2): name the .exe, or a leftover Linux build called
# `eratostenes` in the same folder would be taken (and can't run there).
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) BIN=./eratostenes.exe ;; esac
BIN_A="${BIN_A:-$BIN}"
BIN_B="${BIN_B:-$BIN}"
A_CFG="${A:-}"
B_CFG="${B:-}"
NS="${NS:-${N:-1e13}}"
WIDTH_IN="${WIDTH:-1e10}"
THREADS="${THREADS:-$(nproc)}"
REPS="${REPS:-3}"
EVENTS="${EVENTS:-cycles:u,instructions:u}"
WARMUP="${WARMUP:-30}"

if [ "$BIN_A" = "$BIN_B" ] && [ "$A_CFG" = "$B_CFG" ]; then
    echo "A and B are the same run: give B (options, e.g. B=\"--tune sparse=1/2\") or BIN_A/BIN_B (another binary)" >&2
    exit 1
fi
for b in "$BIN_A" "$BIN_B"; do
    if [ ! -x "$b" ]; then
        make -s "$b" || { echo "$b not found and make can't build it (build it first: make)." >&2; exit 1; }
    fi
done

source scripts/lib.sh # to_dec, dec_sub, dec_mod, warm_up
WIDTH=$(to_dec "$WIDTH_IN")

# perf usable with these events on this machine: every event counted. On a
# hybrid CPU each event comes once per core type (cpu_core/cycles/u,
# cpu_atom/cycles/u), the one that ran nothing "<not counted>"; run_one
# adds them up.
HAVE_PERF=0
if [ "${PERF:-1}" != 0 ] && command -v perf >/dev/null 2>&1 &&
   perf stat -x, -e "$EVENTS" true 2>&1 | awk -F, 'NF > 2 { if ($1 ~ /^[0-9][0-9.]*$/) n++; else if ($1 !~ /not counted/) bad = 1 } END { exit !(n > 0 && !bad) }'; then
    HAVE_PERF=1
fi
E1=${EVENTS%%,*}
E2=""; [ "$E1" != "$EVENTS" ] && E2=${EVENTS#*,}

# Colors as in src/colors.hpp: on a terminal unless NO_COLOR is set;
# FORCE_COLOR turns them on anyway. Green: B lower (faster); red: B higher.
if [ -z "${NO_COLOR:-}" ] && { [ -t 1 ] || [ "${FORCE_COLOR:-0}" != 0 ]; }; then
    C_RESET=$'\033[0m' C_BOLD=$'\033[1m' C_DIM=$'\033[2m' C_LABEL=$'\033[36m'
    C_HEAD=$'\033[1;33m' C_GOOD=$'\033[32m' C_BAD=$'\033[31m' C_WARN=$'\033[33m'
else
    C_RESET="" C_BOLD="" C_DIM="" C_LABEL="" C_HEAD="" C_GOOD="" C_BAD="" C_WARN=""
fi

bash scripts/machine_info.sh "$THREADS" "last ${WIDTH_IN} below each N, A/B x$REPS, $( [ $HAVE_PERF = 1 ] && echo "perf stat $EVENTS + wall" || echo "wall time only" )"
echo "${C_LABEL}A:${C_RESET} $BIN_A ($(md5sum < "$BIN_A" | cut -c1-8)) ${A_CFG:-auto}"
echo "${C_LABEL}B:${C_RESET} $BIN_B ($(md5sum < "$BIN_B" | cut -c1-8)) ${B_CFG:-auto}"
[ $HAVE_PERF = 1 ] && echo "perf_event_paranoid: $(cat /proc/sys/kernel/perf_event_paranoid 2>/dev/null || echo ?)"
# The sum over core types moves with where the threads land (6-21% between
# runs of one binary on the i5-13500, against 0.6-3.8% in wall time).
HYBRID=0
if [ $HAVE_PERF = 1 ] && [ -d /sys/bus/event_source/devices/cpu_core ]; then
    HYBRID=1
    echo "hybrid CPU: the events add P- and E-core counts and move with thread placement; judge by wall time"
fi

# What each row shows: the events (in G) where perf works, then wall time (s).
# The summary judges by the first event, or by wall time without perf or on
# a hybrid CPU.
# RAM rides along as one more metric, so an A/B on memory gets the same
# medians, spreads and verdicts as one on cycles: what a knob costs in RAM
# is as much a result as what it saves in time.
if [ $HAVE_PERF = 1 ]; then
    METRICS=(e1); [ -n "$E2" ] && METRICS+=(e2); METRICS+=(wall rss)
else
    METRICS=(wall rss)
fi
declare -A MLABEL=([e1]="${E1%%:*}" [e2]="${E2%%:*}" [wall]=wall [rss]=RAM) \
           MUNIT=([e1]=G [e2]=G [wall]=s [rss]=MiB)
PRIMARY=wall; [ $HAVE_PERF = 1 ] && [ $HYBRID = 0 ] && PRIMARY=e1
UNITS=""; for m in "${METRICS[@]}"; do UNITS+="${MUNIT[$m]} "; done

# run_one BIN OPTIONS N START: sets m1 m2 (the events, "-" without perf),
# wall, rss (peak resident MiB), cnt and startup (the configuration lines of
# the startup log). The
# runs get NO_COLOR (through env, so it reaches the program and not just
# run_mem), so a FORCE_COLOR meant for this script doesn't put escape codes
# in the lines it parses.
run_one() {
    local bin=$1 cfg=$2 n=$3 start=$4 out vals
    if [ $HAVE_PERF = 1 ]; then
        # perf stat is the parent here; run_mem follows into the child, so
        # the memory reported is the binary's and not perf's.
        run_mem env NO_COLOR=1 perf stat -x, -e "$EVENTS" "$bin" "$n" --start "$start" -t "$THREADS" $cfg || { echo "$RUN_OUT" >&2; return 1; }
        out=$RUN_OUT
        # Each event's count, summed over the core types of a hybrid CPU.
        vals=$(echo "$out" | awk -F, -v e1="$E1" -v e2="$E2" '
            function norm(s) { sub(/^cpu_[a-z]+\//, "", s); sub(/\/[a-zA-Z]*$/, "", s); sub(/:[a-zA-Z]*$/, "", s); return s }
            NF > 2 && $1 ~ /^[0-9][0-9.]*$/ { v[norm($3)] += $1 }
            END { printf "%.0f %s\n", v[norm(e1)], e2 == "" ? "-" : sprintf("%.0f", v[norm(e2)]) }')
        read -r m1 m2 _ <<< "$vals"
    else
        run_mem env NO_COLOR=1 "$bin" "$n" --start "$start" -t "$THREADS" $cfg || { echo "$RUN_OUT" >&2; return 1; }
        out=$RUN_OUT
        m1=-; m2=-
    fi
    m2=${m2:--}
    rss=$(awk -v k="$PEAK_KB" 'BEGIN{printf "%.1f", k / 1024}')
    wall=$(echo "$out" | sed -nE 's/.*total: *([0-9.]+)s.*/\1/p')
    cnt=$(echo "$out" | sed -nE 's/.*Done\. ([0-9,]+) primes.*/\1/p' | tr -d ',')
    [ -n "$cnt" ] || { echo "$out" >&2; return 1; }
    startup=$(echo "$out" | grep -E '^Starting|^  (segment|sub-block|sparse cutoff|sparse ring|small cutoff|med64 cutoff|medium-tier prefetchnta)' \
        | sed -E 's/^Starting [0-9]+ threads, limit=[0-9]+, (segment=[0-9]+), wheel mod [0-9]+ \([0-9]+ primes\), ([0-9]+ small[^,]*\(sub-block [^)]*\))?.*/\1 \2/' \
        | sed 's/^ *//' | paste -sd ';' - | sed 's/;/; /g')
}

# stats "A values" "B values": A's and B's medians, B against A in % (median,
# mean), the sorted pairs B wins, the pairs, A's spread in %, and where B's
# runs fall: below (all under A's), above (all over) or overlap.
stats() {
    awk -v A="$1" -v B="$2" '
        function sort(arr, n,   i, t, j) { for (i = 2; i <= n; i++) { t = arr[i]; j = i - 1; while (j >= 1 && arr[j] > t) { arr[j+1] = arr[j]; j-- } arr[j+1] = t } }
        function median(arr, n) { return n % 2 ? arr[(n+1)/2] : (arr[n/2] + arr[n/2+1]) / 2 }
        BEGIN {
            na = split(A, a, " "); nb = split(B, b, " ")
            for (i = 1; i <= na; i++) sa += a[i]; for (i = 1; i <= nb; i++) sb += b[i]
            sort(a, na); sort(b, nb)
            ma = median(a, na); mb = median(b, nb)
            wins = 0; for (i = 1; i <= na && i <= nb; i++) if (b[i] < a[i]) wins++
            where = b[nb] < a[1] ? "below" : b[1] > a[na] ? "above" : "overlap"
            printf "%.6f %.6f %+.2f %+.2f %d %d %.1f %s\n", ma, mb, (mb - ma) / ma * 100,
                   (sb / nb - sa / na) / (sa / na) * 100, wins, na, (a[na] - a[1]) / a[1] * 100, where
        }'
}

# paint WIDTH TEXT [bold]: a signed % right-aligned in WIDTH, green when B is
# lower (faster), red when higher, plain when it rounds to 0.
paint() {
    local t c=""
    printf -v t "%*s" "$1" "$2"
    case $2 in
        [-+]0.0%|[-+]0.00%) ;;
        -*) c=$C_GOOD ;;
        +*) c=$C_BAD ;;
    esac
    [ -n "$c" ] && [ -n "${3:-}" ] && c=$C_BOLD$c
    printf "%s%s%s" "$c" "$t" "${c:+$C_RESET}"
}

# verdict WHERE [short]: where B's runs fall against A's, in words.
verdict() {
    case $1,${2:-} in
        below,short) echo "${C_GOOD}B faster, no overlap${C_RESET}" ;;
        above,short) echo "${C_BAD}B slower, no overlap${C_RESET}" ;;
        below,*) echo "${C_GOOD}every B run below every A run${C_RESET}" ;;
        above,*) echo "${C_BAD}every B run above every A run${C_RESET}" ;;
        *) echo "${C_WARN}runs overlap${C_RESET}" ;;
    esac
}

# rows_header, row REP "A values" "B values": one line per pair, each
# metric's A, B and B against A.
rows_header() {
    local m h1="      " h2
    h2=$(printf "  %4s" rep)
    for m in "${METRICS[@]}"; do
        h1+=$(printf "   %-29s" "${MLABEL[$m]} (${MUNIT[$m]})")
        h2+=$(printf "   %9s %9s %9s" A B "B vs A")
    done
    echo "${C_LABEL}$h1${C_RESET}"
    echo "${C_DIM}$h2${C_RESET}"
}
row() {
    awk -v r="$1" -v A="$2" -v B="$3" -v U="$UNITS" -v g="$C_GOOD" -v bad="$C_BAD" -v z="$C_RESET" '
        BEGIN {
            n = split(A, a, " "); split(B, b, " "); split(U, u, " ")
            printf "  %4s", r
            for (i = 1; i <= n; i++) {
                s = u[i] == "G" ? 1e9 : 1
                p = a[i] > 0 ? (b[i] - a[i]) / a[i] * 100 : 0
                c = p <= -0.05 ? g : p >= 0.05 ? bad : ""
                printf "   %9.3f %9.3f %s%+8.1f%%%s", a[i] / s, b[i] / s, c, p, c == "" ? "" : z
            }
            printf "\n"
        }'
}

# summary: the footer, one line per N, judged by PRIMARY, and the
# geometric mean of B/A over every N.
summary() {
    local plab=${MLABEL[$PRIMARY]} u=${MUNIT[$PRIMARY]} w i m mw line a_txt b_txt g
    (( ${#F_N[@]} > 0 )) || return 0
    w=$(( ${#plab} + 4 )); (( w < 11 )) && w=11
    echo
    echo "${C_HEAD}Summary${C_RESET}: B vs A, medians of $REPS pairs, judged by $plab ${C_DIM}(-: B lower = faster; +: B higher = slower)${C_RESET}"
    line=$(printf "%-8s %*s %*s %9s" N "$w" "A $plab" "$w" "B $plab" "B vs A")
    for m in "${METRICS[@]}"; do
        [ "$m" = "$PRIMARY" ] && continue
        mw=${#MLABEL[$m]}; (( mw < 8 )) && mw=8
        line+=$(printf "  %*s" "$mw" "${MLABEL[$m]}")
    done
    line+=$(printf "  %7s  %s" "B lower" verdict)
    echo "${C_DIM}$line${C_RESET}"
    for i in "${!F_N[@]}"; do
        a_txt=$(awk -v v="${F_A[$i]}" -v u="$u" 'BEGIN { printf "%.3f%s", u == "G" ? v / 1e9 : v, u }')
        b_txt=$(awk -v v="${F_B[$i]}" -v u="$u" 'BEGIN { printf "%.3f%s", u == "G" ? v / 1e9 : v, u }')
        printf "%-8s %*s %*s %s" "${F_N[$i]}" "$w" "$a_txt" "$w" "$b_txt" "$(paint 9 "${F_P[$i,$PRIMARY]}%" bold)"
        for m in "${METRICS[@]}"; do
            [ "$m" = "$PRIMARY" ] && continue
            mw=${#MLABEL[$m]}; (( mw < 8 )) && mw=8
            printf "  %s" "$(paint "$mw" "${F_P[$i,$m]}%")"
        done
        printf "  %7s  %s\n" "${F_WINS[$i]}" "$(verdict "${F_WHERE[$i]}" short)"
    done
    if (( ${#F_N[@]} > 1 )); then
        g=$(for i in "${!F_N[@]}"; do echo "${F_P[$i,$PRIMARY]}"; done |
            awk '{ s += log(1 + $1 / 100); n++ } END { printf "%+.2f", (exp(s / n) - 1) * 100 }')
        printf "%-8s %*s %*s %s  %s\n" "every N" "$w" "" "$w" "" "$(paint 9 "$g%" bold)" "${C_DIM}geometric mean of B/A${C_RESET}"
    fi
}

for N_IN in $NS; do to_dec "$N_IN" >/dev/null || exit 1; done # a typo stops here, not after the warm-up
warm_up "$BIN_A" "$THREADS" "$WARMUP"
F_N=(); F_A=(); F_B=(); F_WINS=(); F_WHERE=(); declare -A F_P=()
for N_IN in $NS; do
    N=$(to_dec "$N_IN")
    # N goes past 2^63 (bash's own arithmetic), so the start is decimal-string arithmetic.
    if ! diff=$(dec_sub "$N" "$WIDTH") || [ "$diff" = 0 ]; then
        echo "WIDTH=$WIDTH_IN doesn't fit below N=$N_IN" >&2; continue
    fi
    START=$(dec_sub "$diff" "$(dec_mod "$diff" 240)")
    echo
    echo "${C_HEAD}N = $N_IN${C_RESET}  ${C_DIM}--start $START${C_RESET}"
    declare -A AV=() BV=()
    ref=""
    for ((r = 1; r <= REPS; r++)); do
        ra=""; rb=""
        for side in A B; do
            if [ $side = A ]; then run_one "$BIN_A" "$A_CFG" "$N" "$START" || exit 1; cfg_a=$startup
            else run_one "$BIN_B" "$B_CFG" "$N" "$START" || exit 1; cfg_b=$startup; fi
            [ -n "$ref" ] || ref=$cnt
            if [ "$cnt" != "$ref" ]; then
                echo "  COUNT MISMATCH at $N_IN: $side run $r counted $cnt, the first run $ref" >&2; exit 1
            fi
            declare -A val=([e1]=$m1 [e2]=$m2 [wall]=$wall [rss]=$rss)
            for m in "${METRICS[@]}"; do
                if [ $side = A ]; then AV[$m]+="${val[$m]} "; ra+="${val[$m]} "
                else BV[$m]+="${val[$m]} "; rb+="${val[$m]} "; fi
            done
        done
        if [ $r -eq 1 ]; then
            if [ "$cfg_a" = "$cfg_b" ]; then echo "  ${C_LABEL}A, B:${C_RESET} $cfg_a"
            else echo "  ${C_LABEL}A:${C_RESET} $cfg_a"; echo "  ${C_LABEL}B:${C_RESET} $cfg_b"; fi
            rows_header
        fi
        row "$r" "$ra" "$rb"
    done
    echo "  ${C_DIM}count $ref in all $((2 * REPS)) runs${C_RESET}"
    i=${#F_N[@]}
    for m in "${METRICS[@]}"; do
        read -r ma mb pmed pmean wins n spread where <<< "$(stats "${AV[$m]}" "${BV[$m]}")"
        printf "  %-13s B vs A %s median, %s mean (B lower in %d/%d sorted pairs; A spread %s%%; %s)\n" \
            "${MLABEL[$m]}:" "$(paint 0 "$pmed%" bold)" "$(paint 0 "$pmean%")" "$wins" "$n" "$spread" "$(verdict "$where")"
        F_P[$i,$m]=$pmed
        if [ "$m" = "$PRIMARY" ]; then F_A+=("$ma"); F_B+=("$mb"); F_WINS+=("$wins/$n"); F_WHERE+=("$where"); fi
    done
    F_N+=("$N_IN")
done
summary
