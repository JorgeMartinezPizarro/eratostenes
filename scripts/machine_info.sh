#!/bin/bash
# Two-line machine identity printed above the benchmark tables
# (benchmark.sh, benchmark_tails.sh, benchmark_count.sh), so a pasted table
# says where it was measured: CPU model, threads, caches, RAM, the reference
# program's version (MACHINE_REF, default primesieve; primecount for
# benchmark_count.sh), commit and date; the scripts add the clock measured
# during the round to NOTE.
# Ratios from different CPUs or primesieve versions aren't comparable, and a
# cloud VM can land on a different CPU from one session to the next.
# Usage: scripts/machine_info.sh THREADS [NOTE]
cd "$(dirname "$0")/.."

cpu=$(lscpu 2>/dev/null | sed -nE 's/^Model name: *//p' | head -1)
caches=$(lscpu 2>/dev/null | sed -nE 's/^(L1d|L2|L3)( cache)?: *(.*)$/\1 \3/p' | paste -sd ';' - | sed 's/;/; /g')
tpc=$(lscpu 2>/dev/null | sed -nE 's/^Thread\(s\) per core: *//p')
# No lscpu (MSYS2 on Windows): the model, threads per core and the
# last-level cache from /proc/cpuinfo, which MSYS2 emulates.
if [ -z "$cpu" ] && [ -r /proc/cpuinfo ]; then
    cpu=$(sed -nE 's/^model name\s*: *//p' /proc/cpuinfo | head -1)
    # Threads per core from Windows' own count of cores: MSYS2's "cpu cores"
    # said 2 per core on the Core Ultra 7 255HX, which has no SMT. Rounded
    # up, like lscpu's maximum on a hybrid with SMT on the P-cores only.
    tpc=$(powershell.exe -NoProfile -Command '$p = Get-CimInstance Win32_Processor; [math]::Ceiling(($p | Measure-Object NumberOfLogicalProcessors -Sum).Sum / ($p | Measure-Object NumberOfCores -Sum).Sum)' 2>/dev/null | tr -d '\r')
    [[ "$tpc" =~ ^[0-9]+$ ]] ||
        tpc=$(awk -F': *' '/^siblings/ && !s {s = $2} /^cpu cores/ && !c {c = $2} END {if (s && c) print s / c}' /proc/cpuinfo)
    caches=$(awk -F': *' '/^cache size/ {split($2, a, " "); printf "last level %d MiB", a[1] / 1024; exit}' /proc/cpuinfo)
fi
ram=$(awk '/^MemTotal:/ {printf "%.1f GiB", $2 / 1048576}' /proc/meminfo 2>/dev/null)
ref=${MACHINE_REF:-primesieve}
ref_ver=$("$ref" --version 2>/dev/null | head -1 | tr -d '' | sed 's/,.*//')
# Inside the dev container there is no .git: the Makefile's docker-* targets
# pass the host's `git describe` in ERATOSTENES_COMMIT instead.
commit=${ERATOSTENES_COMMIT:-$(git -c safe.directory='*' describe --always --dirty 2>/dev/null || echo "?")}

echo "${cpu:-unknown CPU}, $1 threads (${tpc:-?} per core); ${caches:-caches ?}; RAM ${ram:-?}"
echo "${ref_ver:-$ref ?}; eratostenes $commit; $(date +%F)${2:+; $2}"
