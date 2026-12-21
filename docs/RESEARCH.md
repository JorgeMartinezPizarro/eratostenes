# Research log: tried, measured, kept or reverted

Every optimization this project tried, with its verdict and the numbers that
decided it: the record behind the source comments, which say what the code
does and link here for why. [ALGORITHM.md](ALGORITHM.md) explains the design,
[BENCHMARK.md](BENCHMARK.md) has the current times against primesieve.

This is the condensed log (2026-10-07): each entry keeps what was tried,
where, the decisive numbers and the verdict. The full log, with every table,
profile and dead end (~5300 lines), is in git history:
`git show 752050c:docs/RESEARCH.md`.

**How things were measured.** Unless an entry says otherwise: the dev PC
(i5-11400F, 6C/12T) with `perf stat -e cycles:u`, cycles rather than wall
time, which drifts several percent between runs on a shared or thermally
limited machine. The other machines: the server (i5-13500, 6P+HT and 8E, 20
threads), the tower (i5-3470, Ivy Bridge, 4 cores without HT, 256 KiB L2),
the laptop (i5-1235U under WSL2: callgrind instruction counts and wall time
only) and three 2-vCPU claude.ai VMs (two Emerald Rapids, one Cascade Lake
Xeon @ 2.80GHz). A/B runs are interleaved, A B A B ... (scripts/benchmark_ab.sh).

**Names.** Entries keep the knob names they were measured with. The
`ERATOSTENES_*` environment variables became flags or `--tune` keys on
2026-10-01 (`--start`, `--debug-idle`, `--tune small|med64|sparse=a/b`). The
cleanup of 2026-10-07 removed the compile-time experiments that lost
everywhere (`ERA_MED_BANDS`, `ERA_MED_PAIRS`, `ERA_BIG_LOOP`,
`ERA_BIG_PFPUSH`, `ERA_FPDIV`, `ERA_ACT_BATCH`, `ERA_BLK_COLOR`,
`--tune med64s`), the old paths kept as A/B controls (`ERA_BIG_PFSPREAD`,
`ERA_BIG_FASTBLK`, `ERA_ACT_KCUT`, `ERA_BIG_UNROLL`, `--tune big2310`,
`--tune minsegs`) and PGO, each step checked with callgrind function by
function; `scripts/perf_ab.sh` and `make benchmark-flags` were folded into
`scripts/benchmark_ab.sh`. The knobs left are `ERA_BIG_PF`, `ERA_ACT_IDX` and `ERA_BLK_BYTES`
(src/sparse_tier.hpp). Since then the sparse tier lives in sparse_tier.hpp
(it was in segment_sieve.hpp) and the base segment rule in `plan_sieve` (it
was in `parse_args`); the entries keep the old file names.

## Milestones

What is in the code today, by the day it went in:

- **2026-09-24**: the sparse tier rewritten EratBig-style, a bucket ring of
  pooled blocks ([entry](#sparse-tier-eratbig-style-rewrite-adopted-2026-09-24-isolated-test-of-point-1-from-an-external-review-opus-55));
  the medium tier on the [mod-210 multiplier wheel](#cross_off_medium-mod-210-multiplier-stepping-2026-09-24)
  with a [class-specialized layout](#cross_off_medium-class-specialized-layout-kept-2026-09-24).
- **2026-09-26**: the [med64 band](#medium-tier-64-list-restructuring-scoped-to-a-bounded-sub-band-med64_primes-kept-2026-09-26),
  its cutoff [tuned jointly with the small one](#small_limit-re-tuned-jointly-with-med64_limit-kept-2026-09-26).
- **2026-09-27**: the [segment doubled once the sparse tier exists](#segment-width-doubled-once-the-sparse-tier-exists-kept-2026-09-27);
  the [sub-block at half the L1d](#sub-block-size-half-the-l1d-not-all-of-it-kept-2026-09-27);
  the medium tier on [byte positions](#cross_off_medium-byte-positions--doubled-tables-kept-2026-09-27);
  the sparse tier's [next-block prefetch](#sparse-tier-prefetch-the-next-block-of-the-chain-once-per-block-kept-2026-09-27).
- **2026-09-28**: a [narrow segment for the early chunks](#narrow-segment-for-the-chunks-below-narrow-squared-kept-2026-09-28);
  the [server gap](#i5-13500-server-gap-vs-primesieve-medium-tier-call-count-sparse-cutoff-12-gated-on-per-thread-l2-2026-09-28)
  traced to the medium tier's call count, hence a sparse cutoff of 1/2 from
  512 KiB of L2 per thread;
  [zstd level 1](#--zstd-level-default-1-kept-2026-09-28).
- **2026-09-29**: the [pre-sieve from period-sized tables](#period-sized-tables-fill-in-4-kib-chunks-with-wraparound-kept-2026-09-29);
  the medium state as [struct of arrays with a gated prefetchnta](#cross_off_medium-struct-of-arrays-state--gated-prefetchnta-kept-2026-09-29);
  med64's [checked loop](#med64-eratmedium-style-checked-loop-cross_off_checked-kept-2026-09-29)
  and [prefetchnta](#med64-prefetchnta-on-the-state-stream-kept-2026-09-29);
  `process_big` [from ~12 loads per hit to 5](#sparse-tier-process_big-loads-per-hit-12---5-kept-2026-09-29).
- **2026-09-30**: med64 on the [mod-210 wheel](#med64-mod-210-stepping-on-the-checked-loop-cross_off_checked210-kept-2026-09-30);
  the medium `qp` as [1-byte deltas](#cross_off_medium-qp-as-1-byte-deltas-kept-2026-09-30);
  the sparse tier on the [mod-2310 wheel](#sparse-tier-mod-2310-multiplier-wheel-kept-2026-09-30).
- **2026-10-01**: [contiguous runs, the sieve carried across chunks, and steals](#run_parallel_chunks-contiguous-runs-the-sieve-carried-across-chunks-steals-kept-2026-10-01);
  the [whole L1d as sub-block with one thread per core](#sub-block-the-whole-l1d-when-each-thread-has-a-core-to-itself-kept-2026-10-01);
  [.db extraction in wheel indices](#db-extraction-in-wheel-indices-gapblocksinkwrite_k-kept-2026-10-01).
- **2026-10-02**: the [.blk sidecar](#db-output-the-blk-sidecar-blocks-written-by-the-sieve-threads-kept-format-3-2026-10-02)
  (format 3); the [segment ceiling](#segment-ceiling-half-the-l2-per-thread-within-16-32-x-l1d-kept-2026-10-02);
  [4 KiB ring blocks](#per-tier-cycles-against-primesieve-at--t-2-and-the-sparse-tiers-block-size-4-kib-kept-2026-10-02);
  `process_big` [two entries per step and a segment-byte prefetch](#sparse-tier-two-entries-per-iteration-in-process_big-and-a-segment-byte-prefetch-16-entries-ahead-both-kept-2026-10-02);
  [steals priced from the run's own measurements](#run_parallel_chunks-steals-priced-with-the-runs-own-measurements-kept-2026-10-02).
- **2026-10-03**: the [whole-L2 base segment with one thread per core](#whole-l2-base-segment-one-thread-per-core-no-sparse-tier-kept-2026-10-03);
  the sparse cutoff at 1/4 [from 1 MiB of L2 per thread](#sparse-cutoff-14-from-1-mib-of-l2-per-thread-kept-2026-10-03)
  and [by the L3 per active thread](#one-thread-per-core-the-medium-tiers-per-call-cost-and-the-sparse-cutoff-by-active-threads-2026-10-03-evening);
  the [32 x L1d cap](#base-segment-capped-at-32-x-l1d-a-vm-whose-sysfs-reports-the-hosts-l3-as-l2-kept-2026-10-03).
- **2026-10-04**: the next-block prefetch [spread over the block](#sparse-tier-next-block-prefetch-spread-over-the-current-block-kept-2026-10-04);
  [huge-page ring arenas](#sparse-ring-arenas-as-2-mib-huge-pages-with-one-thread-per-core-kept-2026-10-04);
  med64 at [1/6 of the segment](#one-thread-per-core-the-medium-tiers-per-call-cost-and-the-sparse-cutoff-by-active-threads-2026-10-03-evening),
  and [all of it on a 256 KiB L2](#i5-3470-profile-at-1e12-the-med64-tier-over-the-whole-l2-segment-is-59-of-the-cycles-open-2026-10-04);
  a [--start counting bug](#--start-the-primes-in-the-rounded-down-head-of-the-first-word-were-counted-bug-fixed-2026-10-04) fixed.
- **2026-10-05**: [sparse activation from the bitmap index](#sparse-activation-from-the-bitmap-index-18-fewer-instructions-per-prime-kept-2026-10-05),
  gated on BMI2; a [second --start bug](#--start-the-start-itself-was-dropped-when-its-wheel-index-was-63-mod-64-bug-fixed-2026-10-05) fixed.
- **2026-10-06**: `process_big` [in groups of 4 entries](#sparse-tier-process_big-in-groups-of-4-entries-no-per-iteration-edge-tests-kept-2026-10-06);
  the [small cutoff at 1/2 on a 256 KiB L2](#small-cutoff-12-of-the-sub-block-on-a-256-kib-l2-core-kept-2026-10-06);
  [half the whole-L2 width with few base primes](#half-the-whole-l2-width-with-few-base-primes-on-every-one-per-core-machine-kept-2026-10-06).
- **2026-10-07**: the cleanup above; the [JCC-erratum flag](#cascade-lake-branches-kept-off-32-byte-boundaries-jcc-erratum--wa-mbranches-within-32b-boundaries-measured-not-adopted-2026-10-07)
  measured on Cascade Lake and not adopted (no CPU-model rules);
  [ranges with -o and nth_prime queries](#db-format-4-ranges-and-nth_prime-as-a-query-tool-kept-2026-10-07) (.db format 4);
  narrow windows: [no filing past N](#activation-sparse-primes-with-no-multiple-up-to-n-arent-filed-kept-2026-10-07)
  and the [base primes on the wheel bitmap](#base-primes-sieved-into-the-wheel-bitmap-with-the-main-sieves-kernels-kept-2026-10-07);
  [tails to the 64-bit ceiling checked against primecount](#tails-up-to-the-64-bit-ceiling-at-6-threads-checked-against-primecount-2026-10-07).
- **2026-10-08**: error messages name the largest N; [threads vs tail height](#threads-vs-tail-height-dram-bandwidth-caps-the-sparse-tier-near-264-a-memory-budget-kept-2026-10-08)
  measured (DRAM bandwidth past ~1e18) and a memory budget, `--max-mem`.
- **2026-10-09**: the medium [prefetchnta gate re-measured](#medium-prefetchnta-gate-re-measured-with-the-5-byte-state-kept-2026-10-09)
  with the 5-byte state: unchanged; the `.db` encoder [over the whole segment, its state in locals](#db-encoder-over-the-whole-segment-its-state-in-locals-kept-2026-10-09);
  the text output's [counting pass from the prime count](#text-output-byte-counts-from-the-prime-count-where-a-chunks-numbers-share-a-digit-count-kept-2026-10-09);
  then [text files replaced by `--print`](#text-files-replaced-by---print-on-stdout-2026-10-09): `-o` writes a `.db` only.
- **2026-10-11**: med64's [cache counters](#med64-l2-latency-at-24-34-misses-in-flight-not-l1-l2-bandwidth-measured-2026-10-11)
  on the tower and the dev PC: L2 latency, not bandwidth; the sparse cutoff at
  [5/8 without a cache gate](#sparse-cutoff-58-in-the-sparse-regime-without-a-cache-gate-kept-2026-10-11);
  `process_big`'s [last spills](#sparse-tier-process_bigs-last-spills-out-of-the-loop-tried-neutral-2026-10-11) neutral;
  the [med64 cutoff re-swept](#med64-cutoff-re-swept-after-the-58-sparse-cutoff-16-stays-measured-2026-10-11): 1/6 stays;
  [small and med64 on Golden Cove](#small-and-med64-on-golden-cove-one-store-per-core-cycle-med64-waits-on-fill-buffers-measured-2026-10-11);
  the sparse tier on [mod 30030](#sparse-tier-mod-30030-multiplier-wheel-tried-reverted-2026-10-11): slower;
  the [sub-block re-swept](#sub-block-re-swept-with---tune-subblock-both-rules-stand-measured-2026-10-11): both rules stand.
- **2026-10-14**: sparse activation [bounded by the end of the thread's run](#activation-bounded-by-the-end-of-the-threads-run-the-coin-flip-band-in-two-passes-kept-2026-10-14),
  -13..-28% cycles on 1e9 windows at 1e17-2^64, -2..-21% on 1e10 windows; the pre-sieve past 163
  [re-tested](#pre-sieve-past-163-re-tested-on-todays-fill-one-table-per-prime-and-a-regrouping-measured-2026-10-14):
  163 stays; `benchmark_ab.sh` takes N up to 2^64.
- **2026-11-16**: the small tier's [per-call instructions](#small-tier-the-cycle-base-as-state-the-kernel-inlined-a-check-free-entry-cycle-kept-2026-11-16)
  (cycle base as state, kernel inlined, the entry cycle through the unrolled loop) and med64's
  re-filed entry [as one 64-bit word](#med64-the-re-filed-entry-built-as-one-64-bit-word-kept-2026-11-16):
  with the fans at max, -11.3..-12.6% instructions and -4.5..-7.1% wall at 1e12, -2.8..-4.3%
  at 1e15 on the i7-620M and i7-4770HQ, -3.8% / -1.6% wall on the i5-1235U; the full 1e11 count
  on the 4770HQ at 90.4G instructions, primesieve 87.7G (was 108.1G).
- **2026-11-24**: the small tier's three steps [on Rocket Lake](#small-tier-the-cycle-base-as-state-the-kernel-inlined-a-check-free-entry-cycle-kept-2026-11-16):
  -3.4% cycles at 1e12, a tie at 1e17; the [5/8 sparse cutoff re-swept](#sparse-cutoff-58-in-the-sparse-regime-without-a-cache-gate-kept-2026-10-11)
  at the top: stays; the dev PC has [no burst regime](#two-power-regimes-on-every-machine-burst-and-sustained-open-2026-10-04);
  [cycles per hit against primesieve 12.18](#cycles-per-hit-against-primesieve-1218-on-the-dev-pc-and-where-med64-gets-dearer-up-top-measured-2026-11-24):
  the advantage at one thread is the hits, med64 costs more up top only at 12 threads.
- **2026-12-01**: the small tier [by whole mod-30 turns](#small-tier-by-whole-mod-30-turns-the-spill-in-the-next-sub-block-the-cutoff-up-to-the-whole-sub-block-kept-2026-12-01),
  its last turn spilling into the next sub-block, cut at the whole sub-block (primesieve 13.0's overflow
  area): -8..-18% at 1e11-1e13 and -5..-8% at the 1e15 tails on five machines (server -11..-16% wall).

- **2026-12-02**: the base-prime sieve [by whole turns too](#the-base-prime-sieve-by-whole-mod-30-turns-in-64-kib-windows-kept-2026-12-02),
  in 64 KiB windows: -43% / -23% at 2^32 on 1 / 12 threads, -6.4% wall on the last 1e9 below the 64-bit
  ceiling, -20% on the last 1e4 on one thread; full counts unchanged.

- **2026-12-03**: on a hybrid the one-thread-per-core sub-block is [the smallest L1d](#sub-block-on-a-hybrid-the-smallest-l1d-with-one-thread-per-core-kept-2026-12-03):
  a 48 KiB sub-block on a 32 KiB E-core ran 1.75x primesieve; i5-1235U `-t 1`/`-t 2` -2..-6% at
  1e10-1e11, -43% pinned to an E-core; i5-13500 `-t 6` -3..-5% (mean); every all-thread run unchanged.

- **2026-12-06**: the `.db` output, `nth_prime`, SQLite and zstd [removed](#output-gap-encoding-and-the-db-format):
  the project is the sieve alone (count and `--print`), with no dependency beyond a C++20 compiler.
  Native Windows builds (MSYS2; Windows 7 with MinGW's msvcrt), and the [first AMD](#first-amd-zen-4c-the-lead-is-the-smt-siblings-measured-2026-12-06):
  Zen 4c counts 0.88-0.91x with all threads, 1.09-1.25x with one per core.

- **2026-12-07**: one thread per core on an SMT core [takes the core's whole L2](#one-thread-per-core-on-an-smt-core-the-whole-l2-was-the-siblings-half-kept-2026-12-07),
  not one sibling's half: full counts -13..-15% at 1e11 and -9..-11% at 1e12 on the Macs, -12.5% at
  1e11 on one thread of the dev PC (1.17x -> ~1.0x primesieve 13.0); all-thread runs unchanged.
  The few-primes halving now stops at 20,000 base primes (N ~ 5e10): 1e11 takes the whole L2, -1..-2%
  on the laptops.

- **2026-12-10**: `count`'s [D and A+C](#count-pin-by-gourdons-algorithm): the count walk by block
  counters, the leaves' quotients by double division, D's setup cut at N^(1/4) and built in
  parallel, whole wheel turns in the crossing, A+C's pi(v) from a table per segment. Total
  [-13..-22% on four machines](#count-the-days-changes-together-on-four-machines-measured-2026-12-10);
  1e18 on the dev PC 6.79 s -> 5.77 s in that round (primecount 9.1: 4.17 s native).

## Contents

- [Small and med64 tiers](#small-and-med64-tiers)
- [Medium tier](#medium-tier)
- [Sparse tier](#sparse-tier)
- [Activation and the medium/sparse cutoff](#activation-and-the-mediumsparse-cutoff)
- [Segment and sub-block sizing](#segment-and-sub-block-sizing)
- [Threads, scheduling and whole-run profiles](#threads-scheduling-and-whole-run-profiles)
- [Wheel and stepping tables](#wheel-and-stepping-tables)
- [Pre-sieve](#pre-sieve)
- [Output: gap encoding and the .db format](#output-gap-encoding-and-the-db-format)
- [Compiler, build and PGO](#compiler-build-and-pgo)
- [count: pi(N) by Gourdon's algorithm](#count-pin-by-gourdons-algorithm)
- [Open threads](#open-threads)

## Small and med64 tiers

The dense tiers. The small tier (`cross_off<PR>`: mod-30, an unrolled 8-hit cycle) runs per L1 sub-block
on the primes below `small_limit` = 1/4 of the sub-block (1/2 when the L2 is 256 KiB or less). med64
(`cross_off_checked210<PR>`: EratMedium's checked loop on the mod-210 wheel, 384 (class, phase) lists of
double-buffered 8-byte entries read with `prefetchnta`) runs over the whole segment on `[small_limit,
med64_limit)`, `med64_limit` = 1/6 of the segment (all of it when the L2 is 256 KiB or less).

### Small tier's unrolled loop applied to medium-hit-count primes (measured, not adopted)

The reasoning behind the small/medium split itself. `cross_off`'s unrolled 8-hit cycle costs
~2 instructions/hit against ~9-12 for the medium tier's generic stepping, but only once its
unpredictable entry (the jump into the switch) and exit are amortized over enough hits: on
medium-range primes at N=1e11 it took ~5.6x the branch misses, a net regression despite 38%
fewer instructions. Hence `small_limit` (next entry).

### `small_limit` cutoff tuning

i5-11400F (48 KiB L1d), cycles:u at 1e12 against the old table/onfly tiers: 2414G -> 1693G with
48 KiB sub-blocks (1730G at 32 KiB, 1798G at 64 KiB, 1931G without sub-blocking). /4 and /1
both lost to /2 at every size: lower leaves too many hits on the slower medium loop, higher pays
the unrolled entry/exit on primes with too few hits. Re-checked 2026-09-24, after mod-210 made
the medium tier ~14% cheaper per hit: /3 +0.6%, *2/3 +1.1%; the ~4x per-hit gap (~2 vs ~8-9
instructions) still dominates. Superseded by the joint re-tune with `med64_limit` (2026-09-26).

### Medium tier: 64-list restructuring, retry with a block-pool allocator (2026-09-24, idea 2 from an external review, Opus 5.5, second round)

The 64-list idea (primes marked with `cross_off<PR>`, re-filed every segment into 64 (class,
entry phase) lists) on the whole medium tier, retried on the `Blk` block pool instead of a
`std::vector` per list to avoid the vector version's footprint growth. 1e12: instructions:u
-26.7%, cycles:u -0.25% (IPC 1.33 -> 0.97); 1e13: cycles:u +8.3%, cache-misses:u +102%. At
1e10, with cache misses negligible in both, instructions -23.8% and cycles +0.03%: the cost is
`cross_off<PR>`'s unpredictable entry/exit switch on few-hit primes, not memory. Reverted; the
idea won once scoped to a bounded band (`med64_primes`, below). Side note: the flat tiers'
8-byte `erat::DenseState`, walked in place every segment, replaced a 40-byte/prime `delta[]`
table tier plus the `ONFLY_CORRECTION` loop: -26% cycles:u at 1e11, -30% at 1e12 (dev PC).

### `cross_off`: narrowing locals to uint32_t (tried, reverted, 2026-09-25)

Every local in `cross_off` fits well under 2^20, so `uint32_t` looked like a free encoding win.
perf stat, 2 reps: cycles:u +1.47% at 1e11, +0.95% / +1.09% at 1e12, and instructions:u went up
(+3.2% / +2.5%, deterministic). Not isolated; mixed 32/64-bit pointer-offset arithmetic
apparently blocks something GCC does with 64-bit locals. Reverted to `uint64_t`.

### Medium tier: 64-list restructuring scoped to a bounded sub-band (`med64_primes`, KEPT, 2026-09-26)

The birth of med64: the same 64-list idea (byte marking via `cross_off<PR>`, 64 (class, entry
phase) lists, double-buffered) scoped to `[small_limit, med64_limit)`, `med64_limit =
seg_k_width * MED64_NUM / MED64_DEN`, run by `SegmentSieve::process_med64<PR>` between the
small and the flat medium tier. The whole-tier attempts regressed at 1e13 because their cache
misses (+95.8% from 1e12 to 1e13) tracked the medium population (+101.8%), which grows until
sqrt(N) passes `seg_k_width`; a band bounded well below that saturates early (dev PC:
`[24576, 786432)` holds 60,221 primes at both 1e12 and 1e13). Dev PC (WSL2), cycles:u against
no med64, 2 reps: 1/8 **-5.5% / -5.6%** at 1e12 and **-4.07% / -4.17%** at 1e13, ahead of 3/8,
1/4 and 1/16 (-3.94% at 1e13), with 1/2 a regression; cache-misses:u grew only +55.5%.
**Kept at 1/8**; the cutoffs moved the same day (next entry), and the kernel became
`cross_off_checked` (2026-09-29), then `cross_off_checked210` (2026-09-30).

### `small_limit` re-tuned jointly with `med64_limit` (KEPT, 2026-09-26)

med64's lower bound is `small_limit`, so the two cutoffs stopped being independent. Dev PC,
cycles:u: a single-rep 1e12 grid (`small_limit` /2 to /8 x med64 1/16, 1/8, 1/4, ~±1% noise)
showed a smaller `small_limit` wanting a smaller med64 fraction. Best point `small=1/4,
med64=1/12`: ~2.3% below the 1/2 + 1/8 default at 1e12 (3 reps), and at 1e13 (2 interleaved
reps, no overlap) cycles:u **-2.1%**, instructions:u -2.5%, branch-misses:u **-13.7%**, with
fewer primes in med64 (14,428 vs 20,275) paying the residual exit mispredict. **Kept:
`small_limit` = `L1d/4`, `med64_limit` = `seg_k_width/12`.** Single 1e13 reps around it
(1/3 + 1/10 +0.25%, 1/5 + 1/16 +1.35%, 1/6 + 1/20 +1.48%, 1/8 + 1/24 +1.28%) confirmed it:
the 1e12 trend toward smaller cutoffs stops at 1e13. `small_limit` is still 1/4 on modern
cores; `med64_limit` moved to 1/6 on 2026-10-04.

### med64: mod-210 stepping, two variants (tried, both reverted, 2026-09-26, external review, Opus 5.5)

A per-tier profile (VM emulating the server's cache, 1e14) put small + med64 at 44% of cycles,
both on the mod-30 wheel while medium and sparse step mod 210 and skip the presieved multiples
of 7 (~1/7 of hits); estimated "realistic 2-3% net". One 210 period is exactly 7p bytes, and
`cross_off`'s unrolled shape needs a per-call 48-entry offset table
`o[w] = qp*(M210[w]-1) + C210(pr,w)`. Dev PC, cycles:u: built with 47 independent multiplies
(`cross_off210`) **+9.4%** at 1e12 and +8.6% at 1e13 (the table is rebuilt on almost every
call of a few-hits tier); with the review's 5 registers `qp*{2,4,6,8,10}` and cumulative
offsets (`cross_off210b`) **+17.2%** at 1e12 (52 ops instead of 47, in a serial chain). Both
reverted. Superseded 2026-09-30: on the checked loop, which has no per-call table, mod-210 won
(`cross_off_checked210`, below).

### Small tier: mod-210 stepping as 7 unrolled mod-30 copies (tried, reverted, 2026-09-27)

One 210 cycle is 7 consecutive mod-30 cycles, so `cross_off210<PR>` emitted 7 copies of
`cross_off`'s 8-store body with the 8 multiples of 7 removed at compile time: no extra setup.
After three codegen rounds (an `asm` barrier against GCC spilling the 48 hoisted sums, one end
check per copy, stores through an opaque pointer), dev PC at 1e11: stores -7%, instructions
-4.5%, **cycles:u flat** (101.0G vs 100.9G). A microbenchmark shows why: the mod-30 loop (~30
uops, served by the Loop Stream Detector) retires 1.04 stores/cycle, the L1 store-commit
ceiling; the 7-copy loop (~217 uops) misses the LSD, runs from DSB + MITE and retires 0.84.
Reverted; a retry needs the body under the LSD size (untested on Golden Cove). Swept
alongside: 1/4 + 1/12 still optimal at the 24 KiB sub-block; smaller sub-blocks worse.

### `cross_off`: branchless tail for the small and med64 tiers (tried, reverted, 2026-09-27)

At 1e11 med64 took ~47% of branch-misses:u (~1.6 per call) and the small tier ~33%, mostly the
checked tail's data-dependent exit. 7 unconditional stores, the out-of-range ones into a pad
past `end`: both tiers branch-misses -36% but **cycles:u +3.4%** (the small tier is
frontend/store-bound); med64 only, cycles:u -1.7% / +0.4% / 0.0% at 1e10 / 1e11 / 1e12, noise.
Reverted. The diagnosis it left: med64 takes 77% of all L1 load misses at 1e11 (~85% of its
hits, 95.5% of them served by L2), ~5.4 cycles:u per hit against ~2.8 for the small tier.

### med64: EratMedium-style checked loop, `cross_off_checked` (kept, 2026-09-29)

The 1e14 server profile put ~8 points (per 100) of the gap to primesieve in med64: the same
cost per hit as EratMedium with far more hits per call (12-682 vs 3-214), so the per-call cost
was the suspect. `cross_off` enters through 8 stack offsets and runs checked chain + unchecked
8-hit loop + checked chain (1.65 mispredicts per call); EratMedium jumps into a switch and
runs one loop with one check per hit (~1). On a wide core that compare issues beside the store
for free, so `cross_off_checked<PR>` copies EratMedium's shape (switch into `for (;;)`, 8
per-class distances); the small tier keeps `cross_off`, where the unchecked cycle still pays.
Dev PC, ABBA against `fe6260a`: cycles:u **-1.7%** at 1e12 (branch-misses -11.5%,
instructions +5.3%), -1.6% at 1e13. Server: 1e13 305.02s against the README's 308.04s
(-1.0%). Kept; the kernel became `cross_off_checked210` the next day.

### med64: re-filing without `std::vector::push_back` (tried, reverted, 2026-09-29)

After each call `push_back` reloaded end and capacity through `this` (the byte stores may alias
them). A pre-sized POD buffer with 8 local tail pointers (1 load per call instead of 3): dev
PC, 3 reps against `8b0174e`, instructions -0.8% / -1.05% (1e13 tail / 1e12), cycles:u +0.2%.
Reverted: the tier is bound by its byte stores and the exit mispredict. Follow-up (2026-10-01,
on `cross_off_checked210`): at 1e11 `-t 1` the small+medium tiers retired +8.8% instructions
against primesieve 12.7, all per call (~40 vs ~10-20 in EratMedium). A per-phase exit callback
got `emplace_back` outlined (+3.7% cycles:u); raw pointer arrays cut instructions 1.0-1.7% for
cycles:u between -1.3% and +0.1% and 630 -> 2241 asm lines. Both reverted: that instruction
gap costs only ~1.5% of cycles (46.2G vs 45.5G).

### med64: `prefetchnta` on the state stream (kept, 2026-09-29)

med64's double-buffered state (~29k primes x 8 bytes, ~2 x 233 KB per thread from 5e12 up) is
the largest non-segment stream through L2. `prefetchnta` 32 entries ahead on the read side of
`process_med64` (NT stores ruled out: 8 interleaved output streams per class are too many for
the write-combining buffers). Dev PC: 1e12 +0.5%, 1e13 10% tail -0.6%, 1e14 5% tail -3.0% with
reps spreading up to 7%. Cache counters showed a good run without NTA identical to the NTA
runs, so less L2 pollution is not the mechanism; pooling 12 clean 1e14 runs, NTA is -2.6%
cycles / -2.3% wall (28 of 36 cross-pairs, p ~ 0.09), and the three slowest runs, all without
NTA, carry ~2x the L3 misses: it seems to make the tier less sensitive to a bad memory state
(not proven). Best of N against the README: 1e13 -1.1% (322.55s vs 326.03s). **Kept, default
on, no gate** (knob since removed). Method note: a single dev PC 1e14 tail can land ~5% slow
with no code change, in cycles:u too; pair A/B tails with mechanism counters and best-of-N
full runs.

### med64: mod-210 stepping on the checked loop, `cross_off_checked210` (kept, 2026-09-30)

Today's med64 kernel. The checked loop has no per-call offset table: each hit only needs the
step from phase w to w+1, `qp*dm + corr` with dm in {2,4,6,8,10}. `cross_off_checked210<PR>`
keeps `qp*2/4/6/8/10` in 5 registers and takes `dm`, `corr` and the mask from `big::TABLE` as
compile-time constants per case: a 48-case switch into a `for (;;)`, one bounds check per hit,
skipping the 1/7 of hits whose multiplier is a multiple of 7 (presieved; every med64 prime
is > 163). Lists keyed by (class, entry phase): 8 x 48 = 384, filed by `activate_med64_210` under
`pr*48 + w`; ~10.3 KB of code against ~6.5 KB on mod-30. Dev PC, same binary, knob on/off:
1e12 cycles:u **-3.6%** (instructions -4.0%, stores -4.5%), 1e13 10% tail -1.7%, 1e14 tail
inside the noise (instructions -2.6%). Best of N against the README: server 1e12 23.00s ->
21.14s (**-8.1%**), 1e13 299.80s -> 281.98s (**-5.9%**, primesieve 292.554s: 1.02x -> 0.96x);
dev PC 1e13 -0.8%. The server's larger gain fits med64's larger share there (~33 of 100 at
1e14), not measured directly.
- Cutoffs re-swept (dev PC, 2026-09-30): `MED64_DEN` 6 and 8 tie, 16 +1.5% at 1e12;
  `SMALL_DEN` 6 / 8 +0.7% / +2.0%: below ~6k the small tier's unrolled cycle still beats med64.
- Skipping the presieved multiples of 11 (2026-10-01, a `t11` counter in the state, those hits
  stored to a scratch byte): L1 misses -4.6 to -8.8% but ~2 instructions more per hit, cycles:u
  +11.3% at 1e11 `-t 1`, +4.7% at 1e12. Reverted: removing hits with per-hit work doesn't pay.
- The full mod-2310 wheel (2026-10-01, `cross_off_checked2310<PR>`, 480 cases, 3840 lists,
  still 4 instructions per hit): instructions -0.9 to -1.7%, cycles:u **+18.4%** at 1e11
  `-t 12`, +17.5% at 1e12: ~8 x 17 KB of switch code doesn't fit the frontend the SMT siblings
  share. Closed: med64 stays on mod 210 (the mod-30 med64 path was removed later).

### med64 tier crossed off per L1 sub-block (tried, reverted, 2026-10-04)

With the cutoffs of 2026-10-03/04 (med64 1/6) med64 dominated the dense regime: dev PC, last 1e10
below 1e13, one thread, 44% of the cycles and 67% of the L1 data misses, 3.2 cycles per hit
against the small tier's 1.16. `process_med64s` crossed the band's lower part (primes below 2x
the sub-block: 17% of the primes, 64% of the hits) per L1 sub-block. Off was 9.4-24.6% faster
at every thread count (every rep): the whole-segment misses overlap (independent RMWs), while
the band adds an entry copy and a kernel entry per prime per sub-block. A miss that overlaps
is not a cost. Off by default, neutral on the i5-3470 too; removed in the 2026-10-07 cleanup.

### i5-3470 profile at 1e12: the med64 tier over the whole-L2 segment is 59% of the cycles (open, 2026-10-04)

Tower, Ubuntu live USB, 1e12, 4 threads, against primesieve 12.12 (128 KiB sieve): 1008G vs
952G cycles:u (82.15s vs 76.50s) with 15% fewer instructions and 25% fewer mispredicts: the
gap is memory. med64 is 59% of the cycles (small tier 21%): it spans ~3.8K to ~350K over the
whole 256 KiB segment, every hit an L1 miss served by an L2 that also streams the med64/medium
state, which Ivy Bridge's 168-entry ROB doesn't hide; primesieve's EratSmall runs L1-blocked
to ~23K. The L1-blocked band (`--tune med64s`) was neutral; half the L2 cut L2 misses 71% and
cycles 4% at 1e11 but cost +9.0% at the 1e12 tail even with the populations equalised (twice
the per-segment visits of every med64/medium entry, ~8 cycles each); `perf annotate` showed our
kernel and `EratMedium::crossOff_7` alike per hit, both bound by the segment-byte RMW missing
L1. The structural difference is our separate medium tier: `--tune med64=1/2 | 1/1` is -5.9% /
-6.7% at 1e12 on the i5-3470 (3/3) but +7.7% / +8.1% on the i5-11400F, the rest of the fleet
inside the noise (Ivy Bridge pays the medium tier's table-driven stepping, Rocket Lake pays
med64's state traffic). Result, two rules in `tuning.hpp` for an L2 of 256 KiB or less:
**med64 takes the whole segment** (the first 1/2 gate measured -5.4% / -5.6% at the 1e12 /
1e13 tails against 1/6; 1/1 ties it at 1e13, -6.7% vs -5.9% at 1e12), and **the base segment
stays at half the L2 while the base primes are at most 40,000** (half L2 with every prime in
med64: 1e10 -8.7%, 1e11 -4.8%, 3e11 +1.2%, 1e12 +5.5%; crossover ~2.5e11). The tower's dense
regime went from a 7-14% loss to a tie, its 1e14-1e16 tails +9-17%.

### i5-3470 follow-up: med64 gate at the tails, the +6% that was not code, and the 1e12 window profile (2026-10-04)

- The whole-segment gate at the sparse-regime tails (512 KiB segment, 2x the L2): whole and 1/2
  tie, 1/6 loses 3.3% (3/3) at 1e15 and 1e16. Gate kept.
- Tails 4-7% above the 62fc592 table with only the gate changed: the 62fc592 build against
  d8bc352 tied at the 1e15 tail, THP was fine, `--tune huge=0` still ~1% slower: machine
  state, not code. primesieve's big tails moved more (1e17 +18%, 1e18 +14%) and over five
  interleaved reps the next day spread 21.2-23.0s at 1e16 while eratostenes stayed within 0.1s.
- Counts after the half-L2 rule: 1e10 1.12x -> 1.03x, 1e11 1.06x -> 1.02x, as predicted.
- 9e11-1e12 window, 4 threads: cycles:u tie (104.8G vs 105.5G) with 21% fewer instructions,
  but 3.5x primesieve's LLC loads (2.03G vs 0.58G; its 128 KiB sieve stays in L2). That is the
  remaining dense gap here, mostly hidden; the lever, if any, is fewer state streams through
  L2, not a smaller segment. Open.

### Small cutoff 1/2 of the sub-block on a 256 KiB L2 core (kept, 2026-10-06)

On the i5-3470 the small tier ends at ~4K (1/4 of the 16 KiB half-L1d sub-block) while
EratSmall runs L1-blocked to ~23K, so the 4K-23K band goes through med64, which misses L1 on
every byte there. `make benchmark-ab`, x3 interleaved, `--tune small=1/2` against the auto: 1e13
tail **-2.8%**, 1e12 -2.9%, 1e11 -1.6%, 1e15 -0.6% (every B below every A), 1e14 0.0%;
`small=1/1` -1.1% with overlap. **Rule: `small_den = 2` on a core whose L2 is 256 KiB or less**
(the same proxy as the half-L2 and whole-segment med64 rules; startup line `small cutoff: 1/2
of the sub-block (...)`, checked by test.sh). Elsewhere the sign depends on the
microarchitecture: Emerald Rapids sandbox -3.6% / -2.6% (1e11 / 1e12), Xeon @ 2.80GHz and
i5-13500 in the noise, dev PC +3.4% / +2% for 12K vs 6K. No cache-derived rule fits, so modern
cores keep 1/4 and `--tune small=1/2` stays a manual knob (Emerald Rapids-class VM up to
~1e12); a per-machine tuning profile (`make tune`) was declined to keep the configuration
derivable from caches, threads and CPU flags.

### med64: segment-byte prefetch K * qp ahead (tried, reverted, 2026-10-06)

The dense regime's profile is the med64 kernel (51% of the cycles at 1e11, laptop emulating the
Emerald Rapids plan), bound by the segment-byte RMW missing L1. The cheapest prefetch: one
`prefetcht0 (s + K * qp, i)` per hit in `cross_off_checked210`, no lookup (mean step 4.4 qp,
so K = 9 / 13 / 20 is ~2 / 3 / 5 hits ahead). Interleaved: Emerald Rapids plan, 1e11, x3
**+14.3% / +12.6% / +8.6%**; default plan, 1e12 tail, `-t 12`, x5 **+12.5% / +19.8% /
+18.6%**. The out-of-order core already overlaps these RMWs; one more instruction per
~5-instruction hit costs more. Segment-byte software prefetch is closed for both dense tiers;
knob removed.

### med64: L2 latency at 2.4-3.4 misses in flight, not L1<->L2 bandwidth (measured, 2026-10-11)

`scripts/tier_counters.sh` (then `med64_counters.sh`): perf stat totals times med64's share of
each event in perf record, one thread per core:

| | i5-3470, last 1e11 below 1e12, 4 threads | i5-11400F, last 1e11 below 1e13, 6 threads |
|---|---:|---:|
| med64 share of the cycles | 65.5% | 42.3% |
| cycles per hit | 5.63 | 4.49 |
| L1 fills / writebacks per hit | 0.77 / 0.75 | 0.82 / no event |
| L1<->L2 bytes per cycle | 17.3 | ~23 (writebacks taken = fills) |
| cycles with an L1 miss pending | 90% | 98% |
| misses in flight | 2.43 | 3.44 |
| fill buffers full | 22% of cycles | 29% |
| branch misses per hit | 0.056 | 0.031 |

The traffic per hit is the hypothesised one (a fill and a dirty victim, 97 bytes on the tower),
but at 17.3 bytes per cycle it is about half the 32 that Ivy Bridge's L2 delivers to L1 even
counting both directions against it, and ~23 of 64 on the dev PC: not bandwidth. A miss is
pending in 90-98% of the cycles with only 2.4-3.4 in flight, while the fill buffers are full
22-29% of the time: they hold more than the demand loads, the dirty victims the likely rest (not
measured). So issuing more misses doesn't pay (the prefetch above, the medium tier's pairs and
4-way interleave); only fewer misses per hit would, which needs a footprint nearer L1 (the
L1-blocked band, half the L2: refuted on every machine). With two threads per core (dev PC
`-t 12`) the core moves ~40 bytes per cycle at 2.96 cycles per hit: SMT overlaps more misses.

### Small and med64 on Golden Cove: one store per core-cycle, med64 waits on fill buffers (measured, 2026-10-11)

`scripts/tier_counters.sh` on the i5-13500's P-cores (pinned, `cpu_core` PMU), last 1e11 below
1e12, against the dev PC (Rocket Lake) in the same window:

| | small, 1 thread/core | small, 2/core | med64, 1/core | med64, 2/core |
|---|---:|---:|---:|---:|
| Golden Cove: hits per core-cycle | 0.95 | 0.85 | 0.29 | 0.44 |
| Rocket Lake: hits per core-cycle | 0.57 | 0.86 | 0.24 | 0.38 |
| Golden Cove: L1 fills per hit | 0.13 | 0.13 | 0.88 | 0.85 |
| Golden Cove: fill buffers full | 0% | 16% | 57% | 38% |

The small tier's ceiling is about one byte store per core-cycle on Golden Cove too: one thread
per core already reaches 0.95, and a second one lowers it (on Rocket Lake one thread stays at 0.57,
with 0.22 L1 fills per hit from the whole-L1d sub-block, and SMT fills the gap). No room for a
small-tier loop that issues more stores per cycle. med64 has a fill buffer free in only 43% of its
cycles with one thread per core while ~2.6 demand loads are pending on average: the buffers hold
more than its loads, as on the tower and the dev PC (22-29%), here more clearly.

### med64 cutoff re-swept after the 5/8 sparse cutoff: 1/6 stays (measured, 2026-10-11)

With the medium tier shortened from above by the 5/8 sparse cutoff, dev PC, 12 threads, last 1e11
below N, cycles:u against 1/6, 3 pairs:

| med64 | 1e12 | 1e13 | 1e15 | 1e17 |
|---|---:|---:|---:|---:|
| 1/4 | -0.58% | +0.64% | +0.68% | +1.20% |
| 1/8 | +0.46% | +0.95% | -0.09% | +0.79% |

1/4 cuts 1.1-2.7% of the instructions and still loses cycles from 1e13 up; 1/8 adds both. 1/6
stays.

### Small tier: the cycle base as state, the kernel inlined, a check-free entry cycle (kept, 2026-11-16)

The first profiles on the three laptops with `perf` (native Linux, all threads, `perf record -e
instructions:u`, full count to 1e11, 4fd47d4 against primesieve 12.18) put the whole instruction
gap in the small tier; med64 against EratMedium and the pre-sieve against primesieve's tie or win:

| machine | small / EratSmall | med64 / EratMedium | pre-sieve | total |
|---|---:|---:|---:|---:|
| i7-4770HQ (Haswell, 8 threads) | 52.1G / 26.8G | 46.8G / 50.3G | 4.6G / 5.0G | 108.1G / 87.7G |
| i7-620M (Nehalem, 4 threads) | 50.2G / 26.8G | 46.7G / 50.4G | 10.8G / 11.3G | 112.0G / 93.6G |
| i5-1235U (Alder Lake, 12 threads) | 39.1G / 25.5G | 40.6G / 45.6G | 4.5G / 4.3G | 86.4G / 80.0G |

In the last 1e10 below 1e15 eratostenes ran fewer instructions than primesieve everywhere (32.7G
vs 33.0G on the 4770HQ, 30.1G vs 30.7G on the 1235U). The 1235U's figures are raw counts, taken
again on 2026-11-25 with the same builds (`perf stat --no-scale`, the two core types added up); the
first ones noted here (119.2G / 101.2G, 45.4G / 66.0G) were wrong: on a hybrid CPU perf stat
extrapolates each core type's count over the time the threads spent on the other type, 1.26-1.38x
in the first pair and 1.5x and 2.1x in the second. An instruction histogram of `cross_off<3>` on the
4770HQ: 51% in the unrolled loop, 25% in the prologue, 11% in the entry chain, 8.5% in the exit
chain, 4% in the epilogue. Per call (one per prime and sub-block) the prologue built the
8-entry offset table `o[j]` on the stack for the indexed `b = i - o[j]` at entry and
`i = b + o[j]` at exit, saved 6 registers, realigned the stack (and on Ubuntu checked a
stack-protector canary), and the chains reloaded spilled offsets and set `j` before each check.
Most small primes cross a 16-24 KiB sub-block in a few cycles, so that per-call work was half
the tier.

Three steps, each A/B'd on the three machines (last 1e11 below N, 3 interleaved pairs, medians;
the 1235U is hybrid, so wall time only):

1. **The cycle base as state.** `DenseState::pos` holds the base of the pending hit's cycle
   (signed, sign-extended from 32 bits) instead of the hit's byte; `small_state` subtracts
   `small_offset` once at activation, and `cross_off` returns `{b, j}` in two registers, each
   exit with its own phase: no offset table, no pointer arguments. On the 4770HQ the full 1e11
   count went from 108.1G to 100.4G instructions.
2. **A check-free entry cycle and the kernel inlined** into `cross_off_class`'s loop: when the
   rest of the entry cycle lies before `end` (the usual case) its hits go without checks, and
   no call or register saves per prime. Alone, on the 4770HQ, each half was a wash (the
   check-free entry -1.1% instructions for cycles +0.01%; inlining -1.4% wall at 1e12, +0.7% at
   1e15); together they paid on all three.
3. **The loop's address registers written out, the entry through the loop.** GCC's own loop
   reaches the 8 hits from three bases moving by p (q = s + b, q + 6qp, q + 10qp) and two
   fixed indices (6qp, 12qp), one `or` each; step 2's separate entry switch couldn't share them
   and reloaded four spilled offsets per hit (16% of the tier's instructions, against 56% in
   the loop). Written out in the source, with the switch entering the unrolled loop itself
   (Duff's device), the entry cycle costs what the loop does. The same Duff entry on the
   plain code made GCC drop the bases and recompute the step with an `imul` per cycle (~21
   instructions per 8 hits against 14): not measured.

Steps 1 and 2 were first measured with the Macs' fans on auto: the 4770HQ reached 97 °C and the
620M 103 °C, both throttling (111k and 52k throttle events), so only their instruction counts
(-4.2% / -3.1% at 1e12 for step 1, -3.2% / -3.0% for step 2) are worth keeping. Re-measured
with the fans forced to max (`ventiladores-max`, no throttle event during the A/Bs; the first
column includes med64's packed entry, next entry):

| machine | N | 4fd47d4 -> steps 1-2: instr / cycles / wall | step 3 (vs 1-2): instr / cycles / wall |
|---|---|---:|---:|
| i7-4770HQ | 1e12 | -11.03% / -4.14% / -4.55% | -1.73% / -0.08% / +0.01% |
| i7-4770HQ | 1e15 | -5.63% / -2.00% / -2.06% | -0.94% / -0.76% / -0.71% |
| i7-620M | 1e12 | -9.76% / -6.06% / -5.66% | -1.72% / -2.34% / -1.49% |
| i7-620M | 1e15 | -4.84% / -2.29% / -3.24% | -0.93% / -1.17% / -1.11% |
| i5-1235U | 1e12 | wall -3.28% | wall -0.55% |
| i5-1235U | 1e15 | wall -1.26% | wall -0.34% |

The first column: every new run below every old one, on the Macs in cycles and wall, on the
1235U in wall. Step 3: every pair below on the 620M, a tie to -0.8% on the other two, never
above; kept. The A/B knobs of the three steps are gone: compare against 4fd47d4. Also tried:
the small tier's state written back as one 64-bit word (the med64 trick below): +0.03%
instructions, GCC's vector path there was already three instructions; dropped. On Nehalem
cycles fall about as much as instructions; on the wider cores about half.

After the three steps the full 1e11 count on the 4770HQ runs 90.4G instructions against
primesieve's 87.7G (was 108.1G); the small tier 39.0G against EratSmall's 26.9G (1.45x), med64
45.2G against EratMedium's 50.3G. What is left of the small tier's excess is the number of
calls: primesieve crosses off in whole-L1d chunks, our sub-block is half the L1d under SMT,
and our small cutoff is 1/2 of it on these 256 KiB-L2 cores (primes to ~8.2K against
EratSmall's ~5.7K), sizes tuned for cycles.

Dev PC (Rocket Lake, i5-11400F under WSL, quiet machine, 2026-11-24): the last 1e11 below N at 12
threads and the full 1e11 count at one thread, 6 interleaved rounds, the medians of the paired
ratios (instr / cycles / wall; in brackets how many of the 6 rounds' cycles are below), 4fd47d4 to
56adad6 (steps 1-2, with med64's packed entry) and 56adad6 to 6f6bd70 (step 3 and the later tuning):

| N | steps 1-2 | step 3 | all three |
|---|---:|---:|---:|
| 1e12 | -4.02% / -2.23% / -2.17% (6) | -0.68% / -1.14% / -1.18% (6) | -4.67% / -3.44% / -3.38% (6) |
| 1e13 | -3.30% / -1.90% / -1.81% (6) | -0.56% / -0.86% / -1.30% (4) | -3.84% / -2.69% / -2.99% (6) |
| 1e15 | -1.89% / -0.97% / -0.65% (6) | -0.32% / -0.08% / -0.33% (4) | -2.20% / -1.42% / -1.43% (5) |
| 1e17 | -1.35% / -0.07% / +0.39% (3) | -0.22% / -0.16% / +1.03% (3) | -1.57% / -0.13% / -0.07% (3) |
| 1e11, `-t 1` | -2.66% / -1.13% / -1.13% (6) | +0.27% / -1.29% / -1.29% (6) | -2.40% / -2.38% / -2.41% (6) |

A gain that fades with N (the small tier's share does), a tie at 1e17. **Pending:** the server
(Golden Cove), where the small tier sits at one store per core-cycle
([above](#small-and-med64-on-golden-cove-one-store-per-core-cycle-med64-waits-on-fill-buffers-measured-2026-10-11)).

### med64: the re-filed entry built as one 64-bit word (kept, 2026-11-16)

The same histogram on `process_med64<0>` (4770HQ, 1e11) left ~15% of med64's instructions in the
per-call entry and exit (~20 + ~22 instructions per call against 4 per hit). Part of the exit:
GCC built the `{qw, pos}` pair for `push_back` through vector registers (`vmovd`, `vpinsrd`,
`vmovq`). Built as `((qp << 6) | w) | ((i - bytes_needed) << 32)` it goes out with one `mov`.
A/B against small-tier steps 1-2 above, last 1e11 below N, medians; the Macs' fans were on
auto and the CPUs throttling, so their cycles and wall are approximate (the instructions are
exact, and the fans-at-max A/B above includes this change):

| machine | N | pairs | instr | cycles | wall |
|---|---|---:|---:|---:|---:|
| i7-4770HQ | 1e12 | 3 | -4.09% | -1.10% | -0.38% |
| i7-4770HQ | 1e15 | 5 | -1.51% | +0.17% | -0.05% |
| i7-620M | 1e12 | 3 | -3.94% | -1.59% | -1.32% |
| i7-620M | 1e15 | 3 | -1.44% | -1.19% | -1.06% |
| i5-1235U | 1e12 | 3 | hybrid | | -0.93% |
| i5-1235U | 1e15 | 5 | hybrid | | -0.51% |

1e12 below the old code in every pair (4770HQ and 620M in cycles, 1235U in wall), 1e15 a tie on
the wider cores; kept (its knob since removed). The cut is larger than the packing alone: `process_med64<0>`
went from 637 to 539 instructions of code, `bytes_needed` no longer spilled to the stack and the
per-entry decode 2 instructions shorter. The earlier, larger
attempts at med64's per-call work
([re-filing without `push_back`](#med64-re-filing-without-stdvectorpush_back-tried-reverted-2026-09-29))
cost code size; this one is shorter.

### Small cutoff re-swept with the cheaper small tier: the whole sub-block on E-core-majority runs (kept, 2026-11-16)

The small/med64 cutoffs were set when a small-tier call cost ~2x what it costs after the
[changes above](#small-tier-the-cycle-base-as-state-the-kernel-inlined-a-check-free-entry-cycle-kept-2026-11-16),
so `--tune small` was swept again (last 1e11 below 1e12 unless noted, interleaved rounds,
medians against the auto cutoff; Macs with the fans at max):

| machine (threads) | auto | 1/8 | 1/4 | 1/2 | 3/4 | 1/1 |
|---|---|---:|---:|---:|---:|---:|
| i7-4770HQ (8), cycles | 1/2 | +10.5% | +3.7% | -0.5% | -1.4% | -0.6% |
| i7-620M (4), cycles | 1/2 | +6.4% | +1.8% | -0.4% | +0.3% | +1.3% |
| i5-11400F (12, WSL), cycles | 1/4 | | | +1.8% | +5.3% | +8.9% |
| i5-1235U (12), wall | 1/4 | +5.8% | -0.9% | -6.5% | -8.7% | -9.0% |

(the auto and the explicit equal cutoff differ by up to 0.9%: the noise floor.) The 1235U then
in `make benchmark-ab`, 4 pairs, wall: 1/1 -7.9% / -6.8% / -2.7% at 1e12 / 1e13 / 1e15, every
run below; 3/4 to 2/1 within 1% of each other. The user's i5-13500 (20 threads), same A/B:
1/1 **+2.4% / +2.2% / +2.2%**, no pair below. Both are Golden Cove + Gracemont hybrids, so the
1235U pinned to one core type, auto against 1/1:

| i5-1235U pinned to | auto (1/4) | 1/1 |
|---|---:|---:|
| P-cores 0-3 (Golden Cove, 4 threads) | 7.367 s | **+9.85%** |
| E-cores 4-11 (Gracemont, 8 threads) | 8.855 s | **-26.28%** |

Gracemont pays far more for med64's L1 miss on every hit than for the small tier's calls;
the big cores the other way round. The 1235U runs 8 of its 12 threads on E-cores and gains,
the i5-13500 8 of 20 and loses. Also measured: the whole-L1d sub-block under SMT on the Macs,
+16% (620M) and +26..+31% (4770HQ): that rule stands.

A first rule, the whole sub-block when more than half the run's threads land on the CPUs with
the smaller L1d, fired on the i5-13500 at `-t 14` (8 of 14 threads on E-cores, the user's
A/B, 4 pairs, wall): **+7.1% / +1.2% / +3.5%** at 1e12 / 1e13 / 1e15, no pair below. Its six
P-cores, one thread each, carry more of the work than the 1235U's two. The pinned 1235U times
fit a work-share view: with ~45% of the work on its E-cores, 0.45 x -26% + 0.55 x +10% = -6.3%,
measured -6.4%.

**Rule (kept):** `small_limit` = the whole sub-block when the hybrid has at least twice as many
E-cores (CPUs with the smaller L1d) as big cores, and more than half the run's threads land on
them, counting threads as Linux places them: one per big core first, then the E-cores, then
the big cores' SMT siblings. The 1235U (8 E-cores, 2 big): 8 of 12 threads (on), 6 of 8 at
`-t 8` (on), 2 of 4 at `-t 4` (off). The i5-13500 (8 and 6): off at any `-t`. Against the same
binary without the rule, 1235U, 4 pairs, wall, every run below: 12 threads -6.4% / -5.5% /
-3.2%, `-t 8` -5.8% / -4.8% / -3.1% at 1e12 / 1e13 / 1e15. Startup line `small cutoff: the
whole sub-block (8 of 12 threads on 8 E-cores, 2 big cores)`; `--tune small` overrides. Other
machines unchanged: the 256 KiB-L2 cores keep 1/2, the rest 1/4. Not covered: an E-core-only
CPU (N100: one L1d size, nothing to tell it apart by cache); the 2x threshold sits between the
two hybrids measured (4x on, 1.33x off).

### Small tier by whole mod-30 turns, the spill in the next sub-block: the cutoff up to the whole sub-block (kept, 2026-12-01)

primesieve 13.0's change ([entry](#primesieve-130-master-28aadb24-unreleased-aligned-wheel-turns-and-an-overflow-area-on-the-fleet-measured-2026-12-01))
in our small tier (first as the `ERA_S30A` variant, a400545). Every small prime sits at the start of a turn of the mod-30 wheel (its phase-0 hit, the
cycle base of `cross_off`); `erat::cross_off_turns` crosses off its 8 hits per turn with one bounds check,
no entry switch and no exit chain, and the last turn's hits past the sub-block land in the next one, which
is filled (pre-sieve) before the current one is crossed off. The last sub-block spills past the segment
into an area of one sub-block that the next segment ORs into its first sub-block after filling it. A new
prime waits until the sub-block of its first hit is filled, crosses off the rest of that turn and joins
its class list. Small primes must be at most the sub-block and the segment (the variant kept the checked
tier for a segment narrower than the sub-block; the default caps the cutoff at the segment). Counts equal to the current code at 72 cases x 3 cutoffs (to the
64-bit ceiling, `--start`, `-s 70000`, 1-12 threads); `make test` passes; off, the build is the current
one instruction for instruction.

The fleet, cycles against the current code (wall on the i5-1235U), 3 interleaved rounds, medians; the
cutoff is a/b of the half-L1d sub-block (`--tune small`, 1/4 by default):

| | cutoff | 1e11, 1 thread | 1e11, all | 1e13 tail, all | 1e15 tail, all | 1e15 tail, 1 thread |
|---|---|---:|---:|---:|---:|---:|
| i5-11400F (12) | current code at 1/1 | 1.131 | 1.100 | 1.041 | 1.016 | 1.037 |
| | aligned, 1/4 | 0.947 | 0.931 | 0.945 | 0.966 | 1.003 |
| | aligned, 1/2 | 0.924 | 0.864 | 0.904 | 0.941 | 1.011 |
| | aligned, 1/1 | 0.904 | 0.822 | 0.883 | 0.924 | 0.948 |
| i7-4770HQ (8) | aligned, 1/1 | 0.900 | 0.868 | 0.904 | 0.927 | 0.926 |
| i5-1235U (12) | aligned, 1/1 | 0.850 | 0.913 | 0.898 | 0.931 | 0.925 |
| i7-620M (4) | aligned, 1/1 | 0.913 | 0.888 | 0.894 | 0.940 | 0.947 |

- 3 of 3 rounds below the current code everywhere at 1/1 but two dev PC tails (2/3). The current code
  at 1/1 costs 4-13% on the dev PC and moves -3.8..+3.5% on the Macs: the per-call entry and exit are what kept
  the cutoff at 1/4 ([entry](#small-cutoff-re-swept-with-the-cheaper-small-tier-the-whole-sub-block-on-e-core-majority-runs-kept-2026-11-16)).
  Aligned, the higher the cutoff the better.
- The i5-13500 (20 threads, a400545, `make benchmark-ab`, last 1e11 below N, 3 pairs, wall), 1/1 against
  the current code: 1e12 -16.0%, 1e13 -14.6%, 1e15 -10.8%, every run below every current one (2687 small
  primes against 763, sub-block 24 KiB).
- Up top, the default (4e314ab) against e4459d7 on the dev PC, 5 interleaved rounds, cycles: 1e16 / 1e17 /
  1e18 tails at 12 threads -4.5 / -2.2 / -3.0% (4/5, 4/5, 3/5 rounds below), and below the 64-bit ceiling
  (18446744004990074879; 5 threads, the memory cap) the last 1e9 / 1e10 -0.2 / -2.4%: no loss at the top.
- The 1235U at 12 threads already runs 1/1 (the E-core rule), so its default and 1/1 tie there and 1/2
  loses.
- With one thread per core the sub-block is the whole L1d: cutting at the whole sub-block (2/1 of the
  half-L1d value, 48K on the dev PC) is another -1.4 / -1.5% at 1e11 on 1 and 6 threads (3/3), a tie at
  the 1e15 tail. At 12 threads the whole-L1d sub-block with that cutoff loses 3-32%: the half-L1d
  sub-block under SMT holds.
- Against 13.0 at 1e11 on one thread: 1.16-1.17x in cycles on the dev PC and the 4770HQ (was 1.29-1.32x),
  1.05x on the 620M, 1.08x wall on the 1235U; at the 1e15 tail on one thread 0.90-0.97x on all four.

Kept as the only small tier, cut at the whole sub-block (the whole L1d with one thread per core) and
at most the segment; `--tune small=a/b` takes a/b of it. It replaces the 1/4 cutoff, the small-L2 rule
(1/2) and the E-core rule (1/1). The checked kernel (`cross_off`) stayed for the base-prime sieve until
that went by whole turns too (next entry).

The same in med64 (`ERA_M64A`, tried, removed): med64 primes up to half the segment by whole mod-30 turns
with the spill after the segment, merged after the fills. Instructions -10..-20%, cycles +0.7..+8% on
every machine (the 620M's tails -1.4 / -0.8%): med64 is bound by its L1 misses, not its instructions,
and the mod-30 turn crosses off the multiples of 7 that its mod-210 stepping skips (+16.7% hits). With
12 threads on the dev PC the aligned primes cost 37.1G against 42.1G for the whole tier before.

## Medium tier

`cross_off_medium` takes the primes above the med64 band (p >= seg_k_width / 6 by default; with at
most 256 KiB of L2 med64 takes the whole segment and this tier is empty) up to the sparse cutoff: a few hits per segment, one call per prime per segment, one list per
residue class. A prime is a byte position stepped through the 48 mod-210 multiplier phases by
one packed `PACK210[PR][w]` word, its state is struct-of-arrays (`dyn = (pos << 6) | w`, `qp`
as 1-byte deltas) with gated `prefetchnta`. Cost: 22 instructions per prime visit, 13 per hit;
bound by each prime's loop-exit mispredict and the pos -> table -> pos chain, not by hits.

### The base-prime sieve by whole mod-30 turns, in 64 KiB windows (kept, 2026-12-02)

`sieve_base_primes` crossed off the primes 167..isqrt(limit) (up to 65,536) with the checked kernel
(`cross_off`, the small tier's before 2026-12-01) in
32 KiB windows; at the 64-bit ceiling that kernel is ~3.1G cycles per run whatever the window: 48% of the
last 1e4 below 2^64 - 2^36, 12% of the last 1e9, 6% of the last 1e10, nothing from 1e11 up. The variant
crosses them by whole turns (`cross_turns_class`) in 64 KiB windows: the primes up to 32 KiB a
half-window at a time, the rest over the whole window; a turn's spill lands in the next half or in a
64 KiB area that the next window ORs in after its presieve fill. A prime whose turn lies wholly inside
the thread's part starts at that turn's base (the hits before its square are p*m with m < p, composite
anyway); one whose turn began before the part finishes it in the first window. The last window's spill
is dropped: the next part starts every prime from its own first hit. Bitmaps identical (hash of every
word) for 11 limits from 7 to 2^32 at 1, 3 and 12 threads; `make test` passes.

Dev PC, the base sieve alone (median of 5 calls, 3 interleaved rounds): limit 2^32 0.572 -> 0.325 s on one
thread (-43%), 0.19 -> 0.14 s on 6, 0.159 -> 0.122 s on 12 (the rank index and the odd sieve are serial);
limit 1e9 (N = 1e18) 0.089 -> 0.057 s on one, 0.024 -> 0.020 s on 12. End to end, 5 interleaved rounds,
against the current code:

| window | threads | wall | cycles |
|---|---|---:|---:|
| last 1e4 below the ceiling | 12 (5, memory cap) | -1.0% (3/5) | -15.4% |
| last 1e9 below the ceiling | 12 (5) | -6.4% (4/5) | -4.9% |
| last 1e10 below the ceiling | 12 (5) | -1.1% (3/5) | -2.7% |
| last 1e4 below the ceiling | 1 | -20.1% (5/5) | -19.6% |
| last 1e4 below 1e18 | 12 | -2.9% (4/5) | -7.1% |

Full counts tie (5 interleaved rounds, dev PC: 1e9-1e12 at 12 threads and 1e10-1e11 at one, -0.6..+0.6%
wall). Kept as the only base sieve (first as `ERA_BASE_ALIGN`); the checked kernel is gone. The
i5-13500 (20 threads, no memory cap) is unmeasured.

### The base-prime sieve past a 2 GiB bitmap: a prime's start wrapped to negative (fixed, 2026-12-11)

`count 1e22` crashed at once (found on the i5-13500). Each crossing prime starts at its first hit at or
past the part's start, as a byte position relative to the part, kept in 32 bits and read back signed
(a negative one is a turn begun before the part). A prime whose square lies more than 2^31 bytes past
the part's start wrapped to negative and was written as such: p^2 > 30 * 2^31, p > ~253,800, so
sqrt(sqrt(N)) past it, N > ~4.2e21. Those primes have nothing to cross in that part; the sieve now
stops at the first whose square is past the part's last number (the list is ascending). The bitmap at
limits 1e10, 7e10 and 1e11 gives primecount's pi at six points each; the main sieve ties primecount at
1e3-1e11 on 1, 5 and 12 threads. `count 1e22` then sieves the 4,118,054,813 base primes in 11.6 s on the
dev PC and stops for memory (11 GB in WSL against ~20 GB needed: the pi index ~6.7 GB, mu/lpf at
y = 2^31 ~8.6 GB).

### `cross_off_medium`: 4-way interleaved stepping (tried, reverted)

Four primes' independent chains in one loop, to hide mispredict/load latency (not SIMD;
AVX-512 is fused off on the i5-13500). cycles:u +13.2% at 1e11, +14.3% at 1e12: instructions
+25.6%/+30.8%, branch-miss rate barely moved, and a lane with fewer hits pays an `if (aN)`
check until the last lane finishes. Reverted.

### `cross_off_medium`: EratMedium-style 64-list restructuring

Reuse `cross_off<PR>` byte marking with 64 lists keyed by (class, entry phase), so the phase
switch is a compile-time jump per list. Attempt 1 (never committed): 1e12 -11.5% cycles:u,
1e13 only -5.3% while the cache-miss rate doubled; reverted on that trend. Attempt 2
(2026-09-25, fresh double-buffered rewrite, dev PC): 1e12 -5.8%, 1e13 **+3.25%** (instructions
-18.9%, cache-misses:u +95.8%). Closed for the whole tier: fewer instructions for more cache
pressure loses as the population grows. Later kept for a bounded sub-band only, as the med64
tier (entry on the 64-list restructuring scoped to a sub-band).

### `cross_off_medium`: mod-210 multiplier stepping (2026-09-24)

Medium primes are > 163 and the presieve always covers 7, so multipliers divisible by 7 are
redundant: stepping through the 48/210 phases coprime to 210 instead of 8/30 skips ~14% of
candidate hits (the sparse tier's big-wheel trick). A first version chained lookups through a
loaded "next" field and regressed despite fewer instructions; the kept one indexes by a
register phase `w`. cycles:u: 1e11 -2.6%, 1e12 -2.3%, 1e13 -0.13% (noise; a same-day
`seg_k_width` change had moved large medium primes to the sparse tier). Kept: never worse
than flat, no memory cost. Its bit-granularity tables were replaced on 2026-09-27.

### `cross_off_medium`: class-specialized layout (kept, 2026-09-24)

As primesieve's `EratMedium` (`crossOff_7/11/.../31`): PR is a template parameter, one list per
class (`medium_[8]` in `segment_sieve.hpp`, like `small_[8]`) instead of a flat list with a
runtime `ri`. The correction row becomes a compile-time offset, one multiply less per prime
per segment; the per-hit `qp * gap` stays (per-prime deltas over 48 phases would cost more
than 1-3 hits per segment recoup). 8 lists, no migration between them, unlike the 64-list
attempt. The population saturates once sqrt(N) passes `seg_k_width` (between 1e12 and 1e13
on the dev PC) and results have flipped sign across that point: measure both.

### `cross_off_medium`: mod-2310 stepping, considered, not implemented (2026-09-25, external review, Opus 5.5)

Mod-2310 (480 phases) removes ~9% more candidate hits, but the tables grew to ~30KB (sparse)
and ~17.3KB (medium), near the E-cores' 32 KiB L1d, and the sparse tier's 32-bit state would
keep 20 bits of `qp` (max prime ~31.46M < isqrt(1e15)), a correctness limit. Update
2026-09-30: the sparse half was kept once its entry became a 64-bit word and the table 15 KiB.
Update 2026-10-01, medium half tried and reverted: sharing `big::TABLE2310` (`--tune
medium2310`, `-t 12`): 1e13 tail -0.6% cycles, 1e14 tail +1.1%, 1e12 +1.0%. 9% fewer hits in
the largest tier (40% of dev PC cycles at 1e13) moved cycles by noise: it is bound by each
prime's loop-exit mispredict, not its hits. Don't retry for hit count alone.

### `cross_off_medium`: 2-ahead software prefetch (tried, reverted, 2026-09-25, follow-up session)

`perf annotate` at 1e13 put 66-67% of the loop's cycles after the segment store (~30% L1
misses), so hit N+2 was prefetched one iteration early, by a k/k1/k2 chain or by two-step
tables. Both cut the L1 miss rate (up to -10.8pp) and both cost ~10-11% cycles:u (+10.1% at
1e12, +11.8% at 1e13; two-step tables +5.8% to +11.4%): the extra lookups cost what the
latency saves. Reverted; closes software prefetch of the segment store.

### `cross_off_medium`: byte positions + doubled tables (kept, 2026-09-27)

At 1e12 on the dev PC medium ran 38% of all instructions at IPC 1.41, the one
instruction-bound marking tier (~17 instructions per hit).
- v1: byte position + per-(class, phase) mask, `s[pos] |= MASK210[PR][w]`, step
  `qp * DM210[w] + CORR210B[PR][w]`, instead of `k >> 6`, a variable shift and a 64-bit RMW.
- v2: tables hold two 48-phase cycles, the loop does `if (++w == 96) w = 48` (never taken with
  med64 on) and folds `w` once per call. ~11 instructions/hit. cycles:u 1e12 -3.3%, 1e13
  **-3.4%** (ABBA), instructions -11.8%; the gain grows with the tier's share of the run.
- v3: one `PACK210[PR][w] = mask | dm << 8 | corr << 16`, 2 loads per hit instead of 4.
  cycles:u -0.37% at 1e12, -0.5 to -1.1% at 1e13. Kept: same direction, one table not three.

`GAP_K210`/`ONFLY_CORRECTION210` were removed. `med64_limit` re-swept after v3: 1/12 stays.

### `cross_off_medium`: struct-of-arrays state + gated `prefetchnta` (kept, 2026-09-29)

Dev PC, 1e14 tail: medium had 43% of cycles and 40%/50% of L2/L3 misses, mostly on
`s[pos] |= mask`: the segment, evicted by the tier's own 8-byte-per-prime state (~1.1 MB per
thread, rewritten every segment; ~1 MB x 20 threads fills the i5-13500's L3).
- SoA: `dyn[i] = (pos << 6) | w` (rewritten) and `qps[i] = qp` (read-only, stays clean, no
  writeback); `pos` fits 26 bits, checked by `SegmentSieve`'s constructor.
- `prefetchnta` on both streams, 32 entries ahead, once per prime (not per hit), so they reach
  L1 without being allocated in L2.

cycles:u vs `8b0174e`, SoA / SoA + NTA: 1e12 tie / +0.8%; 1e13 tail -2.0% / **-6.1%**; 1e14
tail -5.2% / **-12.1%** (wall -13.8%). NTA only pays once the state overflows the caches, so
it is on when medium primes x 8 bytes exceed the per-thread L3 share (`MEDIUM_NTA_MIN_PRIMES`,
131,072 on the dev PC; `ERATOSTENES_MEDIUM_NTA=0/1` forces it).

### `cross_off_medium`: `qp` as 1-byte deltas (kept, 2026-09-30)

After SoA each prime still streamed 4 read-only bytes of `qp` per segment from L3/DRAM. Lists
are sorted by p and never reordered, and the largest same-class gap below sqrt(1e15) is
52 * 30, so `medium_qd_[pr]` holds `uint8_t` deltas from `medium_qp_base_[pr]` and
`cross_off_medium` does `qp += *qds` per prime (the hit loop is unchanged); activation throws
if a delta exceeds 255. 5 bytes per prime per segment instead of 8. Dev PC, ABBA vs
`c5ec94f`: 1e14 tail **-4.5%** cycles:u, 1e15 tail **-8.9%** mean / -4.5% min (L3 misses
-44%), 1e13 tail -1.2%, 1e12 tie. `MEDIUM_NTA_MIN_PRIMES` still assumes 8 bytes per prime
(re-measured: [next entry](#medium-prefetchnta-gate-re-measured-with-the-5-byte-state-kept-2026-10-09)).

### Medium prefetchnta gate re-measured with the 5-byte state (kept, 2026-10-09)

The gate turns the medium prefetchnta on at medium primes x 8 bytes >= the per-thread L3
share (131,072 primes on the dev PC), sized when the state was 8 bytes. At 5 bytes a gate
of share / 5 (209,715) would differ only where the medium tier holds 131K-210K primes: on
the dev PC, 12 threads at N ~7e12-1.4e13 (171,173 at 1e13, ~856 KB of state, under the
1 MiB share). Dev PC, `benchmark_ab.sh`, last 1e11 below 1e13, 8 interleaved pairs,
cycles:u:
- 12 threads, 171,173 medium primes (gate on): off is **+1.05%** median, +0.76% mean,
  lower in 0/8 sorted pairs. The prefetch still pays below the share.
- 6 threads, 99,137 medium primes (gate off): on is +0.74% median, -0.47% mean, 4/8:
  neutral, so no reason to lower the gate either.

Kept at 8 bytes per prime: share / 5 would switch it off where it wins ~1%.

### Medium tier in fixed-iteration bands, predicated hits (tried, reverted, 2026-10-02)

The data-dependent exit is one mispredict per prime per segment, 60% of the i5-13500's branch
misses at 1e14. Bands of primes sharing one fixed, predicated trip count (`--tune medband`)
cut branch misses by 51% (`-t 12`) and 45% (`-t 2`), but cycles rose +11% and +1.5%: ~11G of
mispredicts removed against ~+30G of predicated work. The exit mispredict is cheap, overlapped
with the s[pos] misses; the cost is work per hit. Reverted.

### `cross_off_medium`: two primes per iteration (tried, not adopted, 2026-10-04)

`cross_off_medium_pairs` (`-DERA_MED_PAIRS=1`, `make medpairs`) interleaves two consecutive
primes of a class while both are in the segment, to overlap their dependent chains. Dev PC
A/B: worse or noise everywhere (1 thread 1e12 +5.3%, 12 threads 1e13 +3.4%, both 4/4 worse):
the loop is bound by its exit mispredict and per-call cost, and the drains add exits. Kept as an
off knob until the 2026-10-07 cleanup removed it.

### `cross_off_medium`: per-hit phase-wrap test dropped when the plan bounds the hits (tried, neutral, reverted, 2026-10-05)

`perf annotate` at the 1e15 tail (dev PC): **22 instructions per prime visit, 13 per hit**,
two of them the `++w == 96` test, unneeded with med64 on (at most 7 hits per segment). A
`WRAP` template parameter chosen at plan time: instructions:u -0.9%, cycles:u equal, wall
+1.8%/+0.9% (overlapping). Two of thirteen per hit buy nothing on a mispredict- and
latency-bound loop. Reverted; the counts stay as the tier's cost model.

## Sparse tier

Base primes with about one hit per segment or fewer, on primesieve's EratBig design: each waits
as one packed 8-byte entry in the ring slot of the segment of its next hit, in chains of 4 KiB
blocks from pooled arenas (2 MiB huge pages with one thread per core). `process_big` drains one
slot per segment on a mod-2310 multiplier wheel, two entries per iteration in groups of 4, with
a segment-byte prefetch 16 entries ahead and the next block prefetched across the current one.
The code now lives in `src/sparse_tier.hpp`, class `SparseTier`, same method names.

### Sparse tier (original design, before the EratBig rewrite above): stepping-math attempts 1-5

Each sparse prime is scheduled into the future segment of its next hit (a ring of queues), so a
segment only looks at the primes due in it. Five attempts at removing the division by runtime p:
shared-table stepping (attempts 1, 3) and an AoS relayout (2) lost (attempt 3 at natural 1e13:
cycles:u +12.7%, its 24-byte per-prime state nearly tripled a randomly accessed array); storing
`m` (4, superseded) gave -3.0%. **Kept: attempt 5**, qp/pr recomputed by compile-time-constant
divisions and k+j packed in one word: proxy (1e12, `-s 500000`, 84% sparse) cycles:u -8.2%,
natural 1e13 wall -0.7%. All of it later replaced by the pooled blocks and the rewrite.

### Sparse tier: `process_big`/`process_sparse_bucket` split into its own noinline function

Inlined with the dense tiers, the function spilled a loop-invariant (`num_buckets_`): too many
values live at once. A `noinline` function gets its own register allocation: 1e12 with a third
of base primes forced sparse, cycles -5..-9%, IPC 1.07 -> 1.14-1.19. The call is skipped when
the run has no sparse primes. **Kept.**

### Sparse tier design, current: fixed-size pooled blocks (attempt 6)

The idx-indexed intrusive list gave way to fixed-size blocks from a pool, one chain per ring
slot, as in EratBig. The entry carries all its state, so re-scheduling copies it to the target
slot's tail block: draining and appending are both sequential, no pointer chase at random idx,
8 bytes per live entry (attempt 5 needed 12). Still the design; the entry was later repacked
into one 64-bit word (mod-2310 entry) and the blocks grown to 4 KiB.

### `SPARSE_BLOCK_ENTRIES` tuning: 1024 vs. 128

1024 entries (8 KiB, EratBig's default) won at natural 1e13 (-10.2% cycles:u) but lost +8.3% on
the forced-sparse proxy, whose many ring slots each held a mostly empty block. 128 (1 KiB) won
on both: proxy -8.4%, natural 1e13 cycles:u 23.16T -> 20.78T (-10.3%). **Kept**, superseded by
4 KiB on 2026-10-02. A block-size change must be checked in both regimes.

### Sparse tier attempts 7-10 (all tried, reverted)

- **7**: auto width rounded down to a power of 2 (slot division -> shift): cycles:u flat at 1e12
  and 1e13, cache-refs +12.9% at 1e13. Later a requirement of the EratBig rewrite anyway.
- **8**: prefetch `s[(it+4)->pos]`: cycles:u +3.5% / +1.5%; the L2-sized segment has no long
  miss to hide. (A 16-ahead version was kept on 2026-10-02 at 12 threads.)
- **9**: 4-way software pipelining: IPC up, but instructions:u +3.1% (remainder loop), cycles:u
  +1.1% both reps.
- **10**: primesieve v12.7's sliding window instead of the modular ring: proxy -0.25/-0.33%, natural
  1e13 +1.93%; the shift is paid on every call, and most calls have nothing due.

### Sparse tier: EratBig-style rewrite (adopted, 2026-09-24, isolated test of point 1 from an external review, Opus 5.5)

The original tier was swapped for an EratBig-style one: byte marking, a mod-210 multiplier wheel
(48/210 phases instead of 8/30; multiples of 7 land on composites the small tier's pass for 7
already crosses off), and pointer-aligned blocks (a tail on a block boundary means "full",
primesieve's `Bucket` trick, no count field). The slot math needs a power-of-2 segment width in
bytes (checked in the constructor, the width floored when the tier is used), so the rewrite's
numbers bundle that rounding, which alone was no win (attempt 7). Adopted; the small and medium
tiers untouched. The wheel became mod 2310 on 2026-09-30.

### Sparse tier: prefetch the next block of the chain, once per block (kept, 2026-09-27)

At E14+ the tier's state fits no cache (~15.6 MB per thread at E15) and a slot's blocks are
scattered (LIFO free list), so the streamer restarts at every block. `process_big` now issues
`prefetcht1` for the whole next block when it loads `next_blk`. Dev PC: 1e13 `-s 1000000`
(~20 MB, DRAM-bound) cycles:u **-7.6%**, IPC 1.10 -> 1.19; natural 1e13 -0.8%. **Kept**,
replaced by the spread version on 2026-10-04. Follow-up `prefetchnta` (2026-09-30): +6.1%
cycles, L3 misses +40%, reverted: a drained block is the next write target of another slot and
must still be in L2, or every rewrite pays an RFO.

### Attempt 11: shrinking the live entry from 8 to 7 bytes (tried, reverted, 2026-09-27)

On the theory that the tier is memory-bound (the E14 ratio gap grows with its population): idx 9
+ qp 21 + pos ~18-20 bits fit 7 bytes, with an explicit tail count per slot since 7 can't divide
a power-of-2 block. Correct, but on the proxy cycles:u **+10.4%**, instructions:u **+16.8%**
(identical across reps): the unaligned 7-byte stride defeats clean loads/stores. Code removed.
Don't re-propose a sub-8-byte entry without vectorized pack/unpack or an SoA layout.

### Segment processed in parts for the sparse tier (tried, reverted, 2026-09-29)

i5-13500 1e14 profile (primesieve = 100): the whole gap is in primes >= 6k, med64 ~+8 and sparse
~+5 (~20% dearer per hit than EratBig); excess slots 57% backend, 37% bad speculation. A 256 KiB
segment (server) helped sparse (-9.4%), small and presieve but hurt med64 (+9.4%) and medium (+44%).
Tried: keep 512 KiB, process presieve/small/sparse in `ERATOSTENES_SPARSE_PARTS` parts. Server:
parts=1 +3.1% cycles, parts=2 -0.6% vs the old binary; dev PC +4%. Reverted. Method note: the
restructuring had changed GCC's inlining; before an A/B of a structural change, `nm -C -S` both
binaries, diff the hot functions, and keep the previous commit's binary as a control.

### Sparse tier: `process_big` loads per hit, ~12 -> 5 (kept, 2026-09-29)

The hit loop is load-port bound and did ~12 loads per hit (entry as two fields, table row as 4
bytes, three spilled constants, `tail_.data()` reloaded behind the aliasing `s[pos]` store).
Now: `big::TABLE64` (one `uint64_t` per row, as `PACK210`), the entry as one 8-byte `memcpy`,
`tail_.data()` hoisted, the new-block path out of line (`new_block`, noinline). 5 loads per hit.
Dev PC neutral (no sparse primes to 1e13 at cutoff 1/1); aimed at the i5-13500, where
`process_big` is ~30% of cycles at 1e14 and ~39% at 1e15. **Kept**; the one-word entry is what
made mod-2310 possible.

### Sparse tier: mod-2310 multiplier wheel (kept, 2026-09-30)

All primes up to 163 are presieved, 11 included, so hits `p*m` with `11 | m` are redundant.
Stepping `m` mod 2310: 480/2310 = 0.2078 vs 48/210 = 0.2286 candidates, **-9.1% sparse hits**,
ground EratBig (mod 210) doesn't cover. Entry packing: `idx` (ri*480 + w) bits 0-11, `pos`
12-35 (log2(segment bytes) <= 24, checked), `qp` 36-63 (p up to ~8e9); `big::TABLE2310` is 8 x
480 rows of 4 bytes (`mask | dm << 8 | corr << 16 | next << 20`), 15 KiB, generated and
range-checked at compile time. A 16-bit-row table cost 43 instructions per hit vs 37; with the
next index stored it's 38. `process_big<bool W2310>`, mod-210 behind `--tune big2310=0` (removed 2026-10-07). Dev PC
(1.66M sparse at 1e15): 1e15 0.1% tail cycles:u -5.1% mean / -4.2% min, 1% tail -7.7% / -6.3%,
L3 misses -32% (the shared bucket stream shrinks for all tiers). Full 1e14 4185.20 s vs the
README's older 4530.74 s, ~3.5% from this. **Kept.** Not extended to medium (1-3 hits per
segment, no room for 480 phases) or med64 (a 480-case switch).

### Sparse tier: mod-30030 multiplier wheel (tried, reverted, 2026-10-11)

13 is presieved too: 5760/30030 = 0.1918 candidates against 0.2078, -7.7% sparse hits. Entry:
`idx` = class << 13 | phase in bits 0-15, `pos` in 16-35 (a sparse segment of at most 1 MiB,
what the automatic width gives on every machine), `qp` in 36-63; table rows `mask | dm << 8 |
corr << 13 | next phase << 18` (dm, corr <= 22) at class << 13 | phase, 8 x 8192 rows, 180 KiB
touched; the next idx is `(ent & KEEP) | (row >> 18)`, the same instructions per hit as mod 2310.
`make test` passed but for a forced 16 MiB segment (beyond 20 bits). Dev PC, 12 threads, last
1e11 below N, 4 pairs: instructions -3.4 / -4.8 / -5.7 / -6.4 / -6.5% at 1e14..1e18, cycles:u
**+3.7 / +4.8 / +4.8 / +4.0 / +7.0%**, every pair worse. The 15 KiB mod-2310 table lives in L1;
this one doesn't, so each hit's row is one more L2 access next to the segment byte and the ring.
A table small enough for L1 (per phase, plus small per-class tables) costs ~4-6 instructions per
hit, more than the ~3 the fewer hits save. Closed: the sparse wheel stays at 2310.

### Per-tier cycles against primesieve at `-t 2`, and the sparse tier's block size: 4 KiB (kept, 2026-10-02)

Dev PC, 1e15 tail, `-t 2`: below 2.1M the programs are even (83.7G vs ~82G); the gap is the
sparse tier, 57.9G at IPC 2.36 vs EratBig's ~43G at 2.84 (same instructions per hit). On the
i5-13500 they tie (process_big 38.3G vs ~35G), so the tier suffers where the segment is the
whole L2. Block size (`-DERA_BLK_BYTES`, cycles:u): 1e15 tail 4 KiB vs 1 KiB **-3.9%** at
`-t 2`, **-3.6%** at `-t 12`, 8 KiB worse than 4 KiB in both; 1e13 +0.9%. **4 KiB kept**: fewer block
boundaries, and the pool still fits beside the segment. Dev PC tails -5..-11% at 1e15-1e18,
Emerald Rapids sandbox -6..-8% at 1e16-1e18.

### Two more `-t 2` probes on the sparse tier and the presieve (both tried, neither kept, 2026-10-02)

- `--tune big2310=0` (3 KiB table vs 15 KiB) at `-t 2`: a tie (148.0G vs 146.4G); at `-t 12`
  mod-2310 keeps its -4%. The table isn't what lowers the sparse IPC. Default kept.
- `Presieve::fill` in one pass over 16 tables instead of 4 of 4: +2..+5.5%. Reverted.

### Sparse tier: two entries per iteration in `process_big`, and a segment-byte prefetch 16 entries ahead (both kept, 2026-10-02)

Like EratBig, two entries per iteration: both loads, table rows and segment RMWs before either
push, pushes in order (a shared slot's second push reads the first's tail). Dev PC cycles:u:
`-t 2` -2.2% (1e15) and -1.4% (1e18), a tie at `-t 12`; 4 per iteration lost to register
pressure (`ERA_BIG_UNROLL`), so 2. Prefetching the segment byte of the entry `ERA_BIG_PF` = 16
ahead (`pos` is in the entry): `-t 12` 1e15 -2.3..-3.3%, 1e18 -5%, every run below every PF=0
run; a tie at `-t 2`, where the segment sits in L2. Both **kept**. Running the sparse tier
before med64/medium: L2 misses -7%, cycles -1.4% / +1%, not kept.

### Sparse tier: next-block prefetch spread over the current block (kept, 2026-10-04)

`perf annotate` put **22% of `process_big`'s cycles on the next-block prefetch**: 64 `prefetcht1`
in a burst at each 4 KiB boundary overflow the miss queue and stall. Spread instead
(`ERA_BIG_PFSPREAD`): during entries 0..255, prefetch line idx/4 of the next block. Dev PC, 12
threads, every B below every A: -4.8..-5.3% at the 1e14-1e17 tails, -6.6% at 6 threads; cycles:u
-3..-4.4% with +3.4% instructions. i5-13500: neutral at 1e14-1e16, -1.1% / -2.3% at 1e17/1e18.
i5-3470: **-3.9%** (3/3). **Kept**; refined by the groups of 4 on 2026-10-06.

### Sparse ring arenas as 2 MiB huge pages, with one thread per core (kept, 2026-10-04)

The ring's active write set grows with isqrt(N) (~1024 tail blocks, 4 MiB of pages at 1e18).
Smaller blocks lost (1 KiB +11.7%, 2 KiB +1.3%). Arenas as 2 MiB `MADV_HUGEPAGE` regions, dev
PC: 2 threads -12.1% at 1e18 (1e10 window), -2.9% at 1e17; 12 threads +10.5% in one round,
-1.0% in another. So tuning.hpp turns them on with one thread per core only (`--tune huge=1|0`
forces). Turning them off costs +1.2..+6.5% on the Emerald Rapids sandboxes and +4.1% on the
i5-3470 at 2 threads; forcing them on the i5-13500 at 20 threads costs +20.4%. **Kept.**
Prefetching the push target (`ERA_BIG_PFPUSH`): +8.9..+10.7% at 2 threads, never on (removed
2026-10-07).

### Sparse tier: marking a prime's further hits in the same segment in a loop before re-filing it (tried, reverted, 2026-10-04)

EratBig marks a prime's hits in a loop and re-files once per segment; `process_big` re-files
after every hit. `-DERA_BIG_LOOP=1`: +14.9% / +10.5% at 1e14/1e15 (2 threads), +19.6% at 1e18
(12 threads). The re-file keeps every hit in the batched two-entry stream; the loop is a
dependent chain with a data-dependent exit. Reverted; the A/B flag was removed on 2026-10-07.

### Sparse tier: `process_big` is issue-bound at 12 threads; the ring's wrap mask and the spills are what is left (open, 2026-10-05)

~47 instructions per hit at ~20 cycles per hit per core at 12 threads: **instruction-bound with
HT**, latency-bound with one thread per core. 21 live values for 15 registers (stack reloads of
`tails`, `bmask`, `modsb`, the next block). Done, by callgrind on the laptop (i5-1235U, WSL2):
- **Wrap mask dropped, kept**: `head_`/`tail_` hold 2 x num_buckets_ slots, a hit files into
  `cur_segment_ + ahead` unmasked, `wrap_ring()` copies the upper half down once every
  num_buckets_ segments. -2.2% Ir; i5-3470 instructions:u -2.7..-3.5% at 1e14-1e17, cycles:u
  -0.5..-2.7% at 1e15-1e17 (1e14 a wall tie); i5-13500 -6.3% cycles at 1e17. No machine loses.
- `tails_cur` (tail array + cursor as one pointer) -2.2% Ir; `bzhi` for `pos & modsb` (BMI2
  only) plus an unconditional spread prefetch (a chain's last block points at itself): together
  223.6 M -> 211.1 M Ir (-5.6%). Committed, in today's code. `ERA_BIG_SUBSHIFT` +1.1% Ir,
  rejected.
Register allocation here is a lottery: every change needs its own callgrind and asm read.

### Sparse tier: `process_big` in groups of 4 entries, no per-iteration edge tests (kept, 2026-10-06)

15-19 of the 82-86 instructions per pair of entries were block-edge tests paid every iteration
(spread `idx < 256`, the `end` test before the segment prefetch). `ERA_BIG_FASTBLK`: the number
of groups of 4 whose 16-ahead neighbours stay in the block is computed once per block; the first
min(groups, 64) groups also prefetch line g of the next block, the last entries go through the
plain pairs. ~37 instructions per hit, `process_big<true>` **-11.4% Ir**. Wall: i5-3470 (one
thread per core) -0.54..-1.94% at 1e15-1e18; i5-13500 (20 threads) -1.2% / **-4.7%** / -1.6% at
1e16/1e17/1e18 (1e15 within noise); the claude.ai sandboxes gain at 1e16-1e18. **Kept**
(the only path since the 2026-10-07 cleanup). Leftovers: the spread's line pointer and one table row still go through the stack.

### Sparse tier: `process_big`'s last spills out of the loop (tried, neutral, 2026-10-11)

GCC kept `log2sb` in two registers (one for `shrx`, one zero-extended for `bzhi`) and reloaded
`tails_cur` from the stack once per entry. `log2sb` as `uint64_t` with a 64-bit `bzhi` index
(`__builtin_ia32_bzhi_di`) kept `tails_cur` and the spread's line pointer in registers: the spread
loop went from 156 to 149 instructions per group of 4 entries, 1 stack access instead of 7; callgrind
(1e9 window below 1e17, one thread, built without AVX-512 for valgrind) `process_big` 2.711G -> 2.673G
Ir (-1.4%). Dev PC, 12 threads, 4 pairs: instructions -0.94% / -1.23% at the 1e15 / 1e17 tails,
cycles:u +0.39% / -0.74%, overlapping. Not adopted: the reloads hit L1 and overlap with the misses.

### Sparse tier: the ring's pushes through write-combining lines and non-temporal stores (tried, reverted, 2026-11-25)

A push writes 8 bytes into the tail block of one of the ring's slots (~900 ahead at 1e18). The line
it lands on left the caches long ago, so the store is a read for ownership from DRAM. Prototype
(`-DERA_BIG_WC=1`, lines of `ERA_WC_LINES` x 64 bytes, 4 by default): each slot has its own line;
the push that fills it streams it whole to the block with non-temporal stores (AVX-512, AVX2 or
SSE2) and starts it again. The hot path costs what it did: a pointer bump and a test on 256 bytes
in place of 4096. The blocks' entries start at a whole line (480 of them instead of 510), and the
entries left in a slot's line when it is drained are processed last.

Dev PC (i5-11400F, WSL, quiet), 1e11 windows above N (5e10 at 6 and 4 threads, 1e10 at one), 4-5
interleaved rounds, cycles:u against the current code, 256-byte lines:

| threads | 1e14 | 1e15 | 1e16 | 1e17 | 1e18 |
|---|---:|---:|---:|---:|---:|
| 12 | +0.8% | +0.1 / -0.1% | -1.5 / -2.7% | -3.5 / -3.4% | -5.2 / -7.2% |
| 10 | | | | -5.0% | -3.2% |
| 8 | | | +2.0% | +0.8% | -0.5% |
| 6 | | | | +2.6% | +0.1% |
| 4 | | | | +7.4% | |
| 1 | | | | +11% | |

At 12 threads 4-5 of 5 rounds are below from 1e16 up (wall -5..-8%); it loses with one thread per
core. Instructions +2..+3%. By tier at 12 threads and 1e17 / 1e18:
med64 -12 / -10%, medium -9 / -8%, `process_big` -8 / -18%, but the flush itself (`flush_line`, out
of line) is +11.5 / +24.9 Gcycles, and the total is -4.4 / -6.5%. Per hit in `process_big` at 1e18:
L3-miss stalls 5.1 to 2.4 cycles, fill buffers full 4.6 to 2.6, dTLB store walks 0.67 to 0.05. So
the sparse tier stops holding the fill buffers and the cache that its SMT sibling's med64 and medium
want ([why med64 got dearer up top](#cycles-per-hit-against-primesieve-1218-on-the-dev-pc-and-where-med64-gets-dearer-up-top-measured-2026-11-24)).

- 64- and 128-byte lines lose (12 threads, 1e17 / 1e18: +5.6 / +1.9% and +1.5 / -3.4%, first
  version); 512 bytes is no better (-1.4 / -1.5 / -4.6% at 1e16 / 1e17 / 1e18 against -1.5 / -3.5 /
  -5.2%). A test of the pointer against the line's end per push, in
  place of the test after the bump, costs +10% instructions.
- `prefetchnta` on the next block read (ERA_WC_NTA) +3.2 / +3.7 / +0.6% and the free blocks as a
  queue (ERA_WC_FIFO) -2.3 / -0.9 / -4.6% against the current code at 1e16 / 1e17 / 1e18, the
  plain line -2.7 / -3.4 / -7.2%: neither kept (the pair +9 / +16 / +9%).

The laptops (2026-11-25, native Linux, fans at max, no throttling, 24/24 counts equal on each,
interleaved rounds, 256-byte lines against the current code). Macs: cycles:u, the 4770HQ 1e11
windows (5e10 at 4 threads) x4, the 620M 5e10 (2e10 at 2 threads) x3:

| cycles:u | 1e15 | 1e16 | 1e17 | 1e18 |
|---|---:|---:|---:|---:|
| i7-4770HQ, 8 threads | +1.8% | +2.4% | +2.7% | +1.1% |
| i7-4770HQ, 4 threads | | | +4.2% | |
| i7-620M, 4 threads | +2.9% | +3.3% | +3.8% | +4.0% |
| i7-620M, 2 threads | | | +7.0% | |

No round below the current code in any cell. 128 and 512 bytes lose too (4770HQ +2.2..+7.9% and
+1.3..+5.2%, 620M +1.3..+10.3% and +6.6..+11.1%). The 620M slept 83 minutes in the middle of round
2; the three runs it caught (1e17 and 1e18, 4 threads) are out of the figures.

i5-1235U, wall (the events add both core types), 1e11 windows at 12 threads, 5e10 at 6, 4 rounds
(1e15 the last 3: the first runs were in the burst regime):

| wall | 1e15 | 1e16 | 1e17 | 1e18 |
|---|---:|---:|---:|---:|
| 12 threads | -2.8% (3/3) | -4.4% (4/4) | -6.1% (4/4) | |
| 6 threads | | | -2.0% (4/4) | -2.9% (4/4) |

The 1235U pinned to one core type with `taskset`, cycles:u raw (one PMU), 2e10-5e10 windows, 5 rounds: P-cores with
SMT (4 threads on 2) -2.3% at 1e16 and -1.4% at 1e17 (4/5, 5/5); P-cores, one thread each, 1e17 +2.9% (0/5);
E-cores, one thread each, -4.3% at 1e16 and -4.2% at 1e17 with 8 threads (5/5), -2.8% at 1e17 with
the 4 of one cluster (5/5). The E-cores are the case the dev PC could not show: they gain with no
sibling, not profiled (they share a 2 MiB L2 among 4 threads).

So the threads per core do not say by themselves where it wins: the 4770HQ and the 620M run 2
threads per core and lose, and the dev PC and the 1235U's P-cores lose with one and gain with two.
Not isolated: the Macs have 10 fill buffers per core and DDR3, the 4770HQ also a 128 MiB L4; the
620M stores 16 bytes at a time and the 4770HQ and the 1235U 32, so width alone does not split them.
A rule needs more than the topology: the core's generation, or a measurement at startup.

The i5-13500 (6 P-cores with SMT and 8 E-cores, the 1235U's core types; 20 threads, f3388c1, `make
variant` against the same build without the flag, `make benchmark-ab`, last 1e11 below N, 3 pairs
after the warm-up, wall, counts equal) does not follow the 1235U:

| wall, prototype against current | 1e16 | 1e17 | 1e18 |
|---|---:|---:|---:|
| median | +0.7% | +0.6% | +2.0% |
| mean | +1.5% | +0.4% | +1.1% |
| sorted pairs below | 0/3 | 0/3 | 1/3 |
| spread of the current code | 1.6% | 2.5% | 0.5% |

The runs overlap at every height, so it is a tie with nothing to show for it (at 1e18 one of the three
prototype runs, 6.44 s, was below every current one), and a gain of the 1235U's size is out. Not
isolated: the machines that gain (the dev PC and the 1235U) might be the ones short of memory
bandwidth per thread; no counter here, and perf is not available on the server.

Reverted: it wins on 2 of 5 machines, ties on 1 and loses on 2, and no rule seen so far tells them
apart. `make test` passed with it on. The code (`ERA_BIG_WC` in src/sparse_tier.hpp) is in f3388c1.

## Activation and the medium/sparse cutoff

Today a base prime goes to the sparse tier from `seg_k_width` times 1/1 below the sparse regime and 5/8
inside it, or 1/2 or 1/4, whichever of two gates lowers it more: the per-thread L2 share (inside the sparse
regime only: 1/2 from 512 KiB, 1/4 from 1 MiB) and the L3 per active thread (L3 / min(threads, sharers):
1/2 from 1.5 MiB inside the sparse regime, 1/4 from 4 MiB, also below it when an octave of base primes
lands in the sparse tier); `--tune sparse` overrides. Sparse primes are a bitmap on the wheel that activation walks with ctz, bounded by one isqrt
per segment; deriving `p` from the bitmap index (`ERA_ACT_IDX`) is on only with BMI2; the 64-bit division
stays (the alternatives below were removed in the 2026-10-07 cleanup).

### EratBig-style sparse tier: forcing a power-of-2 segment width, and `sparse_limit = seg_k_width/4` (all attempts reverted)

The EratBig-style sparse tier needs the segment width in bytes to be a power of 2 (slot math by
shift/mask); the width is forced only when `base_limit >= seg_k_width`, i.e. when some base prime will
actually be sparse, and left as auto-tuned otherwise. On top of it, an external review (2026-09-24)
proposed `sparse_limit = seg_k_width/4`, after primesieve's EratMedium/EratBig split: the medium primes
closest to `seg_k_width` touch their state most segments for no hit. Dev PC (i5-11400F, 256 KiB segment
then), cycles:u: 1e12 -1.0%, but 1e13 **+3.8%** (medium 152886 -> 40665, sparse 72036 -> 184257, 2.6x;
cache-misses:u +92%). The unchanged retry (2026-09-25) gave +8.2%. With `BLK_BYTES` 1024 -> 4096 (512
entries per block) 1e12 won in wall (~30.8-31.0 s vs ~31.3-31.5 s) but 1e13 still lost, non-overlapping
(437.60 / 489.73 s vs 415.33 / 430.17 s). Reverted three times; the suspected cause, never isolated, was
the 2.6x bigger sparse population's footprint in the ring, which block size does not shrink. Superseded
in part: once the segment was doubled, the cutoff was lowered under cache gates (the later server-gap, 1/4
from 1 MiB and one-thread-per-core entries); the dev PC at 12 threads still keeps 1/1.

### Medium/sparse cutoff raised above `seg_k_width` (tried, reverted, 2026-09-27)

The cutoff compares a prime's value with `seg_k_width`, a width in wheel indices, while a segment spans
`seg_k_width * 30/8` numbers: on a 256 KiB segment the sparse primes between 2.1M and 7.86M still hit
every segment 1-3 times, which looked like work for the cheaper byte-position medium tier. Raised through
an `ERATOSTENES_SPARSE_NUM/_DEN` multiplier, last 1% of 1e14, cycles:u (control 2.910T / 2.890T): 1.5x
+1.3%, 2x +5.9%, 3x +21%, 4x +39%, counts identical. Monotonically worse: the sparse tier handles 1-3
hits per segment fine, while a medium prime pays a fixed cost every segment (8-byte state read and
write, ~0.5 loop-exit mispredicts per call at 1e14). Reverted; `p < seg_k_width` stays as the upper end.

### i5-13500 server gap vs primesieve: medium-tier call count, sparse cutoff 1/2 gated on per-thread L2 (2026-09-28)

The dev PC was below primesieve at every N (0.92-0.98x); the server (i5-13500, 6P+HT + 8E, 20 threads,
Docker only) was not, and the gap grew with N: 0.98x at 1e12, 1.05x at 1e13, 1.14x at 1e14.

- **Method.** A 1% `ERATOSTENES_START` tail gets ~1.5 chunks per thread and leaves cores idle (9.7 of 12
  busy): the earlier 1.19-1.29x wall tail ratios were mostly that artifact. Decide on 10% tails (idle
  1.6%, 1.18x) with ABBA; even cycles:u moves with the idle share on an HT machine. The suspected
  per-chunk setup cost was refuted on the dev PC (72 -> 288 chunks: ~4 ms each; the 9 -> 72 jump was
  idle cores turboing the busy ones): ~0.01% of a full run.
- **Ruled out:** work distribution (idle 1.6-2.1%); hybrid cores (cycles 1.14x on both `cpu_core` and
  `cpu_atom`); E-core contention (P-cores alone already +18% cycles:u, 19.37e12 vs 16.45e12); segment
  size (no width closes it, 512 KiB stays).
- **L2 misses are a symptom.** LLC-loads 14x primesieve's (L2 hit 95.0% vs 99.7%); a 256 KiB segment
  cut them -84% but cycles:u went **+5.2%**: the scattered segment stores overlap (memory-level
  parallelism).
- **TopDown:** bad speculation 2.13x primesieve's, ~70% of the net gap, all of it branch mispredicts.
  By tier, medium alone has 9.11e9 mispredicts (0.54 per call), more than all of primesieve (7.61e9;
  EratMedium ~0.66 per call). The loop is fine, the call count is not: medium + med64 = 295k primes x
  63.6k segments = 18.8e9 calls, 2.4x primesieve's, because our medium tier runs down to ~1 hit per
  segment (`p < seg_k_width`, 4.19M) where EratMedium stops at ~2.7 (1.57M here).
- **Cutoff sweep** (lowering only, `ERATOSTENES_SPARSE_NUM/_DEN`), 1% tail of 1e14, P-cores, cycles:u:
  3/4 -3.9%, **1/2 -6.0%**, 3/8 -5.3%, 1/4 -1.1%: U-shaped, below 3/8 the per-hit bucket cost wins.
  The 10% tail ABBA: **-2.3% cycles:u, -2.5% wall**, mispredicts -27% (medium now 4.76e9, below
  EratMedium's 5.17e9); gap 1.173x -> 1.146x. 1e15 (5% tail ABBA, ~47 min per run): +0.2% cycles:u,
  -0.4% wall, a tie (the 0.1% tail's +5.6% wall was the tail artifact; sys < 0.5 s). Full 1e13, 20
  threads: -0.04%, a tie. Full machine at 1e14 (10% tail): **-1.8% wall**.
- **The dev PC disagrees:** full 1e13 -2.4% and full 3e12 -1.2%, but the 1e14 10% tail **+8.7%** at 12
  threads, so the briefly-kept default 1/2 was reverted. Pinned `-t 6` (one thread per core): +0.1%, a
  tie. L2 per thread fits every point (256 KiB loses, 512 KiB ties, 640 KiB wins); L3 per thread does
  not (the server's 1.2 MiB per thread wins, the dev PC's 1 MiB loses).
- **Adopted, gated:** 1/2 when `sparse_regime` and the smallest detected per-CPU L2 share is >= 512 KiB
  (i5-13500 on, i5-11400F off). The threshold sits on the measured tie point; 384 KiB is unmeasured.
- Side results: a med64_limit re-sweep at 1e14 was flat inside the ~4% noise of the 1% tail; at 1e15
  `process_big` is 39.1% of cycles:u and half of it is the `s[pos] |= mask` byte RMW into the segment.

Later refined by the 1/4 step from 1 MiB of L2 and by the L3-per-active-thread gate.

### Activation cost at the top of N (2026-10-02)

At the last 1e11 below 1e18 (dev PC, 12 threads) the sieve was ~9% faster than primesieve per wheel
index but paid ~1.6 s more fixed cost (T(W) = F + c*W: F 3.6 s vs 2.0 s): 0.45 s of single-threaded
base-prime phase and ~1.5 s per thread activating 50.5M sparse primes (29 ns, ~130 cycles each).

- Kernel time (10.6 s sys vs 14.4 s user on a 1e9 window, 1.42M page faults from the 406 MB bucket pool
  per thread): primesieve holds the same entries and pays the same.
- Transparent huge pages for the pool: faults 1.42M -> 0.22M but wall 2.3 s -> 4.3 s (direct
  compaction, 12 threads at once). Reverted.
- Batches of 16 with a write prefetch of each target bucket tail: 28-35 ns vs 30-33. Reverted.
- **Kept (e1b177a): base primes as a bitmap on the wheel.** The sparse tier is a run of the bitmap
  (`SparsePrimes`) that activation walks with ctz: 33 MB instead of 406 MB at N = 1e18, sieved in 0.12 s
  instead of 0.41 s, 20-22 ns per prime instead of 23-31. Last 1e10: 1e17 2.29 -> 1.83 s (-20%), 1e18
  3.75 -> 3.30 s (-12%), ~0.45 s; on the 1e11 window a tie within noise.

### Sparse cutoff 1/4 from 1 MiB of L2 per thread (kept, 2026-10-03)

Operators' 2-vCPU VMs (no SMT; Emerald Rapids with 2 MiB of L2 per vCPU, the Xeon 2.80 with 1 MiB),
e379255, last 1e11 below 1e14 and 1e15, x2: `--tune sparse=1/4` against auto (1/2) was -5% at both tails
on the clean Emerald Rapids (4/4) and -2..-4% on the Xeon 2.80. The i5-13500 (640 KiB per thread) had
1/4 behind 1/2 (cycles:u -1.1% vs -6.0% at 1e14, +6.2% vs +0.2% at 1e15) and the dev PC at `-t 2` tied
them: the bucket ring's extra blocks want room in L2. So the per-thread L2 gate got a second step:
**1/2 from 512 KiB, 1/4 from 1 MiB**; the dev PC, i5-13500 and i5-1235U are unchanged, and the startup
log prints the cutoff and why. Confirmed on 691509d (1/4 as default): 1/2 is +3..+4% on the clean
Emerald Rapids, +2.5% on the Xeon 2.80, +2.4% on the noisy host. Tails there: the clean Emerald Rapids
had all six under 1.00x for the first time (0.90-0.99x), the Xeon 2.80 1.02-1.16x. Open side thread: on
the Xeon 2.80 the 1 MiB segment (segment ceiling lifted) on top of 1/4 is -3.2% / -3.8% (4/4), so the
ceiling's `L2 / 2` term has two rounds against it and one for it; next, the same test at 1e16-1e18.

### One thread per core: the medium tier's per-call cost, and the sparse cutoff by active threads (2026-10-03, evening)

`perf record` at `-t 1`, dev PC, last 1e10 below 1e13 (512 KiB segment, no sparse tier yet): 15.39G
instructions / 9.61G cycles (IPC 1.60) against primesieve's 17.00G / 8.22G (IPC 2.07), 1.18x wall. The
whole gap sits above p = 6K (11.9G instructions / 7.52G cycles vs 13.4G / 5.90G): 197,708 medium primes
walked in each of 636 segments, 126M calls at ~60 instructions and ~34 cycles, where EratBig takes the
primes above 786K at IPC 3.6 with no per-segment cost. Lowering the cutoff on the dev PC pays a lot with
1-2 active threads (`-t 1`: 1/4 -10.5% at 1e13, -12.4% at 1e14; `-t 2` 1e14: 1/2 -19.9%, 1/4 -13.8%),
fades at 6 and hurts at 12 (1/4 +13.9% / +13.0% at 1e13 / 1e14): every optimum fits "L3 per active
thread", never looked at by the L2 gate.

- **Kept: the L3-per-active-thread gate** (tuning.hpp): 1/4 when the L3 (sysfs, cpu0's) divided by
  min(threads, its sharers) is >= 4 MiB; below the sparse regime only when an octave of base primes
  lands in the sparse tier (`base_limit >= 2 x seg_k_width / 4`; the power-of-2 fixup handles the new
  sparse tier). Dev PC against the old 1/1: `-t 1` 1e13 -10.0%, `-t 2` 1e13 -10.6%, 1e14 -9.2% (4/4).
  This step stays off at `-t 6`/`-t 12`, on the i5-13500 (1.2 MiB per thread; 1/4 there at 1e13 is
  +3.2%, 3/3), the HT laptops and the 2-vCPU Xeons at 1e13.
- **The 1/2 step, from the i5-3470 tower** (Ivy Bridge, 4 cores, no SMT, 256 KiB L2, 6 MiB L3, the first
  one-thread-per-core metal; tails 0.92-1.01x, counts 1.05-1.14x behind): 1/2 beats 1/1 at 4 threads
  (1.5 MiB each: 1e14 -5.1%, 4/4) and 2 threads (3 MiB: -4.6% / -3.5% at 1e13 / 1e14, 4/4), 1/4 is
  behind 1/2 everywhere. So **1/2 from 1.5 MiB of L3 per active thread**, inside the sparse regime only.
  The dev PC at 6 threads (2 MiB each) now gets it: 1e14 -2.1% / -3.5% (4/4 both), 1e15 noise.
- Refuted the same evening: `-DERA_MED_BANDS=1` (+4..+13% on three Emerald Rapids hosts, +9.0% on the
  i5-13500 at 1e14; an A/B knob only) and the 128 KiB segment on the i5-13500 (+6.5% / +5.4%).
- The tower's dense-regime loss is not the ISA (`-march=ivybridge` on the dev PC: +1.7% / +2.4%), the
  cutoff (1/4 at 1e12: +1.1%, a wash), the segment or the sub-block (16 KiB: +3.7%, 6/6 worse); the one
  knob that moved it is `med64=1/6` (-3.8%, 6/6). **Kept 2026-10-04: med64 default 1/12 -> 1/6**: the
  Cascade Lake -0.8% / -2.8% (overlapping), a tie on the i5-13500, the dev PC's full 1e12 count 23.51 /
  23.93 s vs 24.17 / 25.41 s; 1/4 on the tower (-4.3%) shows the gain saturating at 1/6.

### Sparse cutoff 5/8 in the sparse regime without a cache gate (kept, 2026-10-11)

Where neither gate lowers it (the dev PC at 12 threads: 256 KiB of L2 and 1 MiB of L3 per thread) the
cutoff stayed at 1/1, since 1/2 was +8.7% there at the 1e14 tail on 2026-09-28. The sparse tier has got
cheaper per hit since (mod 2310, 4 KiB blocks, the spread prefetch, groups of 4) and the sweep moved.
Dev PC, 12 threads, last 1e11 below N, cycles:u against 1/1, 3 pairs:

| cutoff | 1e14 | 1e16 |
|---|---:|---:|
| 1/2 | -2.85% | -0.22% |
| 5/8 | -2.96% | -1.23% |
| 3/4 | -1.68% | -1.90% |
| 7/8 | -0.15% | -0.25% |

3/4 with 4 pairs: 1e15 -1.17%, 1e17 -1.35%, 1e18 -0.06% (overlapping). Head to head, 5 pairs, 3/4
against 5/8: +0.55 / -0.18 / +0.77 / +0.86 / +3.16% at 1e14..1e18. 5/8 against 1/1, 5 pairs: 1e13
-0.73%, 1e14 -2.10%, 1e15 -1.41%, 1e16 -1.58%, 1e17 -2.00% (5/5 each), 1e18 -1.81% (3/5). The primes
from 5/8 of the width up have about one hit per segment. **Kept:** 5/8 inside the sparse regime when
neither gate applies (chunks below narrow² keep the narrow configuration and 1/1); the new default
against the old build: 1e15 -2.32% (3/3), 1e16 -3.11%, 1e17 -0.97% (5/5 each); `make test` OK. The
gated machines are unchanged, and one step lower doesn't pay there: 3/8 against their 1/2, last 1e11
below 1e14 / 1e16 / 1e18, 4 pairs: i5-3470 cycles:u +0.37 / +0.63 / -0.07% (instructions +1-2%),
i5-13500 wall ~0 / -0.59 / -0.78%, i5-1235U wall ~0 / -0.24 / -0.26% (both 1e14 rows broken by the
boost window: `benchmark_ab.sh` had no warm-up, and on the hybrids it fell back to wall time, both
fixed since). The 1/2 step stays.

Re-swept at 6f6bd70 (dev PC, 12 threads, quiet machine, 1e11 windows above N, 8 interleaved rounds,
cycles:u against the automatic 5/8, 2026-11-24): 3/4 +0.20% / -2.13% / -0.40% and 1/1 +1.21% /
-0.99% / +0.03% at 1e16 / 1e17 / 1e18. A first sweep the same day, with the machine in use (wall
spread 14-27%), gave 3/4 +0.8% / +1.0% / -2.2% / -1.8% at 1e15..1e18. Spread between rounds 2-7% in
cycles. 1e17 repeats (-2.1% twice) but not the 1e16 and 1e18 around it, and the October head to head
had 3/4 +0.86% there: 5/8 stays.

### Activation at the top of N: the integer division is not the cost (tried, reverted, 2026-10-04)

`--debug-idle` prints the activation cost per base prime: dev PC, 1e18 tail (50.8M primes), 2 threads,
12.6 ns per prime, 0.64 s per thread (19% of a 1e10 window, 2% of a 1e11 one). Replacing the `ceil(start
/ p)` integer division with a double division and a +-1 fixup made it **16.6 ns (+32%)**, counts
identical. On Rocket Lake the divider is already fast and the ~40 cycles per prime are the push into a
random ring slot (a cache miss per prime), which primesieve pays too. Reverted; the check on old cores (Nehalem,
Ivy Bridge) followed the same day.

### Activation at the top of N on old cores: 83 ns per prime on Nehalem, two flags to split it (open, 2026-10-04)

The i7-620M (Nehalem) measured **83.0 ns per prime at 2 threads and 128.7 at 4** at the 1e18 tail,
against 11.6-12.6 on the dev PC. Two default-off flags split the suspects, counts identical with each:
`-DERA_FPDIV=1` (double division with exact fixup in `file_sparse`; dev PC 16.2 vs 11.6 ns) and
`-DERA_ACT_BATCH=1` (pushes staged and flushed grouped by `slot >> 6`; later rewritten as one 512-entry
buffer per group of 64 slots, dev PC 13.4 vs 11.5 ns).

- FPDIV: 0.0 / -0.1 / +0.4% on three Xeon @2.10GHz VMs, -0.4% on the Mac, +1.2% on the i5-3470 (20.0
  ns per prime at 2 threads, 24.8 at 4), all overlapping. **The division is closed everywhere.**
- ACT_BATCH: +0.6..+1.6% on the VMs (+8.2%, 3/3, on a 1e10 window: a fixed ~6 ns per prime), +3.1% on
  the Mac, +0.3% on the i5-3470; the per-group version **+7.7% (3/3)** at the i5-13500's 1e18 tail, where
  activation weighs the most (18.6 ns per prime at 20 threads vs 7.6 at 6, ~12% of the tail). Closed.
- `-DERA_BLK_COLOR=8` (cache-set aliasing of the ring's tail lines, starting each block 0-7 lines past
  its header): dev PC -2.7% on a 1e10 window but +1.9% on 1e11, i5-13500 **+6.3%**, i5-3470 +3.1%,
  Cascade Lake -1.4%. Refuted: the aliasing confines the ring's write stream to 1 of 64 L1 sets and 8
  of 512 L2 sets during the sieve phase, a free cache partition; only the activation would gain.
- **Resolved: it is the clock.** `perf` on the i7-620M: 53.8% in `activate`, 0.3% kernel, 94 cycles per
  prime, and 1.16 GHz measured (the battery-less MacBook's SMC caps the CPU). Every Mac number is a
  1.2 GHz Nehalem, primesieve's too, so the ratios stand. The three flags stayed as off knobs until the
2026-10-07 cleanup removed them.
- **2026-10-16, with a new battery and paste, at full clock** (bb87f92, primesieve 12.12 on that machine,
  the rest of the fleet on 12.16): about 2.4x faster for both programs, and BENCHMARK.md's i7-620M tables
  replaced: tails 0.93-1.00x (were 0.95-1.11x), counts 0.77-0.96x (1e13 a mean of 2 pairs). The cores
  reach 94 °C under full load: from 1e15 up the tails ran 10-22% slower than a first pass that morning,
  both programs alike (0.94-1.00x there).

### Sparse activation from the bitmap index: 18% fewer instructions per prime (kept, 2026-10-05)

Callgrind (1e17 tail, 1e8 window, one thread, 17M sparse primes) put `activate` at 1.50 G Ir, ~88
instructions per prime, with `WHEEL_POS[p % 30]` and `(p / 30) << 36` (153M each), the mask rebuilt per
prime and `p * p >= high_n` (89M) avoidable. `file_sparse` now takes the bitmap index `k` and derives
`p / 30` (`k >> 3`), the residue class (`k & 7`) and `p` from it, and the square test became one `isqrt`
per segment bounding the walk (`k_cut`): **1.50 G -> 1.23 G Ir (-18.2%)**, `make test` 87/87. It shows on
every fresh worker start and every steal at the top of N. What remains per prime is the 64-bit `div`,
`m / 2310` and `m % 2310`, `p * m / 30`, two table loads and the push; the base-prime sieve's `comp[k] =
1` (31% of that window) is the next cut if the 1e17-1e18 startup ever matters.

- i5-13500 (20 threads, x7, 1e10 windows): cycles:u -3.9% (7/7) at 1e14 up to **-7.3% (7/7) at 1e18**,
  instructions -3.0..-11.6%.
- i5-3470 (x5): instructions -2.9..-6.5% but cycles **+0.8..+15.5%** (0/5 at every N), wall 3.43 ->
  3.92 s at 1e18; memory events unchanged, 34% of `activate`'s samples on the instruction after the
  `div`. Split into `ERA_ACT_KCUT` and `ERA_ACT_IDX` (eff26f6): the isqrt bound is fine (+0.1 / +0.6%),
  the index derivation is the whole loss (turning it off: -7.1% / -13.1%, 3/3). Mechanism unexplained.
- **Kept gated:** `ERA_ACT_IDX` = 1 only with `__BMI2__` (Haswell and newer), `ERA_ACT_KCUT` on
  everywhere; the tower is back to a tie (+0.5% / +0.3% cycles). Cascade Lake (2026-10-07), which keeps
  the slow divider, still gains (-3.12% / -4.05% at 1e17 / 1e18, 3/3), and Emerald Rapids -2.78% /
  -1.17% at 1e18 (3/3): the gate stays, and a slow divider alone does not explain Ivy Bridge.

### Activation: sparse primes with no multiple up to N aren't filed (kept, 2026-10-07)

A narrow window high up cost ~1.28 s on one thread for the last 1e4 below 1e18 (247 primes) against
0.22 s for primesieve: ~0.8 s for the base primes up to 1e9 (next entry) and ~0.47 s filing all 50.8M
of them into the ring, though only ~8K have a multiple in the window. `file_sparse` already computes
the first multiple p*m in the range; past N (`SparseTier::set_range_end`: N of the whole run, not the
chunk's end, since a worker carries its ring into the contiguous chunks after it) the prime can never
hit a segment and isn't filed -- primesieve's EratBig drops them the same way. Measured on the
pre-cleanup code (dev PC, two runs each, counts equal): 1e4 window below 1e18 1.27 -> 1.00 s on one
thread, ~0.6 -> 0.34 s on 12; 1e8 window 0.73-0.94 -> 0.47-0.58 s on 12; wide windows cycles:u ABBA
at 12 threads: last 1e11 below 1e18 -2.3% (instructions -5.2%: the chunks near N and the stolen pieces
stop filing primes whose next multiple is past it), last 1e10 +0.7% (overlapping).

### Activation bounded by the end of the thread's run; the coin-flip band in two passes (kept, 2026-10-14)

The entry above stops filing a sparse prime whose first multiple is past N. But a thread only sieves
its own run of contiguous chunks, and a steal starts afresh: `sieve_chunk` now bounds a fresh
activation by the end of the run (`run_parallel_chunks` hands it out with each chunk, and a run only
shrinks); a chunk past the bound starts afresh (never happens with today's steals, which never join
a run's end). `--print` keeps N, its workers carrying on into the next chunk when they get it.

- **v1**, the old branch on the new bound: last 1e9 below 1e17 / 1e18 -17.4% / -20.8% cycles:u
  (-35% wall), but the last 1e10 below 1e17 **+4.1%**: there the test is a coin flip for most sparse
  primes, `activate`'s branch misses went 17M -> 55M, +1.6G of the +1.9G cycles. The branch waits
  on the prime's division, so a mispredict also stalls the next primes' divisions.
- **v2**, every prime's entry computed with no branch, the hits pushed after: 1e10 windows fixed
  (-1.2 / -3.4 / -4.2% at 1e17 / 1e18 / 1e19), but 1e9 windows +6% at 1e18 and +27..+31% at 1e19
  and the ceiling (instructions +49..+53%): where nearly every prime misses, the predictable branch
  skipping it early was the cheap path.
- **v3**, two passes only in the band where the test is a coin flip, p in [L / 8, 4 L] (L the
  numbers left to the bound; hits are ~4.8 p apart), the first pass on the first multiple m0 only:
  1e10 windows still +3.4..+4.6%. In the band the step to the next multiplier coprime to 2310 often
  decides it, so the exact test in the second pass was the coin flip again.
- **v4, kept**: the first pass takes the exact multiplier and phase (a table step, no branch), the
  second files the hits. Branch misses at the last 1e10 below 1e17: 0.142G against 0.136G before and
  0.182G for v3.

Dev PC, 12 threads, v4 against the build before, cycles:u / wall (single `--debug-idle` runs: no
steals with the bound on these windows, 1-4 without it at the last 1e11 below 1e18):

| window | 1e15 | 1e17 | 1e18 | 1e19 | ceiling |
|---|---:|---:|---:|---:|---:|
| last 1e11 (4 pairs) | +0.91 / -3.15% | +0.15 / -2.24% | -0.97 / -2.26% | -4.77 / -6.20% | -- |
| last 1e10 (5 pairs) | -- | -2.32 / -8.83% | -11.33 / -27.92% | -21.03 / -37.97% | -- |
| last 1e9 (5 pairs) | -- | -27.95 / -39.61% | -25.60 / -42.20% | -18.35 / -19.42% | -12.99 / -29.39% |

Every B run below every A run from 1e18 down to the 1e9 windows. The wall time drops more than the
cycles: fewer entries fault in fewer ring blocks (sys time 2.3-4.6 s -> 1.2-1.9 s on the last 1e10
below 1e18). The band alone, with N as the bound, already helped where the old test was a coin flip
for the threads near N: -1.2% / -7.8% at the last 1e10 below 1e17 / 1e18. Counts equal primecount's
(1e10, the last 1e10 below 1e17 and 1e18, the last 1e9 below the ceiling); `make test` all OK.

### Base primes sieved into the wheel bitmap with the main sieve's kernels (kept, 2026-10-07)

`sieve_base_primes` was a byte-per-odd-number sieve (no wheel) emitting every prime through a
`wheel_index` division and an atomic OR into the BasePrimes bitmap: ~0.8 s on one thread up to 1e9,
~4 s up to 2^32. It now sieves the bitmap itself in 32 KiB windows of wheel indices: the pre-sieve
fill (multiples of 7..163, the primes left alone by `self_k`), then `erat::cross_off_class<PR>` for
167..isqrt(limit) from each square up, each word stored inverted; parts of whole words in parallel, no
atomics; the pre-sieve is built before the base primes. Base-prime counts equal primesieve's for isqrt
of 7, 49, 50, 121, 168, 169, 961, 27889, 28224 (the pre-sieve's edge), 1e6, 1e11, 1e12, 1e15, 1e18 and
the 64-bit ceiling (203,280,220). Both entries together on top of the cleanup (0f87f98), last 1e4
below N, dev PC, two runs each: 1e18 1.23-1.39 -> 0.29 s on one thread (primesieve 0.219 s),
0.59-0.62 -> 0.215 s on 12 (0.219 s); the ceiling 5.76-5.99 -> 1.51-1.55 s on one (0.963 s), where
the rest is the activation's walk over 203M base primes. Last 1e11 below 1e18, cycles:u ABBA at 12
threads: -0.4% (overlapping). `make test` 115/115.

### Top tails against primesieve on the laptops: profile, sub-block, sparse cutoff, `ERA_ACT_IDX` on Haswell (measured, 2026-11-17)

`perf record -e cycles:u`, all threads, fc05362 built with `-g` against primesieve 12.18, last 1e11
below 1e13 (t13) and 1e18 (t18), the Macs' fans at max. Totals and the tiers grouped, G cycles:

| | i7-4770HQ t13 | i7-4770HQ t18 | i7-620M t13 | i7-620M t18 |
|---|---:|---:|---:|---:|
| total, eratostenes / primesieve | 224 / 298 | 465 / 514 | 293 / 326 | 593 / 619 |
| `process_big` + `activate` / EratBig | 34 / 81 | 240 + 37 / 316 | 42 / 113 | 309 + 25 / 410 |
| small + med64 / EratSmall + EratMedium | 178 / 205 | 179 / 159 | 233 / 194 | 238 / 170 |
| pre-sieve | 7.9 / 6.8 | 8.0 / 5.0 | 15.6 / 13.0 | 17.2 / 13.4 |

- The sparse tier wins at both heights; at the 1e18 tail it is half our cycles.
- Up top the dense tiers lose: ours cost the same at both heights, primesieve's 12-22% less at t18
  (not isolated). On these 256 KiB-L2 cores med64 takes the whole segment, so it carries primes up
  to ~1.3M (99,758 med64 primes at the 1e18 tail on the 4770HQ) that primesieve gives to EratBig
  (its EratMedium stops at 3x its 128 KiB sieve, ~393K).
- Activation costs about what primesieve's does: `activate` 37.1G / 24.5G (4770HQ / 620M) against
  `storeSievingPrime`'s 14.8G / 8.4G, but primesieve's division (`addSievingPrime`) is inlined into
  `CountPrintPrimes::sieve` (28.6G / 19.5G with the counting). 4770HQ: 38.9 ns per prime
  (`--debug-idle`, 8 workers, no steals); of `activate`'s samples 25% wait on the `div` and 27% on
  the push (7% the `tail_[slot]` load, 19% the store into the slot's tail line).
- `process_big`'s instruction histogram (i5-1235U, t18) is flat: no instruction above 7% of its
  samples, the largest the loads of the entries 16 ahead for the segment prefetch.

Knobs, same windows, interleaved rounds, wall medians against the auto (noise floor ~0.9%; 3 rounds
for the first three rows and the 1235U, 4 for the rest):

| knob | 4770HQ 1e18 | 1e15 | 1e13 | 620M 1e18 | 1e15 | 1e13 | 1235U 1e18 | 1e15 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `subblock=1/1` | +7.6% | +13.5% | -- | +3.8% | +6.2% | -- | +7.8% | +17.0% |
| `sparse=1/1` | +1.4% | +2.0% | -- | +1.6% | +1.9% | -- | +0.1% | +1.5% |
| `sparse=3/4` | +0.4% | +0.3% | -- | +0.2% | +0.1% | -- | -0.7% | +0.9% |
| `sparse=1/2` | -0.6% | -0.6% | -0.2% | -0.2% | -0.8% | -1.7% | +0.3% | +0.1% |
| `sparse=3/8` | -0.5% | +0.1% | +0.6% | -0.7% | -0.9% | -2.7% | -- | -- |
| `sparse=1/4` | +0.3% | +1.4% | +2.4% | -0.8% | -0.5% | -1.8% | -- | -- |

- The half-L1d sub-block under SMT holds at the tails too.
- 5/8 stays on the 1235U (everything inside its hybrid noise). On the Macs every 1/2 point is below
  the auto, the 3-round sweep agreeing at 1e18 / 1e15 (-0.2 / -0.2% and -0.8 / -0.6%), but only the
  620M's 1e13 by more than the noise floor; the 620M is best at 3/8, the 4770HQ at 1/2. Not adopted:
  a "256 KiB L2 or less: 1/2 in the sparse regime" rule would reach only the SMT Macs (the i5-3470
  already gets 1/2 from its L3 gate, 6 MiB over 4 threads) for ~0.5%.
- `-DERA_ACT_IDX=0` on the 4770HQ (Haswell), 3 pairs at the 1e17 / 1e18 tails: instructions
  +0.24 / +0.61%, cycles -0.06 / +0.43%, wall +0.10 / +0.52%. The BMI2 gate is right on Haswell.

### Cycles per hit against primesieve 12.18 on the dev PC, and where med64 gets dearer up top (measured, 2026-11-24)

Dev PC (i5-11400F, WSL), 6f6bd70 and primesieve 12.18, `perf record -e cycles:u`, 3 interleaved reps,
medians (spread 0.7-4.2%): 1e11 windows above N at 12 threads, 1e10 at one. The two programs cut their
tiers at different primes (here: small to 6.1K, med64 to 699K, medium to 2.62M, sparse above; EratSmall
to 9.8K, EratMedium to 786K, EratBig above), so the cycles of a tier say nothing about which is cheaper.
Divided by its hits (the sum of 1/p over its primes times the density of its wheel: computed, not counted):

| cycles:u per hit, 12 threads, ours / primesieve | 1e13 | 1e15 | 1e17 | 1e18 |
|---|---:|---:|---:|---:|
| small / EratSmall | 2.61 / 3.22 | 2.47 / 2.99 | 2.43 / 2.84 | 2.34 / 2.84 |
| med64 / EratMedium | 6.37 / 6.45 | 7.02 / 6.89 | 7.56 / 6.83 | 7.49 / 6.94 |
| medium | 19.3 | 20.1 | 21.4 | 22.2 |
| sparse / EratBig | 20.7 / 19.2 | 22.3 / 24.1 | 26.3 / 29.6 | 30.1 / 34.1 |

- Hits in all: 0.939 / 0.936 / 0.934 / 0.933x of primesieve's (mod 210 in med64 and medium against mod 30,
  2310 against 210 in the sparse tier). One thread costs the same per hit, 3.01 / 2.97, 3.82 / 3.86 and
  4.48 / 4.53 at 1e13 / 1e15 / 1e17, and the total is 0.958 / 0.940 / 0.933x: the hits. Twelve threads:
  0.912 / 0.887 / 0.847 / 0.807x in cycles; beyond the hits, the sparse tier is 7-12% cheaper per hit from 1e15.
- med64 goes from 6.37 to 7.56 cycles per hit (+19%) between 1e13 and 1e17 on the same 5.3 instructions;
  EratMedium +6%. With the configuration fixed (segment, cutoffs, sub-block), at 1e13 / 1e17 / 1e18: `-t 12` 6.31 /
  7.47 / 7.52, `-t 6` 4.59 / 4.91 / 4.92, `-t 3` 4.38 / 4.21 / 4.41, `-t 1` 3.75 / 3.72 / 3.97 (2 reps). L2
  misses per hit (`l2_rqsts.miss`) are flat, 0.39 / 0.39 / 0.37; `mem_load_retired.l3_miss` goes 0.002 to
  0.004; a 256 KiB segment takes the L2 misses from 0.39 to 0.17 per hit and med64 costs the same
  (6.33 / 7.56 / 7.66, instructions +29%), a 1 MiB one 11-16. Not the L2 and not the RAM.
- Same N = 1e13, only the sparse cutoff (5/8, 1/4, 1/6), so the sparse tier is 4 / 21 / 28% of the cycles:
  med64 6.33 / 6.70 / 6.81, L1 fills flat. Extrapolated, ~70% of the rise to 1e17 is the sibling being more
  in `process_big`; the rest comes with the height (L1 fills per hit 0.49 to 0.58). The mechanism was not
  measured, and WSL can't pin threads to the host's cores (`-t 6` on CPUs 0,2,..,10 and on 0-5 give the same),
  so the sibling itself was not isolated directly.

### primesieve 13.0 (master 28aadb24, unreleased): aligned wheel turns and an overflow area, on the fleet (measured, 2026-12-01)

What changed (PR #204, one commit; the binary still says 12.18, the ChangeLog 13.0). EratSmall and
EratMedium keep every prime at the first multiple of a mod-30 wheel turn, `p * (30t + 1)`, in one
bucket list per residue class, so the 8 masks and offsets of a turn are compile-time constants and the
loop checks the end once per 8 hits, with no entry switch and no tail: the last turn's hits past the
segment land in an overflow area after the sieve array, merged (AND) into the next segment after its
pre-sieve (`Erat::mergeOverflow`). A new prime is aligned once (`alignSievingPrime` crosses off the rest
of its turn). EratSmall takes primes up to the L1d size (`FACTOR_ERATSMALL` 0.2 to 1.0) in L1-sized
chunks; EratMedium aligns its primes up to half the sieve and stops at 1.5x it (was 3.0x), so more go
to EratBig; the sort by wheel index is gone. The PR's own figures: Apple M2 1e11 one thread -26.6%,
1e12 8 threads -15.2%; 2x EPYC 7642 -13.0% and, at 16 threads, -3.5%; branch misses -52..-57%.

The fleet, eratostenes e4459d7 against 12.18 and 13.0 built the same way (CMake Release, static),
3 interleaved rounds with the order rotated, wall medians, counts equal, the Macs' fans at max, no
throttling. Tails: the last 1e11 below N (5e10 on the 620M), 1e10 at one thread:

| wall | i5-11400F (12) | i7-4770HQ (8) | i5-1235U (12) | i7-620M (4) |
|---|---:|---:|---:|---:|
| 13.0 / 12.18, 1e11 one thread | 0.82 | 0.82 | 0.76 | 0.92 |
| ours / 12.18, 1e11 one thread | 1.08 | 1.06 | 0.97 | 1.06 |
| ours / 13.0, 1e11 one thread | 1.32 | 1.29 | 1.28 | 1.14 |
| ours / 13.0, 1e11 all threads | 0.88 | 0.71 | 0.85 | 0.75 |
| ours / 13.0, 1e12 all threads | 0.89 | 0.75 | 0.92 | -- |
| ours / 13.0, 1e13 tail, all threads | 0.91 | 0.80 | 1.02 | 0.92 |
| ours / 13.0, 1e15 tail, all threads | 0.84 | 0.88 | 0.94 | 0.95 |
| ours / 13.0, 1e17 tail, all threads | 0.84 | 0.92 | 0.84 | 0.96 |
| ours / 13.0, 1e15 tail, one thread | 1.00 | 1.03 | 1.05 | 0.95 |
| 13.0 / 12.18, 1e17 tail, all threads | 1.06 | 0.97 | 0.99 | 1.02 |

Ours below 13.0 in 3 of 3 rounds at every all-thread row but the 1235U's 1e13 tail (0/3), and in none
at 1e11 on one thread. At one thread we were already behind 12.18 at 1e11 except on the 1235U.

Dev PC, `perf record -e cycles:u`, by tier:

| G cycles | total | small / EratSmall | med64 / EratMedium | medium | EratBig | pre-sieve | branch misses |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1e11 one thread, 12.18 | 44.9 | 19.6 | 22.6 | | | 2.3 | 522M |
| 1e11 one thread, 13.0 | 37.4 | 22.9 | 11.7 | | | 2.0 | 230M |
| 1e11 one thread, ours | 50.0 | 16.9 | 25.3 | 4.2 | | 3.2 | 646M |
| 1e17 tail 12 threads, 12.18 | 384.6 | 44.1 | 70.5 | | 254.3 | 4.6 | 1027M |
| 1e17 tail 12 threads, 13.0 | 399.4 | 51.7 | 41.3 | | 288.5 | 4.5 | 374M |

- 13.0's gain at one thread is EratMedium at half the cycles (the alignment, and fewer mispredicts:
  no switch per prime, one exit per prime); EratSmall costs more because it now takes the primes up to
  the L1d size. The tiers cut at different primes, so a tier's cycles don't compare across programs.
  Our dense tiers together (small + med64 + medium, 46.4G) against 13.0's (34.6G) are the gap: med64
  checks the end once per hit, and the small tier enters through a switch on the pending phase and
  leaves through a checked chain.
- Up top at 12 threads, 13.0 is slower than 12.18 on the dev PC (+6% wall at the 1e17 tail): EratBig
  +34G with the medium cutoff at 1.5x the sieve, EratMedium -29G, EratSmall +8G. The 4770HQ and the
  1235U don't lose there (0.97, 0.99). Kim's protocol is one thread at 1e11 and 1e10, which doesn't
  reach it.
- Tried in med64 (loses) and in the small tier (wins 5-18%, the cutoff up to the whole sub-block):
  [entry](#small-tier-by-whole-mod-30-turns-the-spill-in-the-next-sub-block-the-cutoff-up-to-the-whole-sub-block-kept-2026-12-01).

## Segment and sub-block sizing

`plan_sieve` (src/tuning.hpp) derives every width from sysfs. The base segment is half of
cpu0's L2 (the smallest per-CPU L2 share on a hybrid), capped at 32 x L1d; doubled once a
base prime would be sparse, under `max(16 x L1d, min(32 x L1d, L2 per thread))`; without a
sparse tier and with one thread per core, the core's whole L2 (half of it with <= 20K base
primes). Then the power-of-2 fixup and a narrow segment for the chunks below narrow^2. The
sub-block is half the largest L1d, all of it with one thread per core.

### `SUB_BLOCK_BYTES`: per-thread vs. machine-wide sizing (kept, uniform-with-margin wins)

Sizing each thread for the CPU it runs on (`sched_getcpu()` + a per-CPU table) was slower
on the i5-13500 (2026-09, ~28-30s vs ~26-27s at 1e12) than one machine-wide value from the
smallest domain; a buggy version with an extra /2 was fastest (~25-26s). A smaller,
safely-under-budget size, the same for every thread, wins on contended hardware. Kept.

### Cache-topology sizing: per-CPU-minimum step (kept)

The cache detection reads cpu0 only, so with a P-core cpu0 the E-core threads were sized
for cache they don't have. Now every CPU's fair L2 share is read (`CpuCacheTopology`) and,
if one is smaller than cpu0's, the smallest is used for every thread, uniformly. Only on
genuine heterogeneity (a uniform machine would get the /2 margin twice); skipped when
`-s`, `--l2-bytes` or `--l1-bytes` forces a value. **L1d switched to the maximum
(2026-09-27):** the minimum gave the i5-13500 the E-cores' 16KiB sub-block; the P-cores'
24KiB was -2.0% at 1e12 (20 threads, every rep), while also taking the P-core L2 lost
(+1.5%). Segment from the smallest L2 share, sub-block from the largest L1d.

### Auto segment width: dropping the `isqrt(limit)` cap (kept)

The auto width was capped at `isqrt(limit)` (every base prime dense). Once the small tier's
sub-block was decoupled from the segment, a narrower segment only paid the medium and
sparse tiers' per-segment costs more often: dropping the cap was -12.4% cycles at 1e11 and
-6.0% at 1e12 (i5-11400F), a no-op from ~1e13 up. The full L2 instead of L2/2 measured a
regression at 1e13 then, so the /2 stayed.

### `seg_k_width_from_l2_bytes`'s extra /2 margin, applied on top of an already-per-thread L2 share (kept, counterintuitive)

The per-CPU-minimum step (now in `plan_sieve`) applies this /2 to a share already divided
among the CPUs on that L2. It looked like double-counting and was briefly "fixed", but on
the i5-13500 the smaller segment was reliably faster; the fix was reversed.

### Chunk-width floor: at least 4 segments per chunk (kept, 2026-09-27)

`CHUNKS_PER_THREAD=150` made chunks narrower than a segment at small N (1e10, 12 threads:
1800 chunks of ~1.48M indices vs a ~2.1M-index segment), each paying the full setup.
Floored at `total_k / (4 * seg_k_width)`: dev PC 1e10 -1.4% cycles:u, 1e11 neutral.
Superseded: it became `--tune minsegs` (default 1 from 2026-10-02); since 2026-10-07
`MIN_SEGS_PER_CHUNK` is fixed at 1 and the knob is gone.

### Sub-block size: half the L1d, not all of it (kept, 2026-09-27)

The small tier's sub-block was the whole L1d (48KiB on the dev PC), chosen before med64.
At 1e12 a 24KiB sub-block alone was -3.9% cycles:u, with `small_limit` 6KiB -6.0% (shrinking
`small_limit` alone +1.3%): a full-L1d sub-block likely leaves no room for the tier's state
and the presieve window. Across N: 1e10 -14.9%, 1e11 -11.7%, 1e13 -3.0%, most of the small-N
overhead against primesieve. `sub_block_from_l1_bytes()` = L1d/2. Measured with SMT
siblings sharing each L1d; the whole-L1d entry below covers one thread per core.

### Segment width doubled once the sparse tier exists (kept, 2026-09-27)

At 1e14 the medium tier was 39% of cycles, bound by a fixed cost per prime per segment, so
a segment twice as wide pays it half as often. 512KiB vs auto 256KiB, dev PC: last 1% of
1e14 -16%, last 5% of 1e13 -7%, full 1e13 -2.5%, but full 1e12 +6.5% (no sparse prime, only
cache pressure with two hyperthreads per L2). Rule: when `isqrt(N) >= seg_k_width` and the
width is automatic, double it (the whole per-thread L2 share): 1e11/1e12 keep 256KiB, 5e12
and up get 512KiB. Clean 1e13 348.67s (primesieve 354.854s, 0.98x); i5-13500 1e14 tail
43.35s vs 45.01s. Bounded since by the segment ceiling and the 32 x L1d cap.

### Narrow segment for the chunks below narrow squared (kept, 2026-09-28)

With the width doubled, a chunk entirely below narrow^2 (narrow = the pre-doubling width)
has no active prime >= narrow, since activation is by p^2. It runs the non-sparse
configuration (narrow segment, 1/1 cutoff, `med64_limit` on the narrow width) through a
second `TierSet` picked per chunk; straddling chunks stay wide. Dev PC, full 1e13, ABBA (791
of 1800 chunks narrow): -1.8% wall and user (ceiling ~2.9%). The narrow share is
narrow^2/N (~44% at 1e13, 4.4% at 1e14), so it matters for 5e12..~3e13.

### Sub-block: the whole L1d when each thread has a core to itself (kept, 2026-10-01)

Half the L1d is an SMT sibling's share; one thread per core leaves half unused (primesieve's
EratSmall chunk is the full L1d). Found on the 2-vCPU Emerald Rapids sandbox (48KiB L1d, no
SMT): at `-t 2` 1e12 went 1.04x -> 0.97x. Dev PC `-t 1`: 48KiB with `small_limit` kept at
6KiB -9.4% (1e10) / -7.0% (1e11), but at `-t 12` +16.5%. i5-13500, 1e11 `-t 6`: one thread
per P-core -6.1%, two SMT threads on each of three P-cores +26.4%, unpinned -6.0% (Linux
spreads one per core, P-cores first). Rule: the whole L1d when `-t` <= the physical cores
with the largest L1d, else half; `small_limit` keeps the half-L1d value.

### Sub-block re-swept with `--tune subblock`: both rules stand (measured, 2026-10-11)

At one thread per core the dev PC's small tier had 0.22 L1 fills per hit with the whole-L1d
sub-block against 0.09 at half, so a size in between looked worth a sweep. `--tune
subblock=a/b` (a/b of the largest L1d, `small_limit` unchanged), last 1e11 below N, 4 pairs:

| machine (threads), auto | B | 1e12 | 1e13 | 1e15 |
|---|---|---:|---:|---:|
| i5-3470 (4, one per core), 1/1 | 3/4 | +3.56% | +2.75% | +1.82% |
| | 5/8 | +5.93% | +4.84% | +3.30% |
| i5-11400F (`-t 6`), 1/1 | 3/4 | +1.18% | +1.49% | +0.17% |
| | 5/8 | 0.00% | +0.34% | -0.91% |
| | 1/2 | -0.30% | +1.23% | +0.45% |
| i5-1235U (12, SMT), 1/2 | 3/8 | +1.26% | +1.27% | +0.86% |
| | 5/8 | +3.59% | +3.70% | +1.06% |
| i5-13500 (20, SMT), 1/2 | 3/8 | +0.60% | +0.74% | +0.90% |
| | 5/8 | +3.35% | +1.32% | +0.43% |

cycles:u on the i5-3470 (every pair worse) and the dev PC (5/8 at 1e13 / 1e15 with 6 pairs,
overlapping), wall time on the hybrids. The L1 misses a smaller sub-block saves cost more in
calls (+1-5% instructions). Both rules stand: the whole L1d with a core per thread, half with
SMT. On the hybrids cycles:u summed over P- and E-cores spread 6-21% between runs of one binary
(it moves with where the threads land), against 0.6-3.8% in wall time.

### Sub-block on a hybrid: the smallest L1d with one thread per core (kept, 2026-12-03)

Why we looked: the Core Ultra 7 255HX (no SMT) nearly ties primesieve 13.0 at 1e10-1e12. The
laptops at 1e10, one thread per core against all threads (hyperfine, ratio vs primesieve):
i7-4770HQ 0.97x (`-t 4`) / 0.57x (`-t 8`), i7-620M 0.92x / 0.63x, i5-1235U 0.80x (`-t 10`) /
0.76x (`-t 12`). On the Macs the all-thread lead is mostly primesieve slowing down with HT
siblings (+84% / +52% wall going from one thread per core to all; eratostenes +8% / +4%).
Without a sibling it is the single-thread race (`-t 1`, 4770HQ: 1.02x at 1e9, 1.07x at 4e9).

The hybrid part: the whole-L1d rule took the largest L1d (48 KiB, P-cores), and Linux doesn't
keep a lone thread on a P-core (a 1235U `-t 1` run at 1e9 took 0.177 s instead of ~0.06 s: an
E-core). A 32 KiB E-core can't hold a 48 KiB sub-block. 4e9 `-t 1` pinned with taskset,
hyperfine (15 runs), ms:

| core | primesieve 13.0 | 48 KiB (old) | 32 KiB | 24 KiB |
|---|---:|---:|---:|---:|
| P (cpu0) | 213.2 | 245.6 | 227.8 | 239.9 |
| E (cpu4) | 447.0 | 783.3 | 416.1 | 389.3 |

Rule: with one thread per core, the sub-block is the smallest per-CPU L1d when the sizes
differ (never below the half-L1d default); `--l1-bytes` and `--tune subblock` bypass it. On a
48/32 KiB hybrid it is the same configuration as `--tune subblock=2/3`. A/B on the 1235U, 6
interleaved pairs, wall: P-core `-t 1` 1e10 -5.9% (6/6), E-core -43.4% (6/6), unpinned `-t 1`
1e10 -2.3% (5/6), 1e11 -4.7% (6/6), `-t 2` 1e11 -4.6% (6/6). The last 1e10 below 1e13 (`-t 1`
-0.7%, `-t 2` +1.4%) and 1e15 (`-t 2` -0.5%) don't move (3/6, 2/6, 3/6 pairs). Non-hybrids and
runs with more threads than P-cores keep their configuration (startup logs identical on both
Macs at `-t 1/2/4` and on the 1235U at `-t 4`), so no BENCHMARK.md table changes. Under WSL the
255HX reports 48 KiB on all 20 cores, so the rule can't see its E-cores; `--tune subblock=2/3`
does it by hand there: 1e11 at 20 threads 687.9 -> 563.4 ms (-18.1%, hyperfine 10 runs; user
time -17.8%), 0.91x -> 0.75x against primesieve 13.0 (755.7 ms); `--tune subblock=1/2` (24 KiB,
what the native auto picks at 20 threads) 548.8 ms, 7.7% less CPU time than 32 KiB. Natively
CPUID tells a hybrid part apart (leaf 7 EDX bit 15 = 1 on the 1235U; leaf 0x1A core type 0x40
on cpu0, 0x20 on its E-cores), but WSL2 hides that too: bit 15 = 0, leaf 0x1A = 0, leaf 4 the
P-core's caches. No flag left to key on, and gating the doubling on a hypervisor would undo it
where it was measured (the dev PC under WSL, the Emerald Rapids VM), so under WSL on a hybrid
the sub-block is `--tune subblock=1/2` by hand. i5-13500 at `-t 6` (one thread per P-core; `benchmark-ab`, old build vs
`--tune subblock=2/3`, last 1e10 below N, 5 pairs, wall): 1e11 / 1e12 / 1e13 / 1e15 means -3.1 /
-5.3 / -2.8 / -3.7%, medians -4.8 / +2.2 / -5.8 / -4.4%, 32 KiB lower in 17 of 20 sorted pairs;
runs of 0.2-0.5 s, A spread 8-34%, so the direction is clear and the size is not.

### Segment ceiling: half the L2 per thread, within 16-32 x L1d (kept, 2026-10-02)

The doubling filled the whole L2 share, 2 MiB on the Emerald Rapids sandbox (48 KiB L1d,
2 MiB L2 per vCPU), where 1 MiB or 512 KiB was 3-11% faster on the 1e15..1e18 tails.
primesieve caps at 16 x L1d and below the L2 per thread (api.cpp's `get_sieve_size`); 16 x
L1d alone cost +6% at 1e13. First rule: `max(16 x L1d, min(32 x L1d, L2 per thread / 2))`.
**2026-10-03, the `/ 2` dropped:** on the Xeon @ 2.80GHz (32 KiB L1d, 1 MiB L2) 1 MiB beat
auto 512 KiB at every tail 1e14-1e18 (-0.7..-4.6%), and on Emerald Rapids the two were never
distinguishable (an explicit 1.5 MiB `-s` was silently rounded to 1 MiB by the power-of-2
fixup; the startup log says so now). Ceiling now `max(16 x L1d, min(32 x L1d, L2 per
thread))`, sparse regime only; validated on the Xeon 2.80 at -2.7% (1e14) / -2.2% (1e18).

### `MIN_SEGS_PER_CHUNK` as `--tune minsegs` (knob added, default kept, 2026-10-02)

The i5-13500's 1e10 loss (1.09x) is tail balance: 6.2% idle, E-cores 3x slower than P-cores
at that N, ~12 ms of idle, about the whole gap. The 4-segment floor (~9 ms on an E-core)
sets the tail granularity, and its reason went with the sieve carried across chunks. Dev
PC 1e10, `minsegs=1`: idle 2.9-5.0% -> 1.8-2.8%, wall unchanged. Made 1 the same day on the
server's runs (i5-13500 Topdown entry); a fixed 1, not a knob, since 2026-10-07.

### Whole-L2 base segment: one thread per core, no sparse tier (kept, 2026-10-03)

Half the L2 share is there for an HT sibling. On the 2-vCPU Xeon @ 2.80GHz (1 MiB L2 per
vCPU, no SMT, then 1.00-1.16x on the tails) a 1 MiB base instead of 512 KiB was -8..-13% at
the 1e13 tail on two hosts. Rule: no sparse tier and no more threads than physical cores
with the largest L1d (`one_per_core`): the base is the whole L2 share, within 32 x L1d. SMT
machines are unchanged; the dev PC at `-t 2` with a forced 512 KiB base was neutral.
Validation: Xeon 2.80 -10.5%, 1e13 tail 1.10x -> 1.02x; Emerald Rapids (1.5 MiB) -5% vs
1 MiB on the clean host (3/3). Refined on 2026-10-06 for few base primes.

### Base segment capped at 32 x L1d: a VM whose sysfs reports the host's L3 as L2 (kept, 2026-10-03)

A 2010 MacBook Pro (i7 M620, 32 KiB L1d, 256 KiB L2) under Docker Desktop, whose VM's sysfs
showed the host's 4 MiB L3 as a private L2 per vCPU: the CLI picked a 2 MiB base and ran
the last 1e10 below 1e13 at 2.14x primesieve (17.06 s vs 7.987 s); 512 KiB gave 0.96x. Kept: the auto
base width is capped at 32 x L1d before the sparse regime is evaluated (`-s` bypasses it,
the startup log says when it applied); every real machine measured sits at or under it.
On that VM it gives 1 MiB (1.07x), not the best 512 KiB: no sysfs-fed rule tells it from
the Xeon 2.80 (real 1 MiB L2, 1 MiB best) -- the case for a startup calibration. The same
laptop native picked 256 KiB itself: 0.96-0.97x, tails 0.95-1.07x.

### Half the whole-L2 width with few base primes, on every one-per-core machine (kept, 2026-10-06)

The i5-3470 rule of 2026-10-04 (half the L2 while the base primes are <= 40K, gated on L2
<= 256 KiB) was not about the small L2. `make benchmark-ab` x3, 1e11: Emerald Rapids 768
KiB (half its 1.5 MiB auto) -3.3% (3/3), 1 MiB -1.7%; the Xeon @ 2.80GHz a tie. Rule: one
thread per core, no sparse tier, base primes <= 40K: the base is `min(L2 share, 32 x L1d) /
2`, on any L2. `--l2-bytes` stands in for the share here, so test.sh forces both branches.
The threshold went down to 20K on 2026-12-07 ([below](#one-thread-per-core-on-an-smt-core-the-whole-l2-was-the-siblings-half-kept-2026-12-07)).

### One thread per core on an SMT core: the "whole L2" was the sibling's half (kept, 2026-12-07)

Per-tier profile against primesieve 13.0 on the dev PC (i5-11400F, WSL; 94fdd10 built with `-g`,
`perf record` for each event's split by function, `perf stat` x3 interleaved for the totals),
cycles:u, G, ours / primesieve's:

| | small / EratSmall | med64 + medium / EratMedium | sparse / EratBig | pre-sieve | total |
|---|---:|---:|---:|---:|---:|
| 1e11, one thread | 22.7 / 22.9 | 16.9 / 11.4 | -- | 3.2 / 2.1 | 43.4 / 37.1 |
| last 1e11 below 1e13, 6 threads | 34.5 / 34.7 | 52.0 / 25.6 | 7.1 / 42.0 | 3.9 / 2.7 | 97.9 / 107.3 |
| the same, 12 threads | 39.3 / 58.4 | 86.4 / 37.4 | 5.4 / 65.8 | 5.1 / 4.1 | 136.9 / 169.4 |
| last 1e11 below 1e17, 6 threads | 33.7 / 34.8 | 55.3 / 30.4 | 96.1 / 169.3 | 4.2 / 3.3 | 190.4 / 243.5 |

Only the small tier lines up (both stop at the 48 KiB L1d, 5,013 primes with one thread per
core); the others cut at different primes (EratMedium stops at 1.5x its sieve).
- One thread per core, the small tier ties EratSmall. At 12 threads EratSmall costs 58.4G against
  34.7G at 6 (L1 fills 8.7G against 4.5G): its cutoff is the whole L1d whatever the threads, ours
  halves under SMT. That is part of why the sibling thread is ours.
- At 1e11 on one thread the gap (6.3G) is med64 + medium (+5.5G) and the pre-sieve (+1.1G; L1
  fills 0.92G against 0.29G). med64 misses one branch per prime per segment, the exit of its
  checked loop: 277.6M against 10,846 primes x 25,432 segments = 275.8M visits (EratMedium 71.8M
  in all). The segment was 128 KiB (3,932,160 numbers), a quarter of this core's 512 KiB L2.
- Why: with one thread per core the base comes from `min_l2_share`, the L2 divided among its
  logical CPUs. On an SMT core that is the sibling's half (256 KiB here) even with the sibling
  idle, and with at most 40K base primes it is halved again. The whole-L2 rule was measured on
  cores without SMT (Xeon @ 2.80GHz, Emerald Rapids, i5-3470), where the share is the core's L2.

Full counts, `-s` against the automatic segment, means of 3 interleaved rounds (two sweeps for
512 KiB at 1e11 and 1e12), counts equal:

| cycles:u, G | auto | 256 KiB | 512 KiB | 1 MiB | primesieve 13.0 |
|---|---:|---:|---:|---:|---:|
| 1e10, one thread | 2.97 (128 KiB) | 2.98 | 2.88 | 2.93 | 2.66 |
| 1e11, one thread | 43.45 (128 KiB) | 38.00 | 36.73 / 37.33 | 38.78 | 37.1 / 38.26 |
| 1e11, 6 threads | 58.64 (128 KiB) | | 52.65 | 57.39 | 57.55 |
| 1e12, 6 threads | 744.54 (256 KiB) | | 668.23 / 677.92 | 688.64 | 774.35 |

The core's whole L2 (512 KiB) is best in every row: -14..-15% at 1e11 on one thread (wall 10.08 ->
8.74 s; 1.17x primesieve -> 0.98-0.99x), -10% at 1e11 and 1e12 on 6 threads (1e12 wall 31.5 ->
26.9 s; 0.96x -> 0.87-0.88x), -3% at 1e10 (still 1.08x there). 1 MiB is past it. Branch misses
fall with the visits (501M -> 251M at 1e11 on one thread).

**Kept:** with one thread per core the base comes from the smallest L2 per core (`min_l2_core`
in `plan_sieve`: each CPU's share times the CPUs on its L1d, its SMT siblings); the few-primes
halving then takes half of that. The three laptops, 94fdd10 against the change, full counts,
cycles:u means of 3 interleaved rounds (2 at 1e12 on one thread), counts equal, `make test` 105 OK
on each, the Macs' fans at max:

| cycles:u | i7-4770HQ (4 cores) | i7-620M (2 cores) | i5-1235U (control) |
|---|---:|---:|---:|
| 1e10, one per core | -6.0% (64 -> 128 KiB) | -5.3% | tie (same plan) |
| 1e11, one per core | -14.0% | -13.4% | tie |
| 1e11, one thread | -13.2% | -14.8% | tie |
| 1e12, one per core | -10.4% (128 -> 256 KiB) | -- | -- |
| 1e12, one thread | -9.0% | -11.1% | -- |

Wall moves the same: the 4770HQ 22.73 -> 19.72 s at 1e11 on one thread, 70.30 -> 63.00 s at 1e12 on
4; the 620M 280.7 -> 249.8 s at 1e12 on one thread. On the Macs' one thread at 1e12 the old 128 KiB
segment also put 55,498 primes in the sparse tier (the L3 gate's octave margin); the new 256 KiB has
none. The 1235U's smallest L2 per core is its E-core cluster's 512 KiB either way: the same plan,
a tie (walls 4.65 / 4.65 s, 8.42 / 8.44 s). All-thread runs and the sparse regime (1e13 tails) keep
their startup lines. The dev PC was busy; the sweep above already ran its new widths through
`-s`: 256 KiB at 1e11 on one thread, -12.5% (38.00G), 512 KiB at 1e12 on 6, -10%. It reaches the
SMT machines that aren't hybrids, run one thread per core: the dev PC, the Macs, and Zen 4c at
`-t 8` (1 MiB of L2 per core, a 512 KiB share; its counts lost 1.09-1.20x there, not re-measured).
A hybrid's smallest L2 per core is its E-cluster's share (the i5-1235U and i5-13500: unchanged).

The few-primes halving (then <= 40K base primes), the core's whole L2 (`-s`) against the new auto
(half of it), cycles:u, one thread per core / one thread. 1e10-5e10: medians of 5 interleaved
rounds, walls agree; 1e11: the means of 3 from the runs above (wall on the i5-1235U):

| whole L2 vs half (+ = the half is faster) | base primes | i7-4770HQ | i7-620M | i5-1235U |
|---|---:|---:|---:|---:|
| 1e10 | 9,592 | +2.1 / +1.6% | +1.6 / +1.5% | +0.5 / +0.9% |
| 2e10 | 13,132 | +1.4 / +1.3% | +2.8 / +1.6% | +1.0 / +1.1% |
| 3e10 | 15,769 | +1.0 / +0.8% | +1.2 / +1.6% | +1.1 / +1.1% |
| 5e10 | 19,910 | 0.0 / +0.1% | +1.0 / +0.8% | +0.8 / +0.2% |
| 1e11 | 27,293 | -1.2 / -1.6% | -0.9 / -1.0% | -2.0 / -1.8% |

The half wins up to 5e10 on the three laptops, by less as the primes grow, and loses at 1e11
on all of them; the dev PC took the whole L2 at 1e10 too (-3.4%) and at 1e11 (-1.8..-3.3%), one
thread each, before it went busy. **Threshold lowered to 20,000 base primes**
(`HALF_L2_MAX_BASE_PRIMES`, sqrt(N) ~ 225K, N ~ 5e10): 1e10-5e10 keep the half, 1e11 and up take
the whole L2 (startup lines checked at 5e10 and 1e11 on the three laptops; `make test` 106 OK on
each, the new case pins 1e11's 27,293 primes to the whole L2). Between 5e10 and 1e11 is not
measured. In October the half won at 1e11 on the i5-3470 and Emerald Rapids (-4.8%, -3.3%),
before the small tier went by whole turns. The i5-3470 has turned over since: under Windows 7,
the half (`-s 3932160`) is slower than the new auto at 1e11, and the count round of 2026-12-07
(4 threads, one per core, REPS=3, BENCHMARK.md) has 1e11 at 4.333 -> 4.181 s (-3.5%; primesieve
-0.4%), 0.89x -> 0.86x; 1e10 and 1e13 within 2%, 1e12 eratostenes -0.4% (its 0.76x -> 0.73x is
primesieve: two of three runs ~5% slower). Emerald Rapids is not re-measured.

### Windows native against WSL2 and Linux: the 255HX, the i5-11400F and the i5-3470 (measured, open, 2026-12-06)

Same code, same primesieve 13.0, means of 3 interleaved pairs; WSL2 round of 2026-12-03 (12b37c2)
against the native MSYS2 build (1dac576). Core Ultra 7 255HX, 20 threads, change native vs WSL:

| | 1e10 | 1e11 | 1e12 | 1e13 | tail 1e13 | 1e14 | 1e15 | 1e16 | 1e17 | 1e18 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| eratostenes | -34.3% | -27.5% | -17.8% | -3.4% | -4.8% | -18.0% | -7.4% | -1.1% | +8.8% | +8.6% |
| primesieve | -15.9% | -21.9% | -13.5% | -9.8% | -14.6% | -9.9% | -6.6% | -2.7% | -1.8% | -2.5% |

WSL2 shows 20 P-cores (48 KiB L1d, 3 MiB L2), so it ran one thread per core: 48 KiB sub-block,
whole-L2 base segment (1.5 MiB, the 32 x L1d cap), huge-page arenas. Natively Windows reports 8
P-cores and 12 E-cores (32 KiB L1d, 4 MiB L2 per 4-core cluster): 20 threads > 8 cores with the
largest L1d, so the HT halves apply although the part has no SMT: 24 KiB sub-block, base
segment half the E-core share (512 KiB), and no huge pages on Windows. Reading, one cause per
band, not yet separated by A/B:
- 1e10-1e12: the sub-block. 48 KiB overflowed the E-cores (-18% by hand under WSL, see
  [the hybrid sub-block](#sub-block-on-a-hybrid-the-smallest-l1d-with-one-thread-per-core-kept-2026-12-03)).
- 1e13, full count and tail: the 512 KiB base segment. Our gain shrinks where WSL took the
  whole-L2 base (> 40K base primes), and the ratio goes 0.94x -> 1.01x (count), 0.93x -> 1.04x
  (tail). Next: `B='-s 31457280'` (1 MiB, the whole E-core share) at 1e12/1e13 on the 255HX.
  The i5-11400F control (SMT, native) loses with it, as it should: +28% at 1e12, +58% at 1e13.
- 1e17-1e18 tails: no huge pages (WSL had them). primesieve doesn't move there. Windows itself
  is not the cost: the i5-11400F, which had no huge pages under WSL either, runs them faster natively.

i5-11400F (6 cores with SMT, the same configuration on both), native round 1dac576 against the
WSL table it replaced: tails 1e13-1e18 eratostenes +0.2 / -0.8 / -3.3 / -4.6 / -7.3 / -5.1%,
primesieve -1.0 / -2.9 / -1.7 / -3.2 / -4.4 / -5.8%; counts 1e10-1e13 eratostenes -0.8 / +0.3 /
+4.4 / +5.1%, primesieve +3.5 / +0.3 / +1.8 / +1.7%. An earlier native tails round (2d1b47f, same
sieve code) had eratostenes +8.5% at 1e13 and +2.0% at 1e18; it did not repeat, so it was the
round, not Windows.

i5-3470 (4 cores, no SMT) on Windows 7: 1dac576 built with MinGW-w64's msvcrt and
`-march=ivybridge`, primesieve 13.0 with the same toolchain, means of 3, against the table it
replaced (Ubuntu live USB, a93b55c, primesieve 12). Change, counts 1e10-1e13 then tails 1e13-1e18:
eratostenes -27.2 / -21.3 / -21.1 / -16.3% and -15.6 / -13.5 / -13.0 / -18.5 / -9.9 / -5.6%,
primesieve -19.5 / -11.6 / +2.1 / -3.1% and -7.2 / -10.4 / -12.0 / -17.0 / -14.6 / +3.9%. Build,
primesieve version and system changed together, so nothing here is attributed: both programs
got faster on most rows, and our extra lead in the dense counts fits the small-tier changes
since October (aligned turns, per-call cut). Counts now 0.91 / 0.89 / 0.76 / 0.82x, tails
0.72-0.84x. Spread of the 3 runs: ours 0.3% at 1e12 and 0.1% at 1e13, primesieve's 7.8% and 3.0%
(69.6-75.0 s, 866.8-892.7 s).

## Threads, scheduling and whole-run profiles

`run_parallel_chunks` (src/main.cpp) splits the range into threads x 150 chunks of at least
one segment (a range too small runs on fewer threads; `--start` tails get up to 32 per
thread). Each worker walks a contiguous run, `sieve_chunk` carrying its `SegmentSieve` (a
`thread_local` per tier set) from chunk to chunk; a worker whose run is empty steals the
back of the run that would finish last, sized from measured rates and activation cost.

### dTLB pressure at large N: investigated, ruled out (2026-09-25, external review, Opus 5.5)

Hypothesis: a thread's working set (segment, ~1.2MB of medium-tier state, sparse ring blocks)
with two threads per core sharing one STLB blows the dTLB. Dev PC `perf stat` at 1e13:
0.0043% of loads miss, and even at 20-30 cycles each the ~267M misses are ~0.03-0.04% of
the cycles. Ruled out.

### `run_parallel_chunks`: chunk-granularity idle-time investigation (2026-09-25, external review, Opus 5.5)

Hypothesis: `CHUNKS_PER_THREAD=16` too coarse at large N. `ERATOSTENES_DEBUG_IDLE`: 1.4% /
0.9% idle at 1e12 / 1e13 on the dev PC, 2.1% at both on the i5-13500 (P/E cores): flat in N,
far too small for the ~12% gap of the time, rejected as its explanation. 16 -> 150 still
took idle from 2.1% to 0.2%; the first wall comparisons ran hot after hours of load, but
measured cold (`make run`, isolated) 1e12 23.91 s and 1e13 325.93 s were never worse than
before. **Kept at 150.** Measure cold: later reps of a `REPS` loop run slower.

### `sieve_chunk`: one `SegmentSieve` per worker instead of per chunk (tried, reverted -- neutral on cycles:u, 2026-09-26)

Reusing one `SegmentSieve` per worker instead of one per chunk: dev PC 1e12, cycles:u +0.3%
(noise), the -1.75% wall was drift; glibc's dynamic mmap threshold likely absorbed the
allocation. Reverted. **Follow-up (2026-10-01): kept.** Construction had grown (med64's lists,
sparse arenas): now a `thread_local` cache of up to two instances keyed by `TierSet`, 1e10
`-t 12` -1.6% cycles:u, last 0.1% of 1e13 -2.9%, with instructions down too.

### Top-of-range tails: startup costs that grow with sqrt(N) (kept, 2026-10-01)

The tails lost more the higher the window (dev PC 0.83x at 1e15 to 1.76x at 1e18, server
0.95x to 1.92x): pi(sqrt N) grows to 50.8M at 1e18, where the base-prime sieve took 7.8 s on
one thread and the workers spent most of 13.2 s activating sparse primes eight times per
thread. Changes: `sieve_base_primes` segmented (32 KiB windows; sqrt(1e18) 7.8 s -> 0.86
s), fewer chunks per thread on tails (replaced the same day by the next entry), `classify`
skipping the narrow tier set past narrow^2. Dev PC: 1e18 37.01 -> 20.60 s (1.76x -> 0.96x).

### `run_parallel_chunks`: contiguous runs, the sieve carried across chunks, steals (kept, 2026-10-01)

One chunk per thread left 12.6% idle at the 1e18 tail (dev PC), 10.9-13.5% on the
i5-13500, and a shared counter made every chunk pay a full activation. Now:

- each worker walks a contiguous run of chunks; an idle one takes the back half of the run
  with most chunks left if it spans >= 4 wheel indices per base prime (`STEAL_MIN_K`);
- `sieve_chunk` remembers where its `SegmentSieve` stopped and a chunk starting there skips
  `begin_chunk()`; every chunk but the last is a whole number of segments;
- `sieve_base_primes` runs on all threads, and the sparse tier is a `std::span` over
  `base_primes`.

Dev PC, ABBA: 1e18 tail idle 12.6% -> 2.0-4.1%, wall -4.4%; 1e15 tail -6.5%; full 1e11
-3.8% (no re-activating ~27k primes in ~1800 chunks), 1e12 tie. Also the largest N became
2^64 - 2^32 * 16 (`p * m` reaches start + 14p in activation).

### Tails up to the 64-bit ceiling at 6 threads, checked against primecount (2026-10-07)

Last 1e11 below N, dev PC `-t 6` (WSL capped at 11 GB), 2 interleaved pairs, peak RSS from
`VmHWM`, on the doubled-ring build of the same day before the cleanup:

| N | eratostenes | primesieve | ratio | peak RSS era / ps | primes |
|---|---:|---:|---:|---:|---:|
| 1e18 | 10.46 s | 12.28 s | 0.85x | 2.36 / 2.36 GiB | 2,412,705,071 |
| 2e18 | 11.21 s | 13.46 s | 0.83x | 3.27 / 3.23 GiB | 2,373,074,469 |
| 4e18 | 12.29 s | 14.99 s | 0.82x | 4.53 / 4.51 GiB | 2,334,614,943 |
| 8e18 | 13.46 s | 16.88 s | 0.80x | 6.30 / 6.21 GiB | 2,297,425,776 |
| 1e19 | 13.87 s | 17.60 s | 0.79x | 7.01 / 6.85 GiB | 2,285,738,870 |
| 1.6e19 | 15.19 s | 19.53 s | 0.78x | 8.75 / 8.29 GiB | 2,261,486,119 |
| 18446744004990074879 | 16.29 s | 20.32 s | 0.80x | 9.37 / 8.76 GiB | 2,254,186,542 |

Every count equals primesieve's and pi(N) - pi(N - 1e11) from primecount 7.16 (its own 128-bit
analytic method, no sieve): all seven, the ceiling window included. Memory is ~threads x 8 B x
pi(sqrt N) in both programs (every thread files every sparse prime into its own ring): pi(2^32) =
203,280,221, ~1.6 GB per thread at the ceiling, ~32 GB with 20 threads.

### Threads vs tail height: DRAM bandwidth caps the sparse tier near 2^64; a memory budget (kept, 2026-10-08)

The server's ceiling tail (last 1e11 below 2^64 - 2^32 * 16) took 12.85 s on 3 threads and 11.94 s on
20, primesieve 14.46 and 13.48 s: 6.7x the threads for 7%, at 6.7x the memory. Curves at that tail,
wall time, peak RSS (`VmHWM`) and `--debug-idle`'s activation cost:

| threads | i5-11400F (6C/12T) | activation | i5-13500 (6P+8E/20T) | peak RSS | activation | primesieve 13500 |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 47.07 s | 9.8 ns | 34.04 s | 1.68 GiB | 5.5 ns | 36.81 s |
| 4 | 17.18 s | 11.0 ns | 10.73 s | 6.29 GiB | 6.0 ns | 12.96 s |
| 6 | **14.73 s** | 13.1 ns | **9.17 s** | 9.38 GiB | 7.1 ns | **10.93 s** |
| 12 | 18.91 s | 32.2 ns | 11.84 s | 18.06 GiB | 12.2 ns | 12.67 s |
| 20 | -- | -- | 12.29 s | 29.61 GiB | 17.9 ns | 13.48 s |

Both machines, both programs, fastest at 6 threads -- the core count of one and the P-core count of
the other, and two DDR channels on both. Past it the sparse tier's ring (1.5 GiB per thread) is
served from DRAM at the bandwidth's floor, and every extra thread only adds its activation (203M
primes, each a random write into its ring), which itself slows as the threads share the bandwidth
(5.5 -> 17.9 ns per prime). 14 threads, one per physical core, was 11.72 s: the limit is the
memory, not the cores. How high that regime starts, i5-13500, last 1e11 below N, mean of 2:

| N | 6 threads | 10 | 14 | 20 | best |
|---|---:|---:|---:|---:|---:|
| 1e14 | 4.16 s | 4.12 s | 3.95 s | **3.71 s** | 20 |
| 1e15 | 4.83 s | 4.67 s | 4.57 s | **4.33 s** | 20 |
| 1e16 | 5.35 s | 5.15 s | 5.25 s | **4.97 s** | 20 |
| 1e17 | 6.08 s | 5.92 s | 5.96 s | **5.80 s** | 20 |
| 1e18 | **6.91 s** | 7.11 s | 7.46 s | 7.27 s | 6 |
| ceiling | **9.17 s** | 11.02 s | 11.72 s | 13.15 s | 6 |

The crossing is between 1e17 and 1e18; below it every thread helps. No thread rule is taken from
this: the knee is a property of the memory system, not of anything sysfs reports (`l1_big_cores`
would say 6 on both machines by accident, and 2 on the i5-1235U).

Finding it at run time was tried and reverted (2026-10-08): `run_parallel_chunks` started the
workers in steps (every 4th, every 2nd, all; on from 50M base primes), a later step's workers on a
2-chunk probe off the back of the longest run, and kept a step only if the sum of the running
workers' per-chunk rates rose >= 10%. The first version left a one-chunk run with no running owner
unstolen (wrong counts) and handed late starters full runs (34 activation-priced steals); the
second counted right and decided right on the dev PC at the ceiling tail (3 -> 6 workers +68%, 6 ->
12 +8%, parked) but lost anyway: 21.3 / 20.0 s against 16.5 / 16.1 s with 12 threads and 15.5 /
15.8 s with 6; at the 1e18 tail 11.7 s against 10.8 and 10.4-11.3 s. Every step's probe must
activate pi(sqrt N) primes before it can be measured (2-3 s each at the ceiling, in a 15 s run),
so the measuring costs about what it saves, and leaves the runs unbalanced (finish times 12.4 s to
20.2 s). It would only pay on windows far wider than 1e11. Not pursued either: timing the memory
system itself at startup (random writes from 1, 2, 4... threads) as a proxy for the knee.

What went in is the safety half: `cap_threads_by_memory` (tuning.hpp) estimates a worker at ~8 B x
pi(sqrt N) x 1.02 + 16 MiB and the shared part at the base-prime bitmap + 64 MiB (ceiling: 9.6 GiB
estimated vs 9.24-9.38 measured on 6 threads, 18.9 vs 17.99 on 12) and runs fewer threads when
they wouldn't fit 90% of `MemAvailable`, or `--max-mem` (0 = no limit), before `plan_sieve` so the
per-thread choices see them; the startup log says so. Dev PC: the ceiling tail with `-t 6 --max-mem
8g` ran on 4 threads, 17.41 s (6 threads: 15.84 s, 12: 17.72 s), counts equal. `make test` 122/122.

### `-t 2` gap vs primesieve at the 1e15 tail: profile and sparse cutoff by thread count (measured, not adopted, 2026-10-01)

With one thread per core the gap is flat, 1.19-1.27x from 1e14 to 1e18 (dev PC): 158.8G vs
131.5G cycles with fewer instructions, IPC 1.70 vs 2.10 -- stalls, not work. Our dense tiers
reach p < 4.19M, where primesieve sends everything above ~0.8M to EratBig. Sparse cutoff
1/2: -6.7% at `-t 2` but +8.0% at 6 threads and +13.6% at 12 -- a shared resource (L3 or
memory bandwidth). No thread-count rule fit (an L3-per-active-thread gate came 2026-10-03).

### `run_parallel_chunks`: steals priced with the run's own measurements (kept, 2026-10-02)

The fixed threshold let only 4 steals through on the i5-13500 at the 1e18 tail, 7-9% idle.
`sieve_chunk` now times each fresh start's activation and each chunk's sieving, and the
thief takes the back piece, in whole chunks, that has it and the victim finish together:
activation + piece / its rate = (left - piece) / victim's rate, the victim being the run
that would take longest; no steal when one chunk doesn't pay its activation. i5-13500: 10
steals, idle 3.1%, wall unmoved (each steal re-activates 50.8M primes, ~0.75 s); dev PC:
same decisions. Kept: no loss anywhere, and it adapts by itself.

### `-t 2` gap with the VMs' cutoff (sparse 1/2): L2 misses in med64, slicing med64 per segment (tried, reverted, 2026-10-02)

At 1/2 the 1e15 tail is 1.135x with fewer instructions and mispredicts than primesieve but
2.75x its L2 misses, ~56% in med64 (one mark in three misses in a 512 KiB segment the size of
the L2). Slicing med64 per segment (`--tune med64_parts`) cut the misses (7.9-8.1G -> 5.0G
at N=4) but cost cycles (`-t 2` 158.0G -> 162.7G, `-t 12` +22%): they were overlapped.
Reverted.

### `-t 2` gap: Topdown from raw slot counters (2026-10-02)

From the raw slot counters (WSL breaks `-M TopdownL1`), dev PC, 1e15 tail, cutoff 1/1: 20%
more slots than primesieve while retiring fewer uops; 37% of the gap bad speculation, 63%
nothing issued. primesieve's tier split (256 KiB segment) was +5..+10%; clang 19.1.7 vs GCC
a tie. Nothing adopted.

### i5-13500 Topdown at `-t 2`: the residual gap is bad speculation; `minsegs` 1; medium bands as an option (2026-10-02)

Native Topdown L1, two P-cores, 1e15 tail: back-end even, bad speculation +32.8G slots,
~90% of the gap (the dev PC's WSL estimate said 37%: the cores differ). Predicated medium
bands re-added behind `-DERA_MED_BANDS=1` (dev PC: branch misses 0.866G -> 0.509G, cycles
+5.6%), off by default (removed 2026-10-07). `minsegs=1` on the i5-13500, 1e10, 20 runs: median 0.185 s vs 0.195 s, default 1.

### Where the losses are after the sparse-tier changes (2026-10-02, end of day)

Tails 1e13..1e18 on 51523dc: i5-11400F 0.73-0.87x, i5-13500 0.94-1.02x, Emerald Rapids
0.96-1.04x, Xeon @ 2.80GHz 1.00-1.16x. The Xeon 2.80 loses even at 1e13/1e14, where the
sparse tier barely runs, so its dense tiers lose (as on the dev PC at `-t 2`, 1.19x at
1e14). The whole-L2 base rule took its 1e13 tail to 1.02x the next day.

### Startup: the dev PC's "7-8 ms overhead" was exec from /mnt/c (2026-10-02)

`./eratostenes 1` takes 7-9 ms from /mnt/c (WSL's 9p mount) and 1 ms from ext4; our own
startup is ~2 ms. On the i5-13500 it is 1-4 ms vs primesieve's 5-25 ms, so its 1e10 loss
isn't startup. Small-N timings on the dev PC should run the binary from /home.

### `--start`: the primes in the rounded-down head of the first word were counted (bug, fixed 2026-10-04)

`split_ranges` rounds `--start` down to a multiple of 64 wheel indices and nothing removed
the primes in that head (up to ~240 numbers); `--start 19999900000000000` counted 3 extra.
Fix: `SieveConfig::skip_below_k`, whose indices `sieve_and_emit` marks composite before
extraction; tested on that 2e16 tail against primecount.

### Two power regimes on every machine: burst and sustained (open, 2026-10-04)

The i5-13500 gave 21.37 s at 1e12 from idle and 22.83 s in the next round; the i5-1235U
laptop ran the 1e13 tail 7.20 / 7.97 / 10.19 s back to back. It's the turbo budget, not
temperature: PL2 for the tau window (~28 s by default), then PL1; ~6% apart on the server,
up to 40% on the 15 W laptop. Decision (user): the benchmarks ignore it -- interleaved pairs
in alternating order, REPS times, means converging on the sustained speed; rows from
different regimes are not compared. Open: the server's short PL1 window (1e11 1.49 s from
idle vs 1.88-1.89 s in a REPS=5 round). RAPL readout:
[next entry](#the-i5-13500-at-pl1-95-w-both-programs-faster-eratostenes-more-at-the-top-tails-2026-11-16).

Not on the dev PC (i5-11400F, WSL, quiet, 2026-11-24): 12 full 1e12 counts back to back after 120 s
idle, 12 threads, gave 22.13-22.30 s (0.8% from first to last, 264 s in all) at 4.05-4.07 GHz per
thread (cycles:u / wall / threads) throughout, so there is no burst there to wait out.

### The i5-13500 at PL1 95 W: both programs faster, eratostenes more at the top tails (2026-11-16)

The server's RAPL limits are PL1 65 W and PL2 117 W, set by the provider (65 W is Intel's
base power for this CPU). Sustained at 65 W the P-cores hold ~3.3 GHz with the package at
65 °C. The user raised PL1 to 95 W through powercap sysfs, which a reboot resets: ~3.8 GHz,
77-78 °C, stable. Same build (fc05362), a REPS=3 round at each limit:

| N | eratostenes | primesieve | ratio 65 W → 95 W |
|---|---:|---:|---:|
| 1e10 | -13.4% | -12.0% | 0.90 → 0.88x |
| 1e11 | -13.1% | -11.9% | 0.85 → 0.83x |
| 1e12 | -13.2% | -12.5% | 0.87 → 0.86x |
| 1e13 | -13.7% | -13.5% | 0.94 → 0.93x |
| tail 1e13 | -13.7% | -13.1% | 0.94 → 0.93x |
| tail 1e14 | -14.4% | -15.3% | 0.94 → 0.95x |
| tail 1e15 | -13.4% | -13.0% | 0.92 → 0.92x |
| tail 1e16 | -13.0% | -11.1% | 0.93 → 0.91x |
| tail 1e17 | -12.8% | -8.3% | 0.94 → 0.90x |
| tail 1e18 | -12.2% | -8.3% | 0.92 → 0.88x |

Up to the 1e15 tail both programs gain the same 12-15%, so the ratio barely moves (≤0.02).
From 1e16 primesieve gains less (8-11%), and at the 1e17-1e18 tails eratostenes leads by
0.04 more than at 65 W. Something in primesieve's top tails does not scale with the core
clock; not profiled. The i5-1235U's tails moved the same way when it went from 15 W to
28 W (2026-11-15), but the code changed between those rounds too, so that one is not a
clean comparison.

BENCHMARK.md's i5-13500 tables are a later REPS=3 round at PL1 100 W against primesieve 12.18
(2026-11-17, clock 3.9-4.0 GHz). The 95 W round above ran against the server's older 12.7,
which tied 12.18 within 0.5% at the 1e9 and 1e10 ceiling windows. From 95 to 100 W every row
moved by 2.5% or less, in both programs, and every ratio by at most 0.01.

The README's full 1e15 count is a single run at 100 W against 12.18 (2026-11-18): 31305.756 s
against 32500.682 s, 0.96x. The row it replaced (38207.677 / 39053.581 s, 0.98x) ran at 65 W on
an older build, so its -18.1% / -16.8% mixes power and code; not a clean comparison.

### `--start`: the start itself was dropped when its wheel index was 63 mod 64 (bug, fixed 2026-10-05)

`split_ranges` rounded `wheel_count_upto(start)`, the index *above* start, so a start at
index 63 mod 64 landed one word past it: 239, 2399 and 4799 counted one short at 1e6, and
`240 --start 239` segfaulted on an empty `ranges`. Fix: `start - 1` in `split_ranges` and
`first_k`, an explicit empty-`ranges` exit, tests.

### `ByteCounter`: digit count without `to_chars` (tried, tie, reverted, 2026-10-05)

A cached decade instead of a full `std::to_chars` per prime in the text output's counting
pass: byte-identical, a tie (laptop, 1e9, 1 thread: 0.56 vs 0.57 s). The cost is elsewhere:
`emit_values` plus the sink is ~7 ns per prime (0.56 s vs 0.20 s count-only); profiling it
needs `noinline` under `-flto`. Reverted.

### Text output: byte counts from the prime count where a chunk's numbers share a digit count (kept, 2026-10-09)

The counting pass doesn't need the primes, only their digits: where a chunk's first and last
numbers have the same digit count, its bytes are its prime count x (digits + 1), so it runs
with `NullSink` (a popcount per word); only the chunks across a power of 10 decode their primes
with `ByteCounter`. For both sinks to share the thread's `SegmentSieve` (and carry it across
chunks), the per-thread cache moved out of the `sieve_chunk<Writer>` template into
`sieve_slot`. Output byte-identical (1e9, 1e10, a range across 1e10, `--start` tails). Dev PC,
1e10 to tmpfs, 12 threads, mean of 5: counting pass **0.911 s -> 0.202 s** (count-only takes
0.18 s). The write pass (5.0 s on tmpfs) is kernel time and stays.

### Text files replaced by `--print` on stdout (2026-10-09)

A text file of the primes is ~11 bytes per prime at 1e10 (4.7 GB) against ~0.47 in the `.db`
(213 MB), and no faster to look things up in. `-o` now writes a `.db` only (any other path is
an error) and `--print` writes the primes on stdout, one per line; the two-pass text writer
(`ByteCounter`, `DirectWriter`, `pwrite` at precomputed offsets) is gone. stdout takes no
offsets, so `run_print` hands the chunks out in order: workers sieve ~1-2M primes each into a
text buffer (`TextSink::write_segment`, its state in locals like the `.db` encoder's) and the
main thread writes them in chunk order, `workers + 2` in flight. A worker's chunks aren't
contiguous, so each activates the base primes afresh; with more base primes than a chunk's
primes / 15 (N above ~4e12) one worker prints alone and carries its sieve over. Dev PC, 1e10,
12 threads: `--print > /dev/null` 0.9 s, to a tmpfs file 1.65 s (the old two-pass file 3.7 s),
`primesieve -p > /dev/null` 6.0 s; last 1e10 below 1e18 (one worker) 8.2 s vs primesieve's
10.9 s. On a disk the bytes decide: ext4 (WSL), `sync` included, `--print` to a file 33.3 s,
the old parallel writer 29.8 s, the `.db` 0.86 s.

### First AMD: Zen 4c, the lead is the SMT sibling's (measured, 2026-12-06)

AMD EPYC 8024P (Zen 4c, 8 cores / 16 threads, 32 KiB L1d and 1 MiB L2 per core, L3 2 x 16 MiB, one
per 4-core CCD), bare metal rented by the hour, Debian 13, GCC, primesieve 13.0 built the same way;
1dac576, means of 3 interleaved pairs (`make test`: 105 OK). All 16 threads: counts 1e10-1e13
0.89 / 0.88 / 0.91 / 0.91x, tails 1e13-1e18 0.95 / 0.96 / 0.97 / 0.97 / 0.99 / 1.01x (BENCHMARK.md).
One thread per core and one thread:

| | 1e10 | 1e11 | 1e12 | tail 1e13 | tail 1e15 | tail 1e17 | tail 1e18 |
|---|---:|---:|---:|---:|---:|---:|---:|
| `-t 16` | 0.89x | 0.88x | 0.91x | 0.95x | 0.97x | 0.99x | 1.01x |
| `-t 8` | 1.11x | 1.20x | 1.09x | 1.20x | 0.92x | 1.04x | 1.02x |
| `-t 1` (tails: last 1e10) | 1.12x | 1.25x | | 1.13x | 1.10x | 1.04x | |

(`-t 8` 1e15 is primesieve's own bump: 5.438 s there, 5.454 s at 1e16.) Per core primesieve is
10-25% ahead, as on Intel with 13.0 (1.14-1.32x at 1e11 on one thread). The sibling thread is
ours: from 8 to 16 threads the 1e13 tail goes 3.642 -> 2.847 s here (-22%), primesieve's 3.025 ->
2.986 s (-1%). Our kernels wait on memory and the sibling fills the waits; primesieve's already keep
the core busy. The lever left is per-core work in the dense tiers, on both vendors. Up top the
Intel lead (tails 0.72-0.83x) is gone: the sparse tier ties here.

AVX-512 (`benchmark_ab`, last 1e10, 5 pairs, cycles:u): the default `-march=native` build (234
EVEX instructions, all compiler vectorization) against `-mno-avx512f`: without it +3.1 / +2.3 /
+1.4 / +1.0 / +0.4% instructions at 1e11 / 1e12 / 1e13 / 1e15 / 1e17, cycles -3.1% (5/5) / -0.1 /
+0.5 / +0.5 / +1.4%, wall 1-4% lower. Worth nothing here; Zen 4 runs it as two 256-bit halves.

Windows below the 64-bit ceiling 2^64 - 2^36 - 1, 16 threads (mean of 2; 1e13 one pair): 1e9
1.962 / 3.098 s 0.63x, 1e10 3.188 / 3.965 s 0.80x, 1e11 12.253 / 12.319 s 0.99x, 1e12 81.925 /
79.121 s 1.04x, 1e13 757.303 / 741.903 s 1.02x (the i5-13500 in README.md: 0.86 / 0.73 / 0.78 /
0.83 / 0.84x).

## Wheel and stepping tables

The bitmap uses a mod-30 wheel (`wheel.hpp`). Small and med64 primes step with `erat_small.hpp`'s
constant offsets, medium ones with `wheel210_big.hpp`'s packed mod-210 table (`PACK210`), sparse
ones with its mod-2310 `TABLE2310`; `wheel_delta_at` only builds the presieve tables.

### Wheel size: mod 6 vs. mod 30 vs. mod 210 (historical, pre-tiered-marking architecture)

Early version (one per-prime jump table, before the presieve and the tier split), i5-11400F,
count-only: mod 210 won at 1e11 (7.02s vs 8.01s mod 30) but lost badly at 1e12 (142.60s vs
89.54s) once its table (`phi(210)=48` entries per prime) outgrew L3, so mod 30 shipped. The
numbers are historical (today's 1e12 is ~3-4x faster); a re-run would need fresh measurement.

### `ONFLY_CORRECTION`/`GAP_K`: shared table replacing a per-prime `delta[]` (kept)

On-the-fly stepping `delta(p,j) = qp*GAP_K[j] + ONFLY_CORRECTION[pr][j]` from one shared,
L1-resident `WHEEL_SIZE` table instead of a per-prime `delta[]` that grows with the tier: ~3.25x
faster for primes forced through it at 1e11, dev PC (primesieve's `WheelElement` trick, re-derived
here). **Removed 2026-09-27**: no tier uses the mod-30 tables any more.

### `GAP_K210`/`ONFLY_CORRECTION210` table shape: chained-index vs. flat arrays

Two flat arrays indexed by `ri` (fixed per prime) and `w` (a loop counter). A chained "next" field
loaded from the previous lookup cut instructions:u 15.1% but cost cycles:u +2.3% at 1e12 (IPC 1.33
-> 1.10): each hit's load waits on the previous one, while `w` is register arithmetic. Reverted
before commit. Retried 2026-09-25 as one 8-byte `{gap,corr}` struct per (PR, w), `w` unchanged:
8-10% slower at 1e12 (33.55s/34.25s vs ~30.8-31.5s, wall only), cause not isolated. Reverted.

## Pre-sieve

`Presieve::fill()` starts every sub-block by OR-ing the periodic patterns of the primes up to 163
(16 groups, 4 tables per pass), from period-sized tables read in 4 KiB chunks with wraparound.

### Extending pre-sieve coverage past prime 163 (tried three ways, all reverted)

Each group costs one full-segment shift-and-OR pass however rarely its primes hit. Two badly sized
groups (167+173, 179+181) at 1e12: cycles +1.6-1.8%, wall flat. Four well-sized ones (each new prime
with a small partner, ~7-10 KB): cycles +4.3%, wall +3.7%: group count, not table size, is the
cost. One 17th group of all four (~935 MB table), i5-11400F: +1.4% wall at 1e12 (single rep),
streaming a table no cache holds. A win would need a per-group cost that scales with hits.

### Pre-sieve past 163 re-tested on today's fill: one table per prime, and a regrouping (measured, 2026-10-14)

The attempts above ran on the old `fill()`, one shift-and-OR pass per group; today it ORs 4 tables
per pass with byte-aligned loads (vectorized, `vpternlogq` on the dev PC). Dev PC, 12 threads, last
1e11 below N, cycles:u against 7..163:

| pre-sieved up to | tables | 1e12 | 1e13 | 1e15 | 1e17 |
|---|---:|---:|---:|---:|---:|
| 199, one table per new prime (period p bytes) | 24 | +0.50% | +0.51% | +0.54% | +0.91% |
| 251, same | 32 | +1.81% | +2.13% | -0.47% | +3.23% |
| 317, same | 44 | +3.12% | +3.20% | +0.58% | -- |
| 199, regrouped: the 3 triples, 41..199 paired smallest with largest | 20 | -0.39% | -0.13% | -0.37% | +0.86% |

3 pairs (4 for the regrouping), instructions up +0.4 / +0.9 / +2% for the single tables, down 0.5-0.8%
for the regrouping (except 1e17). A table costs `fill()` about what its primes save the small tier,
so the cover only grows with tables of more primes, i.e. longer periods: a table's period is the
product of its primes, so the primes covered bound the tables. Sum of ln p over 7..163 is ~150.6
against 16 x ln(10 KB) = 147: primesieve's 16 tables (periods up to 9,797 bytes) sit on that bound.
To 199 with 16 tables needs ~160 KB per table; with 20 (one more pass) ~14 KB, the regrouping above
(max 13,837 bytes, ~292 KB with the tails): a tie, slightly ahead below 1e16 and behind at 1e17.
Closed: 163 stays.

### Pre-sieve fill chunk re-swept, and the smallest primes in L1-sized tables (measured, 2026-10-16)

Profile first, dev PC, 12 threads, last 1e11 below N, cycles:u: `Presieve::fill` takes 4.86G of 122.4G
at 1e12 (4.0%) and 5.65G of 228.8G at 1e15 (2.5%); primesieve 12.16's AVX-512 pre-sieve
(`presieve1/2_x86_avx512` and `preSieve`) 4.82G and 4.71G. It does the same work in half the
instructions (64-byte vectors against this loop's 32-byte `vpternlogq`) and the same cycles: the fill is
bound by streaming the 16 tables (~190 KB, more than an HT thread's half of the L1d) from L2, 16 bytes
per segment byte, not by instructions.

- `PRESIEVE_CHUNK_BYTES` (each table's tail), against 4 KiB, 3 pairs each: 1 KiB +1.15 / +0.07 / +0.18 /
  +0.05% at 1e12 / 1e13 / 1e15 / 1e17 (instructions +0.4..+0.9%), 2 KiB -0.33 / -0.24 / -0.32 / +0.56%,
  8 KiB +0.62 / +0.82 / -0.92 / +1.63%. 48 KB less of tails buys nothing: 4 KiB stays.
- The 9 smallest primes in four tables small enough for L1, {7, 11, 13}, {17, 19}, {23, 29}, {31, 37}
  (1,001 / 323 / 667 / 1,147 bytes), in place of the three triples, the 13 pairs unchanged (17 tables, 13
  of them from L2): with 4 KiB chunks +1.01 / +0.33 / +0.75 / +1.10%, 2 KiB +0.40 / +0.54 / -0.39 /
  +1.76%, 1 KiB +0.84 / +0.09 / -0.43 / +0.29%; `fill` 5.0-5.2G against 4.4-4.8G at 1e12. The small
  tables don't stay in L1 while 13 others stream through it, so they come from L2 like the rest, and the
  17th table adds its sixteenth.

Closed, with the entry above: a table costs one stream from L2 whatever its primes or its size, which is
why the cover grows only with longer periods. The one combination left, fewer and longer tables (16 of
~32-64 KB reach ~173-181), puts ~0.5-1 MB of tables in the L2 that med64 waits on.

### `fill()`: skip the `self_k` correction loop when it can't possibly match (kept, 2026-09-26)

A ~30-35-entry loop fixing each pre-sieve prime's self-hit ran on every `fill()` call, though a
`self_k` (wheel index of a prime <= 163) can only match near the start of the range. Now skipped
when `k_low > max_self_k`. Dev PC, 1e12, 4 reps: instructions:u -0.0125% (deterministic), cycles:u
-0.055%, inside the ~0.3% noise. Kept anyway: provably correct, one field and one guard.

### Period-sized tables: fill in 4 KiB chunks with wraparound (kept, 2026-09-29)

Tables used to be unrolled `max_seg_k_width` bits past their period, each as big as the segment:
16 x ~512 KiB = ~8.3 MB on the i5-13500, 4 MB on the dev PC, streamed through L2 every segment and
evicting the segment and the med64/medium state (consistent with the server's LLC-loads at 14x
primesieve's). Now `fill()` works in `PRESIEVE_CHUNK_BYTES` = 4 KiB chunks, each table's offset
wrapping by its period between chunks: ~190 KB for all 16, as in primesieve. Dev PC, cycles:u: 1e13
10% tail -1.3%, 1e12 -0.8%; full 1e13 343.79s -> 336.33s (0.94x primesieve).

## Output: gap encoding and the .db format

**Removed 2026-12-06**, with `nth_prime`, SQLite and zstd: at the scale this sieve reaches a
stored table costs more than sieving the range again (~0.55 bytes per prime, ~17 TB at 1e15,
against seconds to recount a tail), so the project keeps only counting and `--print`. The code is
in git history before that date; another output would plug in as a sink (`sinks.hpp`,
`write_segment` per segment). The entries below record what was measured while it existed.

`-o x.db` writes format 3: sieve threads take each prime's wheel index (`write_k`), encode gaps as
wheel-index deltas, compress 65536-prime blocks with zstd level 1 and `pwrite` them to a `.blk`
sidecar; SQLite (WAL, 4 KiB pages) keeps only the block index that `nth_prime` reads.

### Gap encoding: wheel-index deltas

**Kept, 2026-09-28 (format_version 2).** Version 1 stored `delta/2` in a byte, whose distribution
carries the mod-30 residue structure that zstd can't see. A gap counted in wheel indices is a
near-geometric, near-iid stream whose order-0 entropy is the iid-bitmap bound, and zstd's Huffman
stage gets within ~1% of it, so neither a compressed bitmap nor an arithmetic coder was pursued.
Dev PC, 1e12 end to end: 24.13 GB (5.13 bits/prime) -> 20.23 GB at zstd 1 (-16.2%, 4.30
bits/prime), time -31% (level 1 became the default); the same ~16% at 1e15 is ~3 TB of the planned
22 TB disk. Byte 1..255 is the gap, 0 escapes to a raw 4-byte delta (prev off the wheel, gaps over
255 wheel steps, none below 1e15). `nth_prime` refuses any other `format_version`.

### Write-pipeline knobs: `BATCH`, `--db-block-size`, `wal_autocheckpoint` (all measured, kept at their defaults)

With the single SQLite writer as critical path, interleaved A/B: `BATCH` 1000 beat 10000
(14.7-19.9s vs 24.2-28.1s); `--db-block-size` 65536 beat 16384 and 1048576 (16-21s vs 27-30s);
`wal_autocheckpoint=0` was more variable (18.8-30.1s vs 20.0-20.8s). Defaults kept: the limit was
the single writer itself, later removed by the `.blk` sidecar.

### Page size (kept)

`page_size` only applies to a new database, so a stale file at the target path is removed first: a
leftover 64 KB page wasted ~half a page per block in an early prototype. 4K re-confirmed 2026-10-02.

### `PRAGMA cache_size` increase (tried, reverted, 2026-09-25)

512 MB instead of SQLite's 2 MB, to stop re-fetching B-tree pages at large N: worse on the server
at 1e12 and 1e13. Reverted, cause not isolated.

### `--zstd-level` default: 1 (kept, 2026-09-28)

Level 3 was a guess; on v1 bytes level 1 was already 5-8% faster at the same size. With wheel-index
gaps it is faster and smaller (dev PC, 2 reps): 1e12 20.23 vs 20.94 GB, 218.1s vs 273.8s. Level
3's LZ search finds nothing in a near-iid stream and its block splitting costs ratio. Default 1.

### `.db` extraction in wheel indices: `GapBlockSink::write_k` (kept, 2026-10-01)

At 1e10 `-t 12`, 51% of cycles went to extraction + gap encoding, which built each value and then
divided it back into wheel indices to subtract them. `sieve_and_emit` now hands k to sinks with
`write_k`; the gap is `k - last_k_`, the value is rebuilt only for a block's first prime and
escapes; output byte-identical. Dev PC, 1e10 `-t 12`: instructions:u -26.7%, cycles:u -17.8%; wall
flat on the WSL disk (I/O-bound), on tmpfs -10% at `-t 12` and -20% at `-t 2`.

### `.db` encoder over the whole segment, its state in locals (kept, 2026-10-09)

The profile of a 1e11 `.db` on tmpfs (dev PC, 12 threads: 6.5 s against 2.56 s count-only) put
41% of cycles in the extraction + encoding loop and 15.6% in libzstd. Almost every hot
instruction of the loop was a stack access: `bits` (`blsr` on memory), `count_in_block_`,
`last_k_` and `last_on_wheel_` were loaded and stored on every prime. Each gap byte went out
through a `uint8_t` pointer, which may alias any member, so the sink's state could not stay in
registers. `GapBlockSink::write_segment` now takes the whole segment (the words, `k_low`, the
count) and walks its primes with the state in locals, written back once per segment or block;
the gaps go to a fixed buffer (`MAX_GAP_BYTES` per prime) through a pointer, no `push_back`.
`write_k` and `SegmentSieve::emit_indices` are gone. Same primes (1e9 `--slice` md5). Dev PC,
`benchmark_ab.sh` with `-o` on tmpfs, last 1e11 below 1e12, 6 interleaved pairs: cycles:u
**-12.8%**, instructions:u -12.0%, wall **-8.0%**, every B run below every A run.

Not adopted: one `ZSTD_CCtx` per sink (`ZSTD_compressCCtx`) instead of `ZSTD_compress`'s own per
block: 5.06 vs 5.11 s mean of 5, a tie. The zstd share is the compression itself.

### `journal_mode=OFF` for the bulk load (tried, reverted, 2026-10-01)

WAL writes every page twice. `journal_mode=OFF` + `synchronous=OFF` was 2-3x faster on the dev PC
at 1e11, but on the i5-13500 at 1e12 (ABBA, `sync` timed) it never won: +6.6% (WAL 59.85s, off
67.39s, off 87.89s, WAL 85.86s), plausibly because OFF writes pages in place, scattered by B-tree
splits. Reverted. Side finding: both modes got ~30% slower after ~40-60 GB written back to back
(SSD cache or writeback throttling); for 1e15 the sustained write speed is what counts.

### `blocks`/`block_data` table split (kept until format 3, 2026-10-02: the blocks left SQLite, see `.db` output: the `.blk` sidecar)

SQLite keeps a row in one B-tree cell, so the mutable metadata (`start_index`, fixed by
`fix_offsets`) lived apart from the blobs: an UPDATE over ~62K rows/2.6 GB of blobs took ~12-17s at
1e11. Superseded by format 3, where the blocks moved to the `.blk` sidecar.

### `.db` output: where the time goes (2026-10-02)

i5-13500, 1e12, 20 threads, NVMe RAID0: count 21.5s / 414s user, `.db` 77.4s / 825s user + 41s sys
(11.2 of 20 cores busy, 260 MB/s); dev PC 1e11: 4.4 of 12 cores busy. The single SQLite writer was
the limit through kernel time (WAL copies each page twice), not CPU (libsqlite3 2.45% of user
cycles); 36% of user CPU was extraction + gap encoding, ~30 cycles per prime. `page_size` 64K was
+78% size and slower, 16K +6% and no faster: 4K kept.

### `.db` output: the `.blk` sidecar, blocks written by the sieve threads (kept, format 3, 2026-10-02)

Compressed blocks go to a `.blk` file next to the `.db` (block_file.hpp): one `fetch_add` on a
shared offset places a block and the thread that compressed it `pwrite`s it (parallel, lock-free,
no gaps). The `.db` keeps one index row per block (start_index, count, start_prime, offset, len)
plus the sidecar's name and size, checked by `nth_prime`, which reads a block with one `pread`. Dev
PC, 1e11, 12 threads: tmpfs 6.1-7.2s -> 4.4-4.8s (-30%), WSL disk 18.9-26.3s -> 6.1-10.6s
(-60..-70%), ~10 of 12 cores busy. Open: ext4 caps a file at 16 TiB (1e15 is ~15.5 TiB), so the
sidecar needs sharding if that disk is ext4.

### `.db` format 4: ranges, and `nth_prime` as a query tool (kept, 2026-10-07)

`-o` works with `--start S`: a `.txt` of [S, N], or a `.db` whose positions count from the first
prime >= S (`meta.range_start`, format 4; format 3 reads as range_start 0) -- pi(S - 1) is unknown
to a partial sieve, so it isn't stored. `nth_prime` gained `--count X Y`, `--next X`, `--range X
Y`, `--slice I J` and `--info`. Lookup by value is a binary search over positions with the
`start_index` query (~20 probes), not an SQL index on `start_prime`, which SQLite orders as a
signed 64-bit integer (wrong above 2^63, where tails now go); counting a range decodes only its two
end blocks; blocks decode carrying the wheel index (`decode_block`, next to the encoder). Last 1e10
below 1e18 (241M primes, 148 MB `.blk`, dev PC): count the range 0.002 s vs 2.0 s to sieve it
again on 12 threads, `--next` 0.003 s, print it all 4.0 s on one thread vs 15.8 s for
`primesieve -p`. Not done: parallel block decode for `--range` / `--slice`.

## Compiler, build and PGO

The build is `-O3 -march=native -flto=auto`; the tuning comes from caches, threads and CPU flags,
never from a CPU model name. Since 2026-10-07 PGO (`make pgo`, the `eratostenes-pgo` Docker image) has been
removed from the build; the entries remain as the record of why.

### PGO overall: measured on the dev PC, not adopted on the production server

Dev PC, cycles:u, 1e10-1e13: ~2-4% fewer cycles. Production server (2026-09-25): 1e12 ~24.5-25s
vs 24.51s, 1e13 328.49s vs 330.38s (0.57%), inside the noise, with no perf there. Not adopted: an
unconfirmed gain against a longer build and a binary tied to its build machine.

### PGO training set: a natural 1e13 pass (tried, reverted, 2026-09-25, follow-up session)

To give the sparse tier real proportions: the instrumented build ran 45+ minutes on the dev PC
without finishing. Killed; not worth the build time.

### Compiler flags and PGO, re-asked with the A/B tooling (nothing, 2026-10-04 night)

`make benchmark-flags`, dev PC, 12 threads, 1e13: `-mprefer-vector-width=512` -0.3%,
`-funroll-loops` +0.6%, `-O2` +2.0%, `-fno-plt` -0.6%, `-march=x86-64-v3` -1.5%, all overlapping.
PGO: 1e15 tail -1.9% (4/4), full 1e12 23.27/23.34s vs 23.13/23.13s. Nothing to take.

### Cascade Lake: branches kept off 32-byte boundaries (JCC erratum), `-Wa,-mbranches-within-32B-boundaries` (measured, not adopted, 2026-10-07)

The Xeon @ 2.80GHz sandbox went from 1.00x to 1.06x at 1e13 on a tail where the changed
`process_big` never runs: its growth only shifted the hot dense kernels' alignment, and on a
JCC-erratum core a jump crossing or ending on a 32-byte boundary misses the uop cache. With the flag: -3.4% at
1e13, -2.2% at 1e14 (3/3, overlapping); the layout move cost ~2%, the rest was the host. **Not
adopted** (user): it needs a CPU-model rule; for a long Skylake-family run, `make variant
DEFS=-Wa,-mbranches-within-32B-boundaries`. On this core any change can move a hot kernel ~2-3%.

### Alder Lake P-cores: the SMT siblings share the uop cache, and 2d1b47f's new layout cost ~5% there (measured, no change, 2026-12-07)

The i5-1235U's REPS=3 round on 8acabb3 gave tails +2.0% (1e13) and +4.1% (1e14) against its
table (12b37c2), primesieve flat, counts within 1.6%. A bisect on the laptop (last 1e11 below
1e14, 12 threads, 6 rotating rounds) put the whole step on 2d1b47f (Windows port, `.db` removed):
+3.5%, HEAD +3.7%, every other commit within 0.5%. On Linux that commit changes no logic: the
plan is the same and instructions +0.1%. The hot kernels are the same code at new
addresses; LTO's partitions changed when the `.db` code left (`process_med64<k>` now starts 48
bytes into a 64-byte line instead of 16, `run_med64` 0 instead of 16).

Not the cause (P-cores, 4 threads, against 2d1b47f^ or the 12b37c2 binary):

- **Shared libraries:** relinking sqlite and zstd in gives +4.8%.
- **Function and loop alignment:** with `-falign-functions=64 -falign-loops=64` the gap stays 6.4%.
- **Shifting the whole code:** moving `.text` by 64-2560 bytes gives +3.8..+6.5%.
- **Physical pages:** fresh copies of the binary land in the same band.
- **Data placement:** shifting `.rodata` puts PACK210 back at its old page offset (928) and still gives +4..+6%.

The cause is the sibling: on the two P-cores with both threads each (CPUs 0-3, `-t 4`) HEAD is
+5.4% (4/4 runs apart). With one thread per P-core (CPUs 0 and 2, `-t 2`) it is -0.8%, and on the
E-cores (no SMT) -0.1%. Both siblings feed from one uop cache (DSB).

| counter (P-cores, `-t 4`) | 12b37c2 | HEAD | change |
|---|---:|---:|---:|
| DSB-miss samples, total | 3,600 | 5,089 | +41% |
| in the small tier's `cross_turns_class<k>` | 733 | 1,625 | more than double |
| in the medium tier's `cross_off_medium<k>` | 532 | 1,005 | almost double |
| uops from legacy decode (MITE), 2d1b47f^ vs 2d1b47f | | | +29% |

No 64-set L1i set holds more than 6 hot lines in either build. `perf record` on cycles shrinks the
gap to ~0.8%: the interrupts desynchronize the siblings. The effect is measured by wall clock, and
it swings by session: 2d1b47f^ against 2d1b47f measured +4..+5% in three sessions and ~0 in two.

The Mac 2015 (Haswell) and the i5-13500 (Raptor Lake) rounds after 2d1b47f matched their tables.
No change: no edit caused it, and the next one can move it back, as on Cascade Lake above.

## count: pi(N) by Gourdon's algorithm

`src/count/count.cpp`, Gourdon's split as primecount implements it with z = y: pi(N) = A - B + C + D +
Phi0 + Sigma, y = alpha N^(1/3). Compared with primecount 9.1 at the same alpha (`primecount N --D -a
ALPHA`, `--AC`; same y, k and x*, the C/D split of the leaves differs by ~0.25% of D). Dev PC in WSL,
interleaved A/B, medians of 3-5 rounds; the times are each term's own wall clock from `count`'s report.

### Where the time went at the start (measured, 2026-12-10)

HEAD 5990816, 1e18, 12 threads: total 6.67 s (primecount 4.17 s), D 3.74 s, A+C 2.45 s, B 0.31 s,
Phi0 0.02 s. At primecount's own alpha (67.1) its D took 2.14-2.52 s and its A+C 1.67 s; at our alpha
(53.9) its A+C took 1.64 s. B, Phi0 and Sigma were already faster than primecount's.

### D: the count walk by block counters, then the shorter side of the block (kept, 2026-12-10)

`phi_at` sums the block counters up to the target's block and never the rest of the current one,
then counts inside the block from whichever end is nearer: from the last word counted, or the
block's counter minus the words past the target. D -5.2..-5.3% at 1e17-1e18. Tried in the same round:
a scalar popcount for spans of at most 8 or 16 words (+0.5..+1.9%), 32-word blocks (-4.0..-4.4%
against HEAD, behind the walk alone), both (+1.3..+3.0%).

### D: the leaves' quotients by a double division (kept, `LMO_FPDIV`, 2026-12-10)

A batch of up to 64 quotients N / p / n: the double quotient truncated, then corrected by the sign of
the remainder (exact for x < 2^63 and a quotient below 2^52; the levels start at p >= 17, so N / p <
2^60). Unlike the sieve's activation, where a scalar double division lost 32% on a latency-bound
chain ([entry](#activation-at-the-top-of-n-the-integer-division-is-not-the-cost-tried-reverted-2026-10-04)),
these quotients are independent. D against `divq`: dev PC -4.3..-5.1% (-6.6..-7.6% with the walk, up to
1e19), i5-1235U -0.9%, Mac 2015 -5.6%, Mac 2010 -4.5%.

### D: mod-210 crossing (tried, reverted, 2026-12-10)

14% fewer hits, but instructions +1.6% and D +2.9..+4.1%: a table-driven step per hit costs more
than the mod-30 per-prime offset and bit tables. Together with the double division it still lost
1.6-2.6% to the double division alone.

### D: its serial setup, levels past N^(1/4) and the candidate tiers (kept, 2026-12-10)

Timers inside D at 1e18 (12 threads): 0.29 s building a level for every prime up to pi(y) - 2, 3.2
million of them, before trimming the empty ones, and 0.35 s building the candidate tiers in one thread
with `push_back`: 16-18% of D's wall. A leaf's n has lpf(n) > p and n <= N / p^3, so p < n gives p^4 <
N: 3,395 levels at 1e18. The loop now stops there, and the tiers are built in parallel by pieces of
[2, y], one pass counting each piece's candidates per tier and one writing them at the pieces'
offsets. D -14.2 / -12.8 / -12.5%, total -8.4 / -7.1 / -6.3% at 1e17 / 1e18 / 1e19. The workers of
the sieve itself finished within 1% of each other: the chunks were already balanced.

### D: whole wheel turns in the direct crossing (kept, `LMO_UNROLL`, 2026-12-10)

The eight offsets of a turn held in registers, the partial first and last turns from the table: D
-1.5..-2.0%, instructions -2..-3.6%. The crossing is not bound by its instructions.

### D: segment, direct-crossing cutoff and counter block re-swept with the walk (measured, defaults kept, 2026-12-10)

| knob (default) | values: D against the default, 1e17 / 1e18 |
|---|---|
| `--seg` (32 KiB) | 8: +10.3 / +5.3%; 16: +1.1 / +1.6%; 64: -0.5 / -0.9%; 128: -1.3 / -1.5% |
| `LMO_DIRECT_Q` (512) | 256: +0.5 / +1.4%; 1024: -0.4 / +0.1%; 2048: +0.7 / +1.4%; 4096: +3.1 / +3.0% |
| `LMO_BLOCK_WORDS` (64) | 16: +1.5 / +1.6%; 32: +0.7 / +0.8%; 128: -1.7 / -0.8% |

The direct crossing's counter decrements chain through memory when several hits share a block, yet
the block-run loop that avoids that is no faster from 256 to 2048.

### D against primecount 9.1, thread for thread: the walk's branch misses (measured, open, 2026-12-10)

1e17, alpha 39.6, D alone (ours: the run's counters times phi_lmo's share of each event's samples):

| | count, 1 thread | primecount, 1 thread |
|---|---:|---:|
| D wall | 5.64 s (before the setup change) | 4.42 s |
| cycles | 22.97 G | 19.10 G |
| instructions | 63.1 G | 59.4 G |
| branch misses | 0.25 G | 0.11 G |
| L1d load misses | 0.13 G | 1.04 G |

Scaling from 1 to 6 threads was 4.05x for us against 4.70x for primecount before the setup change.
primecount's D: `D_thread` (leaves and counting) 61%, `cross_off_count` 29%, `D_hyperbola` 8%. Ours
at 1e18, 12 threads: counting 43.5% (popcount 21.5, `phi_at` 17.8, `wheel_k` 4.2), crossing 31.8%,
the leaf batches and their division 19.5%; 0.8 branch misses per leaf, 70% of them in the walk (the
counter loop's trip count, the side chosen, the popcount loop's exit). On the i5-1235U (AVX2: the
popcount loop is scalar, one word per iteration) the walk holds 65% of D's misses. A fixed-width
masked popcount would remove them with AVX-512 only, and none of the user's larger machines has it.

### D: the count walk without branches, and the block re-swept for the scalar popcount (tried, reverted, 2026-12-10)

Two thirds of D's branch misses at 1e17 were in the count walk (popcount loop 40%, the rest of
`phi_at` 16%, ~9% more sampled on `wheel_k` next to them). The walk without them: the side of the
block chosen by `cmov`, the side's words counted at a fixed width (AVX-512: 4 masked loads for a
64-word block; scalar: every word of the half block, masked), the last word masked instead of tested.
Against the walk with its branches (12 threads, medians of 3; `NO_VPOPCNT` builds the scalar popcount,
the AVX2 machines' path, on the dev PC):

| build | 1e17 D | 1e18 D | instructions |
|---|---:|---:|---:|
| AVX-512, 64-word blocks | +4.6% | +1.5% | +7..+8% |
| AVX-512, 32 | +2.5% | +3.8% | +5% |
| AVX-512, 128 | +11.0% | +10.6% | +13..+15% |
| scalar, 16 | +12.0% | -0.6% | +11..+12% |
| scalar, 32 | +24.9% | +13.1% | +20..+23% |

The fixed width counts more words than the branches skip. With the branches, scalar blocks of 16 and 32
words against 64: +5.3 / +5.6% at 1e17, +0.4 / -3.2% at 1e18. Nothing kept; 64 words stay for both
popcounts.

### D: the count walk with one masked word per step (kept, 2026-12-10)

Per leaf, at 1e17 and 1e18 (an instrumented build): 43-44% in the same word as the leaf before, 11% in
a later block (5 blocks ahead on average), and the steps forward from the last word counted are 0 or 1
word for 68% of the leaves, 2-4 words for 14%, 5-7 for 5%, 8 or more for 13%. The test for the same
word goes either way at random. The walk now takes every leaf through the same steps: the first word of
the step counted masked (0 words when it is the same word), `popcount_words` only past it, the last
word's tail masked instead of tested; the block change and the side of the block keep their branches.

A first try counted 8 words (one masked AVX-512 load) or 4 masked scalar words per step instead of one:

| machine (D, against the walk with its tests) | 8 / 4 words | 1 word |
|---|---:|---:|
| i5-11400F, AVX-512, 1e17 / 1e18 | -1.4 / -2.0% | -2.7 / -1.5% |
| i5-11400F, scalar popcount, 1e17 / 1e18 | -1.1 / -1.2% | -2.1 / -1.8% |
| i5-1235U, 1e17 / 1e18 | -3.4 / -3.6% | -4.4 / -4.1% |
| i7-4770HQ (Mac 2015), 1e16 / 1e17 | +3.7 / +3.5% | -2.0 / -1.4% |
| i7-620M (Mac 2010), 1e16 / 1e17 | +1.7 / +0.7% | -2.2 / -2.5% |

Dev PC, whole run at 1e17: branch misses 0.31 G -> 0.27 G (vector), 0.44 G -> 0.38 G (scalar), for
+1.7 / +2.3% instructions; the 4 masked scalar words took the misses to 0.29 G for +6.4%.

### D: primes 64 to 512 by whole turns (tried, reverted, 2026-12-10)

The block-run crossing (64 <= q < 512, 11.6% of D's cycles at 1e18 on the dev PC) walks multiple by
multiple and tests each byte against the block's end. A turn of such a prime is q <= 512 bytes, so its 8
multiples fall in at most two 512-byte blocks: the try crossed whole turns unrolled like the primes past
512, adding each hit to the first block's or the second's count by its offset, without a branch.

| machine (D) | N | whole turns |
|---|---|---:|
| i5-11400F, AVX-512 | 1e17 / 1e18 | 0.0 / -0.1% |
| i5-11400F, scalar popcount | 1e17 / 1e18 | +1.0 / 0.0% |
| i5-1235U | 1e17 / 1e18 | -4.1 / -2.8% |
| i7-4770HQ (Mac 2015) | 1e16 / 1e17 | -0.2 / 0.0% |
| i7-620M (Mac 2010) | 1e16 / 1e17 | +4.9 / +4.8% |

Instructions -0.3..-1.2% (the 1235U's 1e18: +3.6%, against -2.8% wall). The block-run's exit test is
one miss per block, which the turn's offsets do not save; reverted.

### D: the leaves' division and wheel index by vectors, before the walk (kept, `LMO_VLEAF`, 2026-12-10)

An instrumented run at 1e16-1e18: 89.5% of the candidates a batch reads are leaves (37-45 leaves per
batch), so a vector filter of the candidates (primecount's AVX2 compaction) has little to remove. The
leaf's cost is its own: the division (`div_fp`) and `wheel_k(v)` (v / 30, v % 30, a table) were 10% of
D's cycles at 1e18, scalar on AVX2, wheel_k inside the walk. `leaf_bits` now gives the walk each leaf's
bit for the whole batch: the double quotient set right by its remainder, floor(v / 30) the same way,
and v % 30's wheel index from 4-bit fields of two words, 8 (AVX-512DQ) or 4 (AVX2) at a time; or the
same scalar loop, which still takes wheel_k out of the walk.

| machine (D, against the walk with wheel_k inside) | scalar loop | vectors |
|---|---:|---:|
| i5-11400F, AVX-512, 1e17 / 1e18 | (0) | -8.4 / -8.8% against the scalar loop |
| i5-11400F built without AVX-512, 1e17 / 1e18 | (0) | -2.0 / -2.6% against the scalar loop |
| i5-1235U, 12 threads, 1e17 / 1e18 | -1.4 / -2.1% | +7.4 / +1.4% |
| i5-1235U, 1 thread on a P-core, 1e16 | -1.8% | -3.3% |
| i5-1235U, 1 thread on an E-core, 1e16 | -3.6% | +5.3% |
| i7-4770HQ (Mac 2015), 1e16 / 1e17 | -1.3 / -0.8% | -4.4 / -3.7% |
| i7-620M (Mac 2010, no AVX2), 1e16 / 1e17 | -1.3 / -1.3% | |

Whole run on the dev PC at 1e17, AVX-512: instructions -5.9%, cycles -5.9%, total -5.2% (-4.8% at
1e18). Gracemont's E-cores split each 256-bit operation in two, and the vector form has more of them
than the scalar loop has instructions. Intel's hybrids are the AVX2 chips with AVX-VNNI, so with
AVX-VNNI (Alder, Raptor, Arrow Lake) the scalar loop is used; the vectors with AVX-512DQ, or AVX2
without AVX-VNNI.

### count: Hirsch, Kessler and Mendlovic's O(sqrt N) method, against Gourdon (read, 2026-12-10)

D. Hirsch, I. Kessler, U. Mendlovic, "Computing pi(N): an elementary approach in O~(sqrt N) time"
(arXiv:2212.09857, v4 2023; code at github.com/PrimeCounting/PrimeCounting, C++ and Python, MIT). It is
Legendre's sum over the squarefree d with primes <= sqrt(N), without recursion: the d are counted with
their sign per cell of a log scale (the product of (1 - x^cell(p)) over those primes as a power
series, by NTT), convolved with the count of integers per cell, and the pairs that the cells' rounding
puts on the wrong side of N are set right by enumerating the numbers of a short interval (N, N + S]
and their divisors made of those primes. Time O(sqrt(N) log^3 N), O(sqrt(N) log N (loglog N)^(3/2))
with a better cell choice; space O~(sqrt N), or N^(8/15) traded for time.

Their C++ code (commit ed2acec, 2022-12-31; built with GCC 15 after `-include cstdint -Wno-error`,
its source untouched) on the i5-1235U, one thread pinned to a P-core, memory tradeoff 5 as in their
README's table; count and primecount 9.1 on the same core, best of 3; pi checked against primecount at
every N. HKM's README column is one core of an i3-1005G1 (Ice Lake, 3.4 GHz turbo).

| N | HKM | HKM's README | count | primecount 9.1 | max RSS HKM / count |
|---|---:|---:|---:|---:|---:|
| 1e10 | 0.25 s | 1.23 s | < 0.01 s | < 0.01 s | 20 MB / 5.5 MB |
| 1e11 | 1.30 s | 4.01 s | < 0.01 s | < 0.01 s | 69 MB / 5.6 MB |
| 1e12 | 5.69 s | 14.6 s | 0.02 s | 0.01 s | 261 MB / 5.6 MB |
| 1e13 | 22.2 s | 46.1 s | 0.05 s | 0.05 s | 1.03 GB / 6.5 MB |
| 1e14 | 77.2 s | 127 s | 0.16 s | 0.19 s | 4.10 GB / 9.7 MB |

On one machine, HKM takes ~480x count's time at 1e14 and 420x its memory. Its time grows x5.2, 4.4,
3.9, 3.5 per decade from 1e10 to 1e14, falling toward sqrt(N)'s x3.2, and its memory x3.4-4.0; count
grows x3.2-3.8 per decade (one thread on the i5-11400F: 0.051 / 0.166 / 0.60 / 2.27 s at 1e13-1e16).
The gap barely closes in the range HKM can run (1e15 would need ~16 GB at tradeoff 5). The bounds alone,
O(sqrt(N) log N (loglog N)^(3/2)) against O(N^(2/3) / log^2 N), meet near e^95 ~ 1e41 without
constants. Not a path for `count`'s range (up to 1e16-1e20).

### A + C: pi(v) from a table per segment (kept, `AC_PI_SEG`, 2026-12-10; replaced 2026-12-11)

A+C is 8.25e9 reads of pi(N / (p q)) at 1e18, as many as primecount's (A does not depend on y), at
7.8 cycles per read against its 5.1 (1 thread: 14.66 s against 9.55 s). Each read was 22 uops, four
on port 1: the reciprocal's 128-bit multiply, a second one for v / 30, an `imul` for v mod 30 and the
`popcnt`; the index's data pointer was reloaded every read. Since A+C runs segment by segment (122,880
numbers), each segment now builds, per turn of the wheel, the primes from its start to the turn with
the turn's byte in the low 8 bits (16 KiB), and pi(v) is that entry plus a 256 x 30 table read: no
popcount, v / 30 on 32 bits. A+C -25.5 / -29.7%, total -9.5 / -12.5% at 1e17 / 1e18; A+C 1.86 s
against primecount's 1.64 s at the same alpha. Replaced by a table per pair of numbers
([entry](#a--c-piv-from-a-table-per-pair-of-numbers-kept-ac_pi_seg-2026-12-11)).

### The cut toward sqrt(N): sieving up to N^(1/2) instead of ~N^(2/3) (measured, 2026-12-10)

With these formulas the sieve's limit is N / y; reaching sqrt(N) takes y = sqrt(N), alpha = N^(1/6).
12 threads:

| N | alpha | N / y | D | A+C | total |
|---|---:|---:|---:|---:|---:|
| 1e16 | 27.5 (default) | 1.69e9 | 0.225 s | 0.153 s | 0.435 s |
| 1e16 | 110 | 4.22e8 | 0.276 s | 0.196 s | 0.565 s |
| 1e16 | 464 (sqrt N) | 1.00e8 | 1.957 s | 0.363 s | 2.636 s |
| 1e17 | 39.6 (default) | 5.44e9 | 0.812 s | 0.565 s | 1.542 s |
| 1e17 | 160 | 1.35e9 | 1.024 s | 0.663 s | 1.971 s |
| 1e17 | 681 (sqrt N) | 3.16e8 | 5.188 s | 1.631 s | 7.848 s |
| 1e18 | 53.9 (default) | 1.86e10 | 3.287 s | 2.397 s | 6.281 s |
| 1e18 | 440 | 2.27e9 | 6.199 s | 3.866 s | 11.564 s |

The shorter sieve costs less than the special leaves gain: they grow with y, and so does the mu/lpf
table (4 bytes per n <= y, 4 GB at y = 1e9). The default alpha stays near the minimum.

### count: the day's changes together, on four machines (measured, 2026-12-10)

5990816 against the five kept changes above (33c34bf), interleaved, medians (dev PC REPS 3, the laptops
REPS 4 under `conventiladores` on the Macs); pi(N) checked against primecount up to 1e19 and at 2e19
(past 2^64: the 128-bit path, A+C's v past 2^32).

| machine | N | total | D | A+C |
|---|---|---:|---:|---:|
| i5-11400F (WSL) | 1e18 | -15.0% (6.79 -> 5.77 s) | -16.3% | -19.4% |
| i5-11400F (WSL) | 1e19 | -12.8% (26.1 -> 22.8 s) | -12.6% | -20.0% |
| i5-1235U | 1e17 | -22.5% | -20.8% | -33.9% |
| i5-1235U | 1e18 | -18.5% | -14.5% | -30.3% |
| i7-4770HQ (Mac 2015) | 1e16 | -17.7% | -17.1% | -23.8% |
| i7-4770HQ (Mac 2015) | 1e17 | -17.5% | -16.1% | -24.1% |
| i7-620M (Mac 2010) | 1e16 | -20.8% | -10.8% | -38.3% |
| i7-620M (Mac 2010) | 1e17 | -21.5% | -10.4% | -38.2% |

The dev PC's 1e17 runs in that round were disturbed (HEAD 2.75 s against its usual 1.86 s); its
cycles went -12.5 / -13.9 / -14.2% at 1e17 / 1e18 / 1e19. The Mac 2010 gains the most in A+C
and the least in D.

### A + C: pi(v) from a table per pair of numbers (kept, `AC_PI_SEG`, 2026-12-11)

The table per turn above still cost each read v / 30, v mod 30 and two dependent loads (the turn's
entry, then the 256 x 30 table by its byte): ~6 cycles per read at 1e17, sum_pi_seg 30% of a
one-thread run. The table per pair of numbers holds u[i] = the primes in [low, low + 2i], 16 bits
each: an even v is no prime, so pi(low + d) = pi(low - 1) + u[(d + 1) / 2] for d even or odd, and a
read is the reciprocal's multiply and shift, a subtract, a shift and one load. The segment's table
is 120 KiB at 512 count words (out of L1d), built from the index's bytes by a 256 x 16 table. A+C
wall against the per-turn table at 512 words, by segment size in count words (240 numbers each),
interleaved medians (dev PC REPS 3, laptops REPS 4, the Macs under `conventiladores`):

| machine | N | 256 words (60 KiB) | 512 (120 KiB) | 768 (180 KiB) | total at 512 |
|---|---|---:|---:|---:|---:|
| i5-11400F (WSL) | 1e17 | -46.1% | -49.3 / -50.2% | -46.7% | -15.1 / -17.4% |
| i5-11400F (WSL) | 1e18 | -46.2% | -49.0 / -48.2% | -47.2% | -17.0 / -18.1% |
| i5-1235U | 1e17 | -31.3% | -37.5% | -37.6% | -14.8% |
| i5-1235U | 1e18 | -29.6% | -31.1% | -32.0% | -9.2% |
| i7-4770HQ (Mac 2015) | 1e16 | -47.1% | -45.3% | -42.2% | -13.0% |
| i7-4770HQ (Mac 2015) | 1e17 | -46.7% | -45.3% | -40.6% | -14.0% |
| i7-620M (Mac 2010) | 1e16 | -48.2% | -47.9% | -46.0% | -14.7% |
| i7-620M (Mac 2010) | 1e17 | -47.4% | -47.5% | -45.4% | -16.5% |

(The dev PC's two figures at 512 are two rounds.) On the dev PC 64 and 128 words (15 and 30 KiB,
inside L1d) gave -34.3 / -41.4% at 1e17 and -29.6 / -41.2% at 1e18, and 1016 words -44.6 / -44.0%:
the reads miss L1 at 512 and still win, since every segment pays its own setup (two `upto` per
prime with leaves there, the visit of every C prime). 512 stays the default (the Mac 2015 is 2%
faster in A+C at 256, the 1235U 1% at 768). pi(N) matches primecount up to 1e19 and at 2e19 (the
128-bit path); the per-turn table and its toggle are gone, `AC_PI_SEG=0` reads every pi(v) by
`upto`. Against primecount 9.1 `--AC` at the same alpha on the dev PC (2 runs each): 1e17 1.30 s
against 2.26-2.43 s on one thread, 0.22 s against 0.41 s on 12; 1e18 5.66-6.00 s against 9.88-9.91 s
on one, 0.99 s against 1.73 s on 12 (0.54-0.59x).

### count against primecount 9.1, term by term (measured, 2026-12-11)

Dev PC, WSL, 12 threads, the same alpha, one run each (primecount's `-s` times; its D builds its
factor table inside, so ours is shown with the mu/lpf table):

| term | 1e17 count | 1e17 primecount | 1e18 count | 1e18 primecount |
|---|---:|---:|---:|---:|
| A+C | 0.248 s | 0.423 s | 0.985 s | 1.722 s |
| B | 0.096 s | 0.128 s | 0.332 s | 0.463 s |
| D + mu/lpf table | 0.804 + 0.054 s | 0.667 s | 3.008 + 0.132 s | 2.448 s |
| total | 1.247 s | 1.226 s | 4.557 s | 4.656 s |

Our A+C holds 5.6e12 (1e17) of what primecount counts in D (the two differ by exactly that). D alone
at 1e17 on one thread (ours: the run's `perf stat` counts times phi_lmo's share of each event's
samples): 21.5 G cycles, 58.8 G instructions, 4.91 G branches, 0.22 G branch misses; primecount's
whole `--D` run 19.6 G, 59.4 G, 4.95 G and 0.11 G. The same work, and the cycles we lose are the
0.11 G extra misses (~18 cycles each). WSL has no precise (PEBS) sampling to place them.

The fleet's primecount is older (8.1 on the i5-1235U, 7.16 on the Macs, other splits): only the dev
PC's 9.1 compares.

### count: alpha around the default (measured, default kept, 2026-12-11)

With A+C and B now well ahead of primecount's and D behind, the best alpha could have moved. Dev PC,
12 threads, medians of 3 interleaved rounds, total wall by alpha as a factor of the default:

| N | 0.6 | 0.75 | 0.9 | 1.0 | 1.15 | 1.3 |
|---|---:|---:|---:|---:|---:|---:|
| 1e16 | 361 ms | 345 | 343 | 350 | 341 | 339 |
| 1e17 | 1294 ms | 1240 | 1221 | 1219 | 1230 | 1231 |
| 1e18 | 4865 ms | 4675 | 4603 | 4598 | 4571 | 4559 |

Flat from 0.9 to 1.3 (D itself moves under 1%); the default stays.

### D: the counter block on the machines without AVX-512 (measured, default kept, 2026-12-11)

primecount sizes its counters by the segment's height (sqrt(sqrt(low)) times a constant: 16-32 words
with POPCNT, 128 with AVX-512). D against 64-word blocks, interleaved medians (REPS 3):

| machine | N | 16 words | 32 | 128 |
|---|---|---:|---:|---:|
| i5-1235U | 1e18 | +0.1% | -0.05% | +2.2% |
| i7-4770HQ (Mac 2015) | 1e16 / 1e17 | +0.2 / -0.6% | +0.2 / -0.7% | +2.8 / +3.2% |
| i7-620M (Mac 2010) | 1e16 / 1e17 | +0.1 / -0.7% | +0.5 / 0.0% | +2.0 / +3.0% |

(The 1235U's 1e17 round moved A+C, which the block does not touch, by 14%: discarded.) Flat from 16
to 64 words, 128 loses: a block by the segment's height has nothing to gain here, and it was not
tried.

### mu/lpf table: its pages first touched by the threads that fill it (kept, 2026-12-11)

`mu_lpf_table` zeroed its y + 1 entries in one thread before the blocks filled them in parallel: 216
MB at 1e18, page faults included. Now the vector starts uninitialized (`NoInitAlloc`) and every block
writes all its entries. Table 0.045 -> 0.025 s at 1e17, 0.131 -> 0.067 s at 1e18 (dev PC, WSL, 12
threads); total, medians of 5: 1e16 -3.0%, 1e17 -2.1%, 1e18 -1.4%. Native Linux gains less (page
faults cost less there): i5-1235U -1.2 / -0.6 / -1.4% at 1e16 / 1e17 / 1e18, Mac 2015 -0.4..0.0%.
With it the dev PC's totals pass primecount's: 1.194 s against 1.226 s at 1e17, 4.497 s against
4.656 s at 1e18.

### D: the scalar popcount by groups of 4 words, on the hybrids only (kept, 2026-12-11)

Precise branch-miss samples (`br_misp_retired.all_branches`, PEBS; WSL has none) of D at 1e17 on
one P-core of the i5-1235U, by source line of phi_lmo: the exit of `popcount_words`' word loop (the
spans run 1 to 32 words) 46% of them; the block change of the walk 15% and the choice of the block's
side 8%; `popcount_step`'s branch to a longer step 12%; the exit of the crossing's block-run loop
(64 <= q < 512) 5%; `tiers_of` 4%.

Without AVX-512 `popcount_words` now takes groups of LMO_POPC_GROUP words, the last one masked word
by word (no branch for a span up to a group); the segment's words are padded by 7 for the reads past
the end. Against a word at a time (g1, the old loop), interleaved medians (REPS 3-4):

| machine | N | g4 D | g4 total | g8 D | g8 total |
|---|---|---:|---:|---:|---:|
| i5-1235U | 1e17 / 1e18 | -2.2 / -2.2% | -0.9 / -1.3% | -1.9 / -0.8% | -0.7 / -0.6% |
| i7-4770HQ (Mac 2015) | 1e16 / 1e17 | +0.8 / +0.8% | +0.4 / +0.7% | +4.8 / +4.9% | +3.1 / +3.4% |
| i7-620M (Mac 2010) | 1e16 / 1e17 | +0.7 / +0.8% | +0.3 / +0.9% | +2.8 / +3.5% | +1.8 / +2.6% |
| i5-11400F, scalar build | 1e17 / 1e18 | +0.4 / +0.3% | +0.8 / +0.2% | +1.3 / +1.2% | +1.1 / +0.9% |

One thread pinned at 1e16 on the 1235U, D: P-core 1.432 -> 1.367 s (-4.5%), E-core 2.430 -> 2.368 s
(-2.6%). Groups of 4 are the default where `__AVXVNNI__` is defined (the hybrids, as with the
vector leaves), a word at a time elsewhere; `-DLMO_POPC_GROUP_SET=n` overrides. The AVX-512 path
(one masked 8-word load) is unchanged.

### count against primecount 9.1 on native Windows (measured, 2026-12-11)

The comparison above ran in WSL, whose primecount 9.1 is 4-6% slower than MSYS2's native package on
the same PC; ours runs at the same speed in both. Native, default alpha each, 12 threads, process
wall from PowerShell (median of 11 at 1e11-1e16, 3-5 at 1e17-1e18):

| N | count (HEAD 28c1404) | count (this section's changes) | primecount | ratio now |
|---|---:|---:|---:|---:|
| 1e11 | 15.1 ms | 14.3 ms | 11.3 ms | 1.27 |
| 1e12 | 19.4 ms | 17.2 ms | 13.4 ms | 1.28 |
| 1e13 | 31.3 ms | 23.8 ms | 19.1 ms | 1.25 |
| 1e14 | 55.6 ms | 43.7 ms | 35.7 ms | 1.22 |
| 1e15 | 110.6 ms | 102.2 ms | 96.5 ms | 1.06 |
| 1e16 | 340.8 ms | 332.8 ms | 322.8 ms | 1.03 |
| 1e17 | 1216 ms | 1213 ms | 1181 ms | 1.03 |
| 1e18 | 4505 ms | 4458 ms | 4390 ms | 1.02 |

(1e17-1e18: before the A+C segments and the pool, which change nothing there.) An empty static
program takes 7.4 ms to run from PowerShell, 9.3 ms if it starts one thread; `count 10` 10.1 ms,
`primecount 10` 8.8 ms. At 1e14 on one thread at primecount's alpha (26.4) the two nearly tie (D
104 against 90 ms, A+C 27 against 32 ms); with 12 threads A+C scaled 1.5x against primecount's 3.6x
and D 3.6x against 6.9x.

alpha, native, 12 threads, factors of the default: flat from 1.0 to 1.6 at 1e14-1e18, 2.0 and up
lose (1e17: 1209, 1203, 1210, 1248, 1304, 1383 ms at 1.0, 1.3, 1.6, 2.0, 2.5, 3.0). primecount's
own alpha is larger (26.4, 32.6, 40.5, 51.5, 67.1 at 1e14-1e18 against our 9.9, 17.6, 27.5, 39.6,
53.9). By internal totals at 1e12-1e15 one thread prefers a larger alpha than twelve (1e12: 15 ms
at alpha 8-16 against 23 ms at the default 1.1; 1e14: 151 ms at 16 against 163 at 9.9), twelve the
default within 1-2 ms: not changed.

### A + C: segments growing from 32 words (kept, 2026-12-11)

Each A + C task is a segment of v (or the C1 leaves of one p). Timed task by task on one thread, the
first two of 82 segments took 12.7 and 12.4 ms of 33 ms at 1e14, the first of 258 15.6 of 77.5 ms at
1e15: the reads crowd the lowest v, at 1.6 ns each there against 0.6 ns later (their p_j are the
largest, so the reciprocals' arrays are read far out of L1), and with 12 threads A + C could not go
below its first segment. Now a segment spans at most 1/AC_GROWTH = 1/4 of the v before it, from
AC_SEG_MIN_WORDS = 32 words (7,680 numbers) up to the 512 of before (`-DAC_GROWTH_SET=0`: all 512).
Native Windows, 12 threads, A + C / total by internal times (medians of 7):

| N | all 512 | 4, from 32 | 8, from 16 | 2, from 64 |
|---|---:|---:|---:|---:|
| 1e13 | 8 / 24 ms | 2 / 19 | 2 / 19 | 2 / 17 |
| 1e14 | 18 / 51 | 6 / 40 | 6 / 39 | 6 / 40 |
| 1e15 | 25 / 111 | 17 / 102 | 18 / 99 | 22 / 102 |
| 1e16 | 62 / 330 | 60 / 331 | 60 / 327 | 65 / 331 |
| 1e17 | 235 / 1169 | 236 / 1171 | 234 / 1170 | 237 / 1171 |

Total wall against all 512 (interleaved medians, REPS 5-7):

| machine | 1e13 | 1e14 | 1e15 | 1e16 |
|---|---:|---:|---:|---:|
| i5-11400F (WSL) | -31.8% | -27.1% | -6.4% | -0.9% |
| i5-1235U | -37.5% | -22.9% | -6.4% | +0.9% |
| i7-4770HQ (Mac 2015) | -33.3% | -21.7% | -3.0% | -0.1% |
| i7-620M (Mac 2010) | -26.3% | -17.5% | -0.5% | -0.3% |

(The 1235U's 1e16: D, which the change does not touch, +1.3%.) 1e17 unchanged.

### count: workers kept alive between the parallel steps (kept, 2026-12-11)

Creating and joining 11 std::threads: 0.46-0.49 ms on native Windows, 0.51-0.56 ms in WSL, 0.13-0.19
ms on the i5-1235U's Linux; a Gourdon run has a dozen parallel steps (B, the mu/lpf table, two sets
of reciprocals, Phi0, D's tiers in two passes, its hyperbola, its sieve, A + C). `run_workers` runs
them on a pool started at the first step (`-DWORKER_POOL_SET=0`: fresh threads per step, as before);
the base sieve, shared with eratostenes, keeps its own threads. Native Windows, process wall from
PowerShell (median of 11): -1.3..-2.5 ms at 1e11-1e16 (1e11 16.6 -> 14.3 ms, 1e16 335.3 -> 332.8 ms).
WSL, interleaved medians of 7: 1e11 -16.7%, 1e13 -12.5%, 1e14 -2.8%, 1e15 -2.0%, 1e16 -2.7%, user
cycles +0.2..+4% (the idle workers' wake-ups). Linux, 1e12 / 1e13 / 1e14 / 1e15: i5-1235U -11.1 /
-17.6 / -2.7 / -3.8% (user instructions +2..+11%, cycles +2..+15%: to look at if the pool ever
costs wall time), Mac 2015 0 / 0 / 0 / -0.4% (1e11 -14%), Mac 2010 -4.2 / 0 / 0 / +0.9%.

### count past 1e21: the cap on y (measured, lifted the same day, 2026-12-12)

The user's i5-13500 (20 threads, 62.6 GiB), count 28c1404 against primecount 9.1, one run each:
1e19 0.95x, 1e20 0.99x, 1e21 1.03x, 1e22 1.11x, 1e23 1.73x (4859 s against 2809 s). primecount
grows 3.9-4.0x per decade throughout; count 4.1, 4.0, then 4.3 and 6.25x. y is capped at INT32_MAX
(`Y_MAX`, cut_y), which first bites at 1e22: the default alpha asks y = 2.87e9 there (alpha 133.1)
and 7.35e9 at 1e23 (158.4), so the run gets alpha 99.7 (x0.749) and 46.3 (x0.292). The same
fractions of the default alpha at 1e19 on the dev PC (WSL, 12 threads, 2 rounds): total 16.5-16.8 s
at 1.0, 17.8-18.6 s at 0.749 (+6..+13%), 24.3-24.7 s at 0.292 (+46..+48%; B 1.2 -> 4.0 s, D 10.8 ->
16.0 s). Memory, estimated from the layouts (not measured): with the cap, ~25 GiB at 1e22 and ~40
GiB at 1e23 during D (count index 19.6 GiB, mu/lpf table 8 GiB, D's candidate tiers ~10.7 GiB at
8 bytes per candidate per tier, tier fractions summing to ~0.67 of y), within the server's RAM.
Without the cap, 1e23's y = 7.35e9 would need ~86 GiB in today's layout (mu/lpf 27.4 GiB, tiers
36.5 GiB, the primes up to y past 2^32): lifting it needs the y-sized tables compacted first.

### count: the y-sized tables compacted, y up to sqrt(N) past 2^64 (kept, 2026-12-12)

What lifts the cap above. The mu/lpf table keeps only the n coprime to 30, by wheel index (4 bytes
per 30/8 numbers, 1.07 y bytes): every reader wants the n with lpf past a prime >= 5 (Phi0's p_k >= 5
once `GOURDON_MIN` = 625, up from 100; LMO's leaves start past 13), so its loops (Phi0, LMO's ordinary
and easy leaves, the levels' first v) walk wheel indices. An lpf past INT32_MAX (a prime n once y
passes 2^31) is stored as INT32_MAX: the readers compare it only with primes up to N^(1/4). D's
candidate tiers become one bitmap per tier over those wheel indices (y / 30 bytes each, where a
list of (n, lm[n]) took 8 bytes per candidate per tier); a level's start in a chunk is a wheel
index (O(1), no binary search), and the walk down reads the sign and lpf from the table. Bit j of
word i is k = 64 i + 63 - j, so going down k is going up j: each step clears the lowest set bit
(`w &= w - 1`, 1 cycle) where clearing the highest (lzcnt, sub, shlx, andn) chained 5 cycles per
candidate, which was the whole first cost of the bitmaps (1e17, one thread, user cycles: compact
table alone 31.57 G, tiers walked from the top bit 33.17 G, from the low bit 31.77 G; branch misses
264 -> 275 M, the word changes). The primes list is 64-bit (sentinel UINT64_MAX; its three
products against the sentinel became divisions or an isqrt bound), and the leaves' divisors are 64-bit
on the 128-bit path. y stays capped at INT32_MAX below 2^64 (`leaf_bits` converts 32-bit signed
divisors, and y <= sqrt(N) < 2^32 there anyway); past 2^64 it may reach sqrt(N).

WSL, dev PC, interleaved medians of 5 against round 24 (checks: ./count, --lmo and the default at
100..1e14, -t 1, --int128, primecount 1e17..2e19): total -3.0 / -2.5 / -1.7 / -0.5% at 1e14 / 1e16
/ 1e17 / 1e18, D -5.3 / -2.3 / -3.0 / -1.4%. y past 2^31 and 2^32 on the 128-bit path, native Windows
(32 GiB): 2e19 at y = 2.06e8 (default), 2.44e9 (alpha 900) and 4.47e9 (alpha 1700, y = sqrt(N))
against primecount's 460637655126005490; 1e20 at y = 4.14e8 (default), 2.32e9 and 4.64e9 against the
published 2220819602560918840; all six exact (peak working set 7.2 GiB at y = 4.47e9). 1e19, WSL,
interleaved medians of 5: total -1.9%, D -1.4% (17.93 -> 17.58 s). Fleet against round 24, medians of
5 at 1e13-1e17 (checks ok): i5-1235U -0.2..-3% (1e14 +2.8%, at 37 ms), Mac 2015 total 0..+0.7% with D
+0.9..+1.6% at 1e15-1e17, Mac 2010 total within 0.8% with D 0..+1.1% (the walk reads lm once per
candidate, 4 bytes at its own position, where the lists streamed 8 bytes per candidate; on the Macs
that costs about what the smaller table saves). Peak RSS, WSL, default alpha, before -> after: 1e18
0.58 -> 0.21 GiB, 1e19 1.59 -> 0.56 GiB, 1e20 4.51 -> 1.54 GiB. Estimated from the layouts (1e20's
1.5 GiB matches): 1e22 at its default y = 2.87e9 ~12 GiB during D (count index 6.2, mu/lpf 2.9,
tiers ~0.9, primes 1.0, reciprocals 1.2), 1e23 at y = 7.35e9 ~34 GiB (19.6, 7.3, ~2.1, 2.6, 2.9),
against ~25 and ~40 GiB before with y capped at 2^31 (the count index's sieve also holds its base
bitmap at startup, +half of it). The 1e19 runs at the capped alphas' fractions predicted -6..-13% at
1e22 and about a third off at 1e23; the server will tell.

### count: P2 by recursion, nothing sieved past sqrt(N) (measured, 2026-12-12)

The user's idea, already `--p2-rec` (pi_rec): each pi(N/p), p in (N^(1/3), sqrt(N)], solved again by
the same formula with the primes up to sqrt(N/p); one level down the values are at most (N^(2/3))^(2/3)
= N^(4/9) < sqrt(N), read from the count index, so the recursion is two levels deep and nothing is
sieved past sqrt(N). Against `--lmo` (the same phi(N) and y, P2 by one sieve pass over (sqrt(N), N/y]),
WSL, one thread:

| N | --lmo | --p2-rec | ratio | phi nodes in the pi(N/p) |
|---|---:|---:|---:|---:|
| 1e10 | 0.005 s | 0.010 s | 2x | 1.10e6 |
| 1e11 | 0.006 s | 0.059 s | 10x | 8.96e6 |
| 1e12 | 0.021 s | 0.438 s | 21x | 7.19e7 |
| 1e13 | 0.077 s | 2.611 s | 34x | 4.89e8 |
| 1e14 | 0.346 s | 18.77 s | 54x | 3.70e9 |

The recursion grows x5.9, 7.4, 6.0, 7.2 per decade (its nodes x7.4-8.1), near N^(5/6)'s x6.8: each
pi(N/p) pays its own phi, ~(N/p)^(2/3), and the sum over the ~pi(sqrt N) values of p is ~N^(5/6);
the sieve pass pays the range (sqrt(N), N/y] once for all of them. Memory stays at sqrt(N), time
does not: at this slope 1e20 would take ~2e6 s on one thread.

### D against primecount 9.1 after 23f495a: where the gap was not (measured, 2026-12-12)

Term by term (WSL, dev PC, same alpha, 12 threads) count's D was 17-23% behind primecount's at
1e17-1e19 (0.755 / 2.84 / 10.9 s against 0.630 / 2.37 / 8.89 s), with A + C and B well ahead. D
alone at 1, 6 and 12 threads looked like worse scaling (1e18: 4.60x from 1 to 6 threads against
4.97x), but in user cycles both grow alike from 1 to 6 threads (count's `phi_lmo` 73.9 -> 91.3 G,
+23.5%; primecount's `D_thread` + `cross_off_count` + `D_hyperbola` 68.9 -> 84.9 G, +23.2%), and
SMT adds 1.48x to both: the gap is cycles per thread, ~+10-14%. Timers inside D (1e17-1e18, 1 to 12
threads): the setup and tiers 10-27 ms at 12 threads, the hyperbola's E 6% of D in parallel, the sieve's workers
within 1% of each other. Nor the mu/lpf table's traffic: each level reads its own stretch of it (370
M candidates in 15.6 M bitmap words at 1e17, ~5 GB streamed; primecount's 16-bit mod-210 table is
2.3x fewer bytes per number), yet a 16-bit copy for D (|e| clamped, q < 32767) changed nothing (1e17
/ 1e18 D 0.712 / 2.653 s against 0.710 / 2.645). What was left: 0.55 branch misses per leaf (332 M
leaves at 1e17), a third of them in the count walk, and ~10 instructions per candidate in the
gathering.

### D by vectors on AVX-512: the walk, the gathering and the small primes' crossing (kept, 2026-12-12)

Three changes, all with vpopcntq (`LMO_VPOPCNT_ON`; the AVX2 machines keep the scalar paths):

- **The walk forward only, counted into a vector** (`LMO_VWALK`). The words a leaf's step passes
  are added up by lanes in a vector V that no leaf reduces: 8 words a load, the last one masked
  (a step of 0 is a load of 0 lanes); the batch adds each leaf's V into a sum of all and a sum of
  the negative ones, and reduces the two once (sum of all minus twice the negatives). No shorter
  side, no `popcount_step` branch, no per-leaf reduction; only steps of 8 words or more loop. D
  -6.8 / -9.4% at 1e17 / 1e18 (0.769 -> 0.717, 2.956 -> 2.678 s); branch misses 0.275 -> 0.236 G
  at 1e17, one thread. 128-word blocks with it: the same.
- **The block change from prefix sums** (`LMO_VPRE`): the counters' prefix sums, 16 a vector by
  4 shifted adds, once per level and segment that walks; the block change is then a load and a
  masked move. Scalar prefix sums cost 3 G instructions at 1e17 and won nothing; by vectors, misses
  0.236 -> 0.194 G for +1.6 G instructions, D -0.7..-2.0% at 1e17-1e19 (two rounds).
- **The leaves gathered a word at a time** (`LMO_VGATHER`): a candidate word's 64 entries of lm in
  4 vectors, reversed to k down, |e| > q under the tier's bits, n and e packed by vpcompressd (in
  registers, then stored whole) into batches of 64 to 127. 20 candidates a word at 1e17 had taken
  ~10 instructions each. D a further -7 / -6% (0.710 -> 0.661, 2.656 -> 2.493 s); instructions -7%.
- **The primes below 512 crossed off by masks, 8 words a load** (`LMO_MASK_Q`): the masks of
  q's multiples kept in word order (mw[r] for the word whose first turn is 8 r mod q, consecutive
  words, consecutive masks, padded by 7 for the loads that wrap), andnot into the segment, the bits
  removed counted by vpopcntq per block. 4096 words a segment cost ~1000 cycles whatever q, where
  q's ~2^18 / q multiples one by one cost ~10 instructions each (64-512) and the words one at a time
  ~7 (below 64). Thresholds, D against none: 256 -8.9 / -8.0%, 512 -10.6 / -9.7%, 1024 -7.0 /
  -7.7% at 1e17 / 1e18; instructions 75.7 -> 66.9 G at 1e17, one thread.

WSL, dev PC, 12 threads, interleaved medians of 5 against 23f495a (checks: ./count at 625..3.1e16,
-t 1, --lmo and the default at 100..1e14, --int128, --seg 1..1024, primecount 1e17..2e19; the same
for the scalar build, `NO_VPOPCNT`):

| N | total | D | cycles | instructions |
|---|---:|---:|---:|---:|
| 1e15 | -12.9% (0.074 s) | -21.8% | -22.0% | -26.6% |
| 1e16 | -17.5% (0.246 s) | -25.6% | -19.7% | -23.0% |
| 1e17 | -16.4% (0.935 s) | -24.5% (0.572 s) | -17.5% | -20.5% |
| 1e18 | -15.7% (3.574 s) | -23.5% (2.167 s) | -16.3% | -18.6% |
| 1e19 | -14.2% (14.15 s) | -21.9% (8.41 s) | -14.7% | -16.8% |

D now runs ahead of primecount's on the dev PC (0.572 / 2.167 s against 0.631 / 2.34 s at 1e17 /
1e18), and the totals are 0.80x at 1e18 (3.57 against 4.46 s) and 0.78x at 1e19 (14.15 against
18.05 s).

### D: the small primes' masks in word order, scalar, up to 128 (kept, 2026-12-12)

The scalar loop over the masks moved its index per word (add, compare, cmov: a 2-3 cycle chain per
word); in word order it moves once per 8 words, and the masks reach the primes below 128 instead
of 64. D against the old loop, medians of 4-6 (1e16-1e18):

| machine | masks below 64 | below 128 | 192 / 256 against 128 |
|---|---:|---:|---:|
| i5-11400F, `NO_VPOPCNT` (1e17 / 1e18) | -1.4 / -1.6% | -2.2 / -2.4% | |
| i5-1235U | -1.9..-3.0% | -4.3..-5.5% | -0.9..-0.4% / -0.7..-0.1% |
| Mac 2015 (i7-4770HQ) | -2.0..-2.2% | -3.2..-3.7% | +0.3..+0.7% / +1.1..+1.9% |
| Mac 2010 (i7-620M) | -1.6..-2.8% | -1.8..-3.3% | +0.3% / +1.6..+2.2% |

The final tree against 23f495a on the scalar machines (all threads, medians of 4-6, checks ok):

| machine | N | total | D |
|---|---|---:|---:|
| i5-1235U | 1e16 / 1e17 / 1e18 | -2.2 / -3.6 / -2.5% | -4.4 / -5.0 / -3.7% |
| Mac 2015 | 1e15 / 1e16 / 1e17 | -3.4 / -3.1 / -2.6% | -5.0 / -4.3 / -3.6% |
| Mac 2010 | 1e15 / 1e16 / 1e17 | -2.3 / -2.8 / -1.6% | -3.9 / -3.9 / -2.7% |

Native Windows on the dev PC (static build, MSYS2's primecount 9.1, same alpha, medians of 3,
seconds):

| N | count A + C | count D | count total | primecount A + C | primecount D | primecount total | ratio |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1e17 | 0.223 | 0.544 | 0.908 | 0.398 | 0.588 | 1.123 | 0.81 |
| 1e18 | 0.942 | 2.142 | 3.529 | 1.598 | 2.157 | 4.219 | 0.84 |
| 1e19 | 4.068 | 8.287 | 13.96 | 7.316 | 8.403 | 17.51 | 0.80 |
| 1e20 | 18.12 | 38.25 | 62.35 | 31.12 | 32.04 | 70.08 | 0.89 |

(1e20: mean of 2.)

At 1e20 count's D falls behind (1.19x; x4.6 from 1e19 against primecount's x3.8): see Open
threads.

### D by AVX2 vectors: the gathering and the crossing kept, the walk not (2026-12-12)

The same three forms without vpopcntq (`LMO_V256_ON`: AVX2, no AVX-512 VPOPCNTDQ): popcounts by
bytes from a 4-bit table (two pshufb), summed by psadbw; the gathering 8 entries of lm a vector,
the qualifying ones packed by vpermd with indices from a 256-entry table (highest lane first, so
no reversal), the tier's byte bit-reversed by another; the crossing 4 words a vector, the removed
bits counted by bytes per block (16 passes of 8 at most: `LMO_BLOCK_WORDS` <= 64). The walk's
byte counts are summed to 64-bit lanes once per step (a lane can take a word from every step).

D, medians of 4-6 against the scalar paths (all threads unless noted; 1e16-1e17 on the Mac,
1e17-1e18 on the 1235U, 1e16-1e18 on the dev PC built `-mno-avx512f`):

| variant | Mac 2015 (Haswell) | i5-1235U | 1235U P-core, 1 thread | 1235U E-core, 1 thread | dev PC, AVX2 |
|---|---:|---:|---:|---:|---:|
| walk | +1.8..+2.2% | +0.6..+0.8% | -8.3% | +3.2% | |
| gathering | -3.2..-4.1% | -2.3..-3.2% | -4.7% | -4.5% | |
| crossing below 512 | -2.5..-3.5% | +1.6..+1.8% | -1.3% | +0.9% | |
| all three, crossing below 512 | -4.2..-4.9% | -1.1..-1.2% | -14.1% | -0.2% | -7.7..-8.8% |
| gathering, crossing below 128 | -6.0..-7.2% | -3.1..-3.3% | -5.9% | -3.9% | |
| gathering, crossing below 256 | **-7.2..-8.4%** | **-3.8%** | -7.3% | -4.7% | -4.5..-7.2% |
| all three, crossing below 256 | | | | | -8.9..-9.5% |

The Mac at 192 and 384 within 0.2-0.9% of 256; at 1024 D +0.7..+6.0% against no vectors. The walk wins where the core
has two shuffle ports at full width (Golden Cove, the dev PC's Cypress Cove) and loses on Haswell
(one) and Gracemont (128-bit halves); AVX2-only cores without AVX-512 are Haswell to Comet Lake
and the hybrids, so the AVX2 default is the gathering and the crossing below 256, the walk off
(`-DLMO_VWALK_SET=1` builds it). Checks as above for the four forms (AVX-512, AVX2, AVX2 by
`NO_VPOPCNT`, scalar by `-mno-avx512f -DNO_AVX2_D`); the Mac 2010 and the i5-3470 (no AVX2) keep
the scalar paths.

### D's segments grow along the sieve, up to a quarter of the L2; 32 KiB where cores share an L2 (kept, 2026-12-12)

At 1e20 D was 1.19x primecount's (native Windows, dev PC) while level at 1e19. From 1e19 to 1e20
(WSL, 12 threads, same alpha) D grew x4.26 against primecount's x3.75. The hard leaves grew x3.5
and the segments x3.7, but the level-segment pairs grew x5.8 (1.63e8 -> 9.42e8, from rdtsc timers
per phase): every level visited in every segment pays its crossing setup, its walk start and its
counters' prefix sums, and the levels grow with y. primecount's D segments are 128 KiB
(`L1_CACHE_SIZE` in `primecount-config.hpp`), ours were 32. `--seg` on the dev PC, D medians:

| N | 32 KiB | 64 KiB | 128 KiB | 256 KiB |
|---|---:|---:|---:|---:|
| 1e14 | **0.016** | 0.021 | 0.027 | |
| 1e15 | **0.043** | 0.055 | 0.070 | |
| 1e16 | 0.149 | **0.144** | 0.195 | |
| 1e17 | 0.570 | 0.555 | **0.546** | |
| 1e18 | 2.165 | 2.081 | **2.037** | 2.061 |
| 1e19 | 8.402 | 8.021 | **7.813** | 7.907 |
| 1e20 (mean of 2) | 37.49 | 35.90 | **35.13** | 35.42 |

Large segments lose low down, so the segments now grow with the chunks: a chunk whose length reaches g segments of 32 KiB (g a power
of 2) is sieved g at a time as one of g x 32 KiB, its length rounded down to a multiple of g, up
to a quarter of cpu0's L2 between 32 and 128 KiB (`LMO_SEG_MAX_KIB_SET` overrides; `--seg` fixes
one size as before). Against 32 KiB fixed, D medians of 4-6:

| machine | 1e15 | 1e16 | 1e17 | 1e18 | 1e19 | 1e20 |
|---|---:|---:|---:|---:|---:|---:|
| dev PC, up to 128 KiB | -2.3% | -3.4% | -4.4% | -6.2% | -7.6% | -6.9% |
| dev PC, up to 64 KiB | -2.3% | -3.4% | -4.0% | -4.3% | -5.1% | |
| Mac 2015, up to 64 KiB | -0.6% | -1.6% | -1.6% | | | |
| Mac 2015, up to 128 KiB | -0.6% | -0.9% | -1.5% | | | |
| Mac 2010, up to 64 KiB | +0.5% | -0.4% | -0.2% | | | |
| Mac 2010, up to 128 KiB | +1.6% | +1.4% | +0.3% | | | |
| i5-1235U, up to 128 KiB | | +11.8% | +10.8% | +8.7% | | |
| i5-1235U, up to 64 KiB | | +10.1% | +8.7% | +7.3% | | |

The 1235U loses with all threads, while one thread alone ties on an E-core and wins on a P-core
(1e17, `--seg` 32 / 64 / 128: P 4.566 / 4.520 / 4.494 s, E 8.123 / 8.114 / 8.142 s). Pinned at 1e17
(32 fixed / up to 64 / up to 128): one E-core cluster, 4 threads, 2.077 / 2.470 / 2.600 s (+19%,
+25%); both clusters, 8 threads, 1.044 / 1.244 / 1.312 s; the P-cores, 4 threads, 2.140 / 2.092 /
2.063 s (-2.2%, -3.6%). Four cores sieving segments out of L1 on one shared L2 saturate it. So the
cap is 32 KiB when some L2 has more logical CPUs on it than its L1d has (an E-core cluster): the
hybrids (1235U, i5-13500, 255HX) keep D as before.

Native Windows, dev PC, 1e20, same alpha (mean of 2): D 35.62 s (was 38.25), total 60.46 s against
primecount's 32.20 and 70.17 s: D 1.11x, total 0.86x (was 1.19x and 0.89x). Checked (`check_ab`,
-t 1 / 3, --int128, --lmo, --seg 1..1024, primecount at 1e17-1e20) with the default, the scalar
paths, and caps of 256 and 1024 KiB (g up to 32).

### D past 2^64: the narrow walk at the levels with N / p below 2^63 (kept, 2026-12-12)

With the growing segments, D's phases by rdtsc timers summed over the workers (WSL, dev PC, 12
threads, same alpha), 1e19 -> 1e20: the walk 126 -> 625 Gcycles (x4.95), the crossing 63 -> 262
(x4.2), the hyperbola's events 32 -> 139 (x4.3), its sums before the workers 0.68 -> 2.92 s; the
leaves x3.5. Per leaf the walk went from 30 to 42 cycles: past 2^64 (`WIDE<T>`) every leaf took
one divq of a 128-bit N / p, one at a time on the divider, with n in 64 bits and no gathering by
vectors. Yet at 1e20 every level's N / p is below 2^63 from p = 11 on, y = 4.1e8 fits 31 bits and
the leaves' v stay below 2^52: what the fast path below 2^64 needs. The walk is now a lambda
instantiated twice, narrow (n in 32 bits, `leaf_bits`, the gathering) and wide; past 2^64 each
level takes the narrow one when N / p < 2^63, y <= 2^31 - 1 and the sieve's top < 2^52.

| machine (D's paths) | N | D before | D after | change | total |
|---|---|---:|---:|---:|---:|
| dev PC (AVX-512), WSL | 2e19 | 13.78 s | 12.07 s | -12.4% | -7.5% |
| dev PC (AVX-512), WSL | 1e20 | 34.92 s | 30.90 s | -11.5% | -7.4% |
| Mac 2015 (AVX2) | 2e19 | 52.72 s | 47.20 s | -10.5% | -6.8% |
| i5-1235U (AVX2), 12 threads | 2e19 | 20.97 s | 20.82 s | -0.7% | -0.5% |
| Mac 2010 (scalar) | 2e19 | 134.40 s | 132.48 s | -1.4% | -0.9% |

(Means of 2-3; the 1235U's first run, old at 18.4 s in its power burst, left out.) Why the
1235U barely moves is unmeasured (its 28 W limit; Golden Cove's divider). Below 2^64
nothing changes (the narrow walk was the only one). Checked as the growing segments, plus
`--int128` against primecount at 1e17-1e19 (the wide instantiation with narrow levels) for the
AVX-512, AVX2 and scalar forms, and `--int128` against the old binary on the fleet.

Native Windows, dev PC, 1e20, same alpha (mean of 2): D 30.47 s against primecount's 32.18 s,
total 55.68 s against 70.36 s: D 0.95x, total 0.79x (1.11x and 0.86x with the growing segments
alone, 1.19x and 0.89x before them).

### count past y = 2^31: the narrow walk with a base, and the reciprocals past 2^60 (kept, 2026-12-12)

The user's i5-13500 (20 threads, 62.6 GiB) at 60c7115 against primecount 9.1, one run each: 1e19
0.91x, 1e20 0.99x, 1e21 1.03x, 1e22 1.07x (695.9 s against 650.4 s), 1e23 1.15x (2998.8 s against
2613.3 s), from 1.73x at 1e23 with y capped. His Core Ultra 7 255HX (32 GiB, b517c00): 1e22 1.11x
(496.1 s against 445.6 s); 1e23 paged (below). Native Windows on the dev PC, 60c7115, by term
against `primecount -s`: 1e21 A+C 82.1 / 130.5 s, B 19.9 / 18.9, D 120.3 / 116.4, total 226 / 267
(0.85x); 1e22 A+C 375.3 / 545.6, B 91.1 / 70.2, D 515.9 / 438.2, total 994.8 / 1056.7 (0.94x).

The default alpha asks y above 2^31 - 1 from ~5e21 (2.87e9 at 1e22), and the narrow walk (n in 32
bits, `leaf_bits`, the gathering) needed y <= INT32_MAX: past it every level walked wide, one
divq per leaf. Now, past it, a leaf's n is stored as a 32-bit offset past nb0, the first number of
the lowest word the level's walk visits in the chunk (the words walked must span fewer than 2^32
numbers, else that walk is wide). `leaf_bits` takes N / p as a double and as its low 64 bits: the
remainder x - q d lies in (-d, 2d), exact from the low bits, so the levels with N / p >= 2^63 (p
< 108 at 1e21) walk narrow too. The base is chosen once per run (`phi_lmo<T, NBASE>`): below y =
2^31 the walk is the old one. N / p as a double is taken per walk; as a `HardLevel` field it cost
the Mac 2015 D +0.6% (47.17 -> 48.04 s with it, 47.74 s without, means of 3 at 2e19).

| machine | N, y | D before | D after | total |
|---|---|---:|---:|---:|
| Mac 2015 | 2e19, alpha 1620 (y = 4.40e9) | 413.5 s | 304.3 s (-26.4%) | 581.3 -> 471.9 s (-18.8%) |
| dev PC, native | 1e22, default (y = 2.87e9) | 515.9 s | 481.6 s (-6.7%) | 994.8 -> 970.1 s |

(One run each; 970.1 s is 0.92x primecount's 1056.7 s, with the index below.) pi checked against
primecount at both, and at 625..3e18 against the old binary in every form (`--int128`, `-t 1`).

The reciprocals (`Recips`): `sum_pi_quot` fell back to the divider when X >= 2^60 (`RECIP_BITS`),
i.e. for p < N / 2^60 (8674 at 1e22, 86736 at 1e23). Past 2^60 the same product overshoots n / p
by less than n / 2^s < 1, so the quotient is exact or one too large, and n - q p (wrapping) >= p
says which (`recip_quot<true>`). 16 M random n in [2^60, 2^64): 2,274,232 raw quotients one too
large, none wrong after. Below 2^60 nothing changes (Mac 2015 D 47.17 / 47.16 s at 2e19, 31.04 /
31.02 s at 1e19, HEAD / this).

### count: the count index at 10 bytes per 240 numbers (kept, 2026-12-12)

The count index held per 64-bit word of the bitmap the primes before it and the word itself (16
bytes per 240 numbers, 19.6 GiB at 1e23), copied from the base sieve's bitmap (both held at
startup). The server's 1e23 took over 30 GB (the user); the 255HX's 32 GiB paged. Now the bitmap
itself is moved in (the sieve reserves its sentinel word), with per word the primes before it
within its block of 1024 words in 16 bits and per block those before it: 10 bytes per 240
numbers, 12.3 GiB at 1e23. The hyperbola's sums (their reciprocals, 2.9 GiB at 1e23) now run
before D's candidate tiers are built (2.1 GiB): never held together. Measured at 1e22 (native,
peak working set / peak commit): 12.11 / 13.11 GiB -> 8.85 / 9.83 GiB. From the layouts, 1e23
goes from ~34 GiB to ~25 GiB (index 12.3, mu/lpf 7.3, primes 2.5, then the larger of the
reciprocals and the tiers).

pi(v) now reads two lines (the 16-bit count and the word) and a block count that stays cached.
Native, dev PC, 1e20, 5 rounds in alternating order: A+C +0.5%, B +0.4%, D +0.35%, total +0.05%,
the sieve step -0.17 s (no copy). Two rounds at 1e21 with the old binary always first had shown
A+C and B +2..+4.6%; B barely reads the index. Mac 2015, 2e19: the hyperbola's sums (timed) 3.13
-> 3.41 s, D +1.2% with the base walk; i5-1235U, 2e19: A+C +2.2%, D +0.6%, total +0.8%.

Tried and lost, all at 2e19 on the Mac 2015 (hyperbola's sums against 3.13 s) unless said: 7
words per 64-byte line after the count before the line (9.1 bytes, one line, up to 7 masked
popcounts per pi(v)): sums 9.65 s, D +18%, 1235U D +18%. 6 words per line after the count before
the line and, in 9-bit fields, before each word within it (10.7 bytes, one line, one popcount, a
division by 6 and a variable shift): sums 5.23 s, D +6.4%; 1235U A+C +11%, D +6.6%; dev PC 1e21
total +5.1%. The 10-byte index with its words prefetched 16 quotients ahead in the reciprocal
sums: sums 4.93 s, 1235U A+C +9%, D +3%. The sums are bound by the instructions per pi(v), not by
its misses: whatever is added per read costs in proportion.

At 1e21 (native, the current tree, one run each) alpha 143 (y = 1.43e9) against the default 110:
B 20.5 -> 15.2 s, A+C and D level (85.4, 121.2 s), total 226.0 s against 226.1-232.2; alpha 176:
B 12.9 s, A+C 91.1 s, total 232.2 s. primecount's y is 1.4-1.6x ours at 1e21-1e22.

### count: alpha at 1e22, flat from 133 to 213 (measured, 2026-12-13)

Native, dev PC, 12 threads, the tree of the two entries above, one run each, against the default
133.1 (`alpha_gourdon`); peak commit per run (`--` not sampled):

| alpha | y | A+C | B | D | total | peak commit |
|---:|---:|---:|---:|---:|---:|---:|
| 100 | 2.15e9 | 360.2 s | 113.9 s | 483.2 s | 965.5 s | 7.9 GiB |
| 133.1 | 2.87e9 | 363.6 s | 90.0 s | 471.2 s | 934.4 s | 9.8 GiB |
| 160 | 3.45e9 | 376.9 s | 73.8 s | 471.7 s | 933.4 s | 10.4 GiB |
| 165 | 3.55e9 | 377.4 s | 71.3 s | 469.9 s | 929.8 s | -- |
| 173 | 3.73e9 | 379.1 s | 68.2 s | 462.7 s | 921.6 s | 10.8 GiB |
| 180 | 3.88e9 | 385.4 s | 65.3 s | 461.6 s | 924.3 s | 11.0 GiB |
| 190 | 4.09e9 | 387.8 s | 61.5 s | 464.6 s | 926.3 s | 11.2 GiB |
| 213 | 4.59e9 | 398.2 s | 54.9 s | 473.3 s | 939.7 s | 11.9 GiB |
| 250 | 5.39e9 | 420.4 s | 46.6 s | 484.0 s | 965.9 s | 12.8 GiB |

The total stays within 2% from 133 to 213, lowest at 165-190 (-0.5..-1.4%); 100 and 250 are
+3.3% / +3.4%. The same binary at the default gave 970.1 s earlier the same day, so one run's spread is
larger than the low: the default is kept. A larger y moves time from B to A+C, D has a shallow
low at 173-180 (-2%), and the peak grows ~1 GiB per +40 of alpha, which counts at 1e23 on a
32 GiB machine. At primecount's y (alpha 213 against its 207.6; primecount 9.1 native, its
default): A+C 398.2 / 545.6 s (0.73x), B 54.9 / 70.2 s (0.78x), D 473.3 / 438.2 s (1.08x). B's
1.33x at the default was the cut, not the code; D is the term behind.

### D's hyperbola: the sums by a falling pi, the events by the segment's word counts (kept, 2026-12-13)

First whether it pays at all: native, dev PC, 1e22, D alone, `LMO_HYPERBOLA=0` 614.2 s against
487.9 s with it. Its sums before the workers (2 pi(X / n) + pi(X / (n q)) over the primes n in (G,
H]) read pi at quotients that only fall: `PiDown` keeps the count index's word under the current v
and its count, so a read within it is one mask from a table of 240 (`W240`) and one popcount;
`Counter::upto`'s division, its table and the block count come with a new word only
(`LMO_HYP_DESC_SET`). Timed alone at 1e22: 55.3 -> 38.3 s. The events (`LMO_HYP_EV_SET`): per visit
the set bits before each word of the segment once (`pw`), so an event's Phi is one popcount; pi(t)
from the index's word of the same wheel index; t / q by q's reciprocal; pi(isqrt t) from up to
four prime squares when the visit's t span few of them, else `isqrt52` (a double square root,
corrected by one each way) and the index. D alone at 1e22, alternating, two rounds each: 444.1 /
414.0 s against 459.0 / 444.9 s, -5% on the means (429 against 452 s), D equal; the same binary
spreads up to 10% from run to run there. `isqrt52` and the prime squares on their own, WSL perf
stat at 1e20, D alone, 3 rounds: cycles -1.0%, instructions -0.6%. Tried and lost on the same
A/B: the counter blocks at 32 words (+0.2% cycles, +1.8% instructions) and 16 (+2.3%, +7.0%).

### D at 1e21: where the cycles go (measured, 2026-12-13)

WSL perf, cycles:u, D alone (alpha 215), the samples by count.cpp line: the leaves' counting
(`vstep`, `lv_count`, the per-leaf loop) ~37%, the crossing-off ~14%, the hyperbola's sums ~10%
and its events ~9% (the square root 2.2%), `leaf_bits` ~8%, the gathering ~7%, `mu_lpf_table` ~3%.
perf stat at 1e20: 0.39 branch misses per leaf (~7% of the cycles), ~150 instructions per leaf at
an IPC of 1.58 per thread: D is bound by its instructions, not by mispredicts.

### D's batches: A[l] once per batch, exact for any N / y (kept, 2026-12-13)

A batch (up to 127 leaves) added each leaf's signed phi = A[l] (the chunk's segments before) plus
its count, mod 2^64: exact while 127 terms below N / y stay below 2^63, false past N / y ~ 7e16
(~1e27 with the default alpha). Now the counts within the chunk (below 2^23) add up signed, and
A[l] comes once per batch times the batch's sign sum, nb + 2 gn with gn the sum of the leaves'
negative masks: one add per leaf where the sign count `G[l]` needs took an xor, a subtract and an
add. WSL perf stat, 1e20, D alone, 4 rounds alternating: cycles 1.3895e12 -> 1.3548e12 (-2.5%),
instructions 2.1950e12 -> 2.1344e12 (-2.8%), D equal in all 8.

### count up to 2^104: the 64-bit walls, and the count index by windows past max(y, N^(3/8)) (kept, 2026-12-13)

The ceiling was 10^24, set on the reasoning that every quotient N / x stays below 2^64. An audit
of every division of N (and the sums it feeds) found that false well before: divq faults from
1.42e23 (A's primes with a leaf in an A + C segment, N / high / high and isqrt(N / low)), from
6.4e23 (C's X = N / p at the default alpha, 1.3e23 at y = sqrt(N)), at 4.9e25 (`list_to` and A's
X), at 1.15e27 and 7.9e28 (Sigma's N / (p y) and N / p^2); C1's 64-bit sum wraps from ~7e28; N / y
(B's sieve range, D's v) must stay within the sieve's `MAX_LIMIT` (alpha 1 passes it at 7.9e28);
and D's batches (entry above) from ~1e27. All fixed: A + C keeps X in 128 bits and, where it
passes 2^64, reads pi(X / p_j) by `div_fp` (a double division corrected by one, exact for
quotients below 2^52) from the segment's pair table or the index; C1 adds in T; the segment's A
range, `list_to` and Sigma divide in 128 bits or by (N / y) / p, with no product p y or p^2; y is
raised past N / MAX_LIMIT. The ceiling is now 2^104 - 1 (~2.0e31), where A + C's quotients (up
to sqrt(N)) reach 2^52. `AC_WIDE_BITS_SET=40` sends A + C down the wide path from X = 2^40, to
test it at small N.

The count index (10 bytes per 240 numbers) up to sqrt(N) would be 41.7 TB at 1e30, most of the
memory. Gourdon reads pi from it past max(y, N^(3/8)) (`list_to`, where the primes listed end)
only in A + C's segments, in B's checkpoints and walk, and at sqrt(N); so its index now stops at
`list_to` or 2^30 (45 MiB, `PI_INDEX_MIN_SET`), whichever is larger, and past it (from N ~
1.15e18): A + C runs its segments in windows of the index sieved as it goes
(`PiWindow`, 2^24 words, ~4e9 numbers, by the base sieve's own range function
`sieve_bitmap_range`), one parallel step per window, with the C1 leaves and the segments below
the window in the first; B takes its chunks' first pi from one sweep of windows (`pi_points`),
and each chunk walks its primes down from blocks sieved below the current word (8 words per
crossing-off prime, 2^15 to 2^23); pi(sqrt(N)) comes from one sweep. The other modes and the
self-tests keep the whole index. `PI_WINDOW_WORDS_SET` forces small windows and
`COUNT_CHECK_UPTO=1` makes every pi read past the index throw: with windows of 1024 words from
480 on, the check on and the wide path from 2^40, pi(N) exact from 7e5 to 1e20 (`--alpha` 3, 20,
900, `--int128`, `-t 1`), and `make test`. They found a read past the index (C's reflected range
read pi(X / hi) even when empty, c0 = hi, harmless with the whole index) and, below N ~ 1e6, a
first window starting at 0, whose segment needs `upto`'s own count of 2, 3 and 5: hence the floor.

Native, dev PC, 12 threads, 1e22, 60c7115 against the tree with all of the above (A + C still
with a barrier per window), two runs each in ABBA order, peak memory sampled every 2 s:

| | 60c7115 | this tree | |
|---|---:|---:|---:|
| sieve + index | 6.82 s | 4.25 s | -38% |
| A+C | 372.3 s | 399.2 s | +7.2% |
| B | 92.4 s | 99.4 s | +7.6% |
| D | 514.8 s | 421.5 s | -18.1% |
| total | 991.8 s | 930.0 s | -6.2% |
| peak working set / commit | 12.12 / 13.11 GiB | 5.08 / 6.06 GiB | -54% commit |

The windows themselves cost little: at 1e21, the same tree with the index up to sqrt(N)
(`PI_INDEX_MIN_SET` past it) against the windows, ABBA: A+C 86.97 / 86.96 s, B 21.43 / 22.00 s
(+2.7%), total 220.0 / 218.6 s, peak commit 3.25 / 2.07 GiB. Timed by phase there: A + C's first
step (the C1 leaves and the segments on the index, v < 1.1e9) is 76.1 of its 87 s, the 8 windows
10.6 s, their sieving 0.93 s, the threads idle at the barriers 0.03 thread-s; B's pi_points 0.98
s, its walk's blocks 6.6 thread-s. A + C now runs without barriers (two window buffers; the worker
that takes a window's first segment sieves the next one on all threads while the rest go on):
same results, `make test` and the window checks pass. Sieved on one thread instead, the windows
fell behind at 1e22 (WSL, timed: 25 windows, 19.3 s of sieving, the others waiting 32.8
thread-s; on all threads 6.3 s and 0.6 thread-s, A + C 388.4 -> 380.3 s, one run each; at 1e21
7.7 -> 0.1 thread-s).

The +7% of A + C against 60c7115 was not the windows. The same work (reads, leaves, segments and
the sum equal at 1e20 and 1e21) took +2.6% instructions:u and +2.8% cycles:u at 1e21 (WSL, A + C
only, 4 rounds ABBA, against the tree before this entry), all of it in A + C's segment loop (+18%
of its instructions by `perf record`; `sum_pi_pairs`, 90% of them, unchanged): `sum_pi_quot_fp`
and `sum_pi_pairs_fp`, inlined into the loop, worsened the narrow path's code. Out of line
(`noinline`, not `cold`: past ~6e23 they are the path): +0.8% instructions and +1.3% cycles at
1e21; at 1e22 +0.85% / +1.1%, and +3.2% wall (2 rounds ABBA; most of the wall's rest was the
windows' sieving, ~19 thread-s, and the waits above). A 16-byte span per C prime, so that a
segment's scan skips the 144-byte Prime of the C primes with no leaf in it, did nothing (-0.2%
cycles): dropped.

At 1e30 (alpha 397, y = 3.97e12) the peak is now the y-sized tables: the mu/lpf table 4.2 TB,
the primes listed 1.1 TB, D's tiers and A + C's reciprocals (not held together) 1-2 TB, the index
up to y 0.17 TB: ~7-8 TB, against ~48 TB with the whole index. The time, by the measured x4.3 per
decade from 1e22 to 1e23 on the server (2999 s at 1e23): ~8e7 s, ~2.6 years. Past ~1.2e24 every
D level has N / q >= 2^64, so the hyperbola (-20% of D at 1e22) is off there; its reads (t <= y)
would take `div_fp` the same way. (The 24-bit mu/lpf table, below, takes the table to 3.2 TB and
the peak to ~6 TB; the hyperbola past 2^64 came on 2026-12-14, below.)

### count's mu/lpf table: pi(lpf) in 24 bits (kept, 2026-12-13)

The table held mu(n) lpf(n) in an `int32_t` per n coprime to 30 up to y: 1.07 bytes per number,
the largest y-sized table (11.4 GiB of the ~19 GiB at 3e23, 4.2 of ~7-8 TB at 1e30). primecount
9.1 keeps 2 pi(lpf) + the sign in 16 bits per n coprime to 2310 (0.42 bytes per number): its
readers only compare lpf(n) with a level's prime, so the prime's index does as well, and the
primes n get a mark instead of their index. 16 bits hold pi(sqrt(y)) only up to y < 1.49e11
(~2e26 with our alpha; primecount lowers alpha by 30% past it, else 32-bit entries); 1e30 needs
19 bits. Here: mu(n) min(pi(lpf(n)), 2^23 - 1) in 3 bytes, still per n coprime to 30 (0.8 bytes
per number, -25%), one layout for every N up to 2^104. Every reader (LMO's ordinary and easy
leaves, the levels' hyperbola bound and tiers, D's walk, Phi0) compares with pi(p) of its level,
p < N^(1/4), and pi(N^(1/4)) < 4e6 there, so the cap never decides (the levels check it). The
primes n keep their exact index (the builder counts them from pi(lo - 1) through each block),
since some readers meet primes n <= p (LMO's ordinary leaves at p_6, Phi0 at p_k). D's vector
loads take 64 or 32 bytes and spread each 128-bit lane's 12 to 4 x 4 bytes (`permutexvar` and
`shuffle_epi8`, the sign by a shift pair); the table is padded by 256 bytes for them.

WSL, dev PC, 12 threads, 1e22, D only (`ERA_D_ONLY`), the old table against the new, 2 rounds
ABBA: D 426.6 / 428.1 s (+0.4%), cycles:u 20.87 / 20.78e12 (-0.4%), instructions:u +1.0% (the
unpacking), the table built in 4.18 / 4.27 s, peak RSS 5217 / 4488 MiB (-14%). D equal in all
four. Checked: `make test`, and D's AVX-512, AVX2 (`NO_VPOPCNT`) and scalar (`NO_AVX2_D`) forms
at 704970-1e20 with --int128, --alpha 3 / 900, -t 1 and --lmo, plus the cap lowered to 2047
(`LM_CAP_SET`, below pi(y) and above pi(N^(1/4)) at 1e10-1e16), so that saturated entries are
read: 83 of 83. The wheel of 2310 was left open here, needing every reader to want lpf(n) > 11,
which Gourdon at small N (p_k = 5, 7) does not; it is the entry below.

### The leaf wheel on 2310: a fifth of the mu/lpf table was unreadable (kept, 2026-12-19)

The table's entries are indexed by the numbers coprime to 30, and 22.08% of them -- those
divisible by 7 or 11, 1 - (6/7)(10/11) = 17/77 -- can never be read. Every reader discards the
entries whose |e| = pi(lpf(n)) is at most its level's index: Phi0 at k = min(pi(N^(1/4)), 8),
D at the levels past k, LMO's ordinary leaves at TINY = 6. So an entry with lpf in {7, 11},
whose |e| is 4 or 5, is read by nobody once k >= 5, and k >= 5 holds from N = 11^4 = 14641 --
below which count already falls back to LMO, whose leaves start past p_6 = 13 either way. The
bound is not an estimate: it is read off the discard test at each of the readers.

So the leaf machinery got an index space of its own, the numbers coprime to LM_MOD = the first
LM_B primes' product, with LM_B = 5 (mod 2310) the default and 3 (mod 30) still buildable. It
is deliberately not the sieve's: the count index and D's segment bitmap are sieved and stay on
30, since Counter::upto's within-word mask would otherwise go from 240 entries to 15 x 308 and
leave L1. The two uses of wheel_k were separated accordingly -- eight readers plus the builder
moved to lm_k/lm_number, the six segment-bit computations did not. GOURDON_MIN became
p_(LM_B)^4, so the fallback and the wheel move together (625 at mod 30, 14641 at mod 2310).

D's walk down the words survives because it reconstructs a leaf's n from a word-relative offset
table, not a gather: 64 indices and a turn of LM_SIZE realign only every LM_PHASES words (1 at
mod 30, 3 at 210, 15 at 2310), so the offsets are held per phase, the phase is picked once per
word, and at one phase the load stays hoisted out of the word loop as before. They are 32 bits
wide rather than the 16 they need, so the vector walks load a phase's row straight into their
lanes with no widening (and no dependence on AVX-512BW): 256 bytes live per word. The tier
bitmaps needed no change at all, being indexed purely by the table's own space.

Measured on the dev PC (i5-11400F, 12 threads, WSL), ERA_MEM=1 at 1e20, alpha 89:

| structure | mod 30 | mod 2310 |
| --- | --- | --- |
| mu/lpf table | 0.800 B/y | 0.623 B/y |
| candidate tiers | 0.100 B/y | 0.078 B/y |
| everything else | unchanged | unchanged |

0.6234 B/y was what 480/2310 against 8/30 predicted, to the digit, and the tiers followed the
table's entry count as they must. Peak RSS at 1e20 fell from 847.6 to 778.3 MiB (-8.2%: at that
N the index windows' fixed 0.313 GiB still dominates). Time did not move -- eight runs ABBA at
1e20 gave 53.07 s against 53.24 s, pi correct in all eight -- and D alone at 1e21, the term the
walk belongs to, came out 0.78% fewer instructions and 0.85% fewer cycles for 2310, the 22%
fewer words to walk paying for the per-phase reload. The wall clock there drifted 5% across the
session and said nothing. The whole count suite passes at both wheels (10 cases x 9 variants,
terms equal, B/Phi0/Sigma = primecount's), as do N = 14640 and 14641 across the fallback.

Against the 1.269 B/y total the table model gives 1.0703 (-15.66%), i.e. 1e25 at alpha 215.6
from 54.90 to 46.30 GiB and 1e26 at alpha 130 from 71.31 to 60.15 -- the first time 1e26 fits
the server's 62.6 GiB.

### Mod 30030 as well: the AVX2 walk's offset rows leave L1 (tried, reverted, 2026-12-19)

LM_B = 6 (mod 30030, 5760 residues per turn, from N = 13^4 = 28561 -- TINY = 6 is the ceiling,
since LMO's leaves start past p_6 = 13) takes the table to 0.5754 B/y and the tiers to 0.072, both
as predicted, for a total of 1.0223 B/y: 1e25 46.30 -> 44.22 GiB, 1e26 at alpha 130 60.15 ->
57.45. It passes the whole suite (10 cases x 9 variants, terms equal), and N = 28560 / 28561
agree across the fallback at pi = 3107.

The L1 doubt was concrete: its constexpr tables go to 118 KiB (46 of word offsets, 72 of
residues) against 48 KiB of L1d here, and mod 30030 had already cost 4-7% on this fleet for the
sparse multipliers, for leaving L1
([entry](#sparse-tier-mod-30030-multiplier-wheel-tried-reverted-2026-10-11)). Measured on D alone, where the
walk lives:

| D only | i5-11400F, 1e21 | i5-1235U E-cores, 1e20 | i5-1235U P-cores |
| --- | --- | --- | --- |
| instructions | -0.44% | -0.62% | -0.50% |
| cycles | **-1.16%** | **-0.29%** | **+0.16%** |
| L1d load misses | +1.73% | (no such event on atom) | +1.53% |

On those two the misses rise 1.5-1.7% and nowhere get paid for. The Macs say otherwise, and
they are the reason this is not kept. D alone at 1e19, five runs a wheel on mac2015 and two on
mac2010:

| D only, 1e19 | i7-4770HQ (2015) | i7-620M (2010) |
| --- | --- | --- |
| instructions | +2.31% / +2.40% | -0.06% |
| cycles | **+2.52% / +2.67%** | -0.06% |
| L1d load misses | **+7.99% / +8.04%** | +1.71% |
| L1d miss rate | 11.00 -> 11.63%, 11.38 -> 12.02% | 8.37 -> 8.52% |

The two figures per cell are two modes, not noise: on mac2015 each binary's instruction count
settles on one of two levels three percent apart, run to run, which is D's segmentation varying
(seen before at 1e24). Both wheels do it, so the runs have to be paired by mode -- averaged
blindly, the pairing flips the sign. Within each mode the answer is the same, which is what makes
it believable. mac2010's counts repeat to nine figures, having fewer threads to split over.

The loser is not "32 KiB of L1d": mac2010 has 32 KiB too and does not move. It is the **AVX2
vector walk**, and mac2015 is the only machine in the fleet that compiles it -- the gate takes
AVX-512DQ first and AVX2 only when AVXVNNI is absent, so the 11400F walks by AVX-512, the 1235U
(which has AVXVNNI) and the 620M (no AVX2) walk scalar. That walk reloads 8 vectors of 32 bytes
per word out of LM_W64.up, a table that goes from 3.8 KiB at 15 phases to 23 KiB at 90; the
AVX-512 walk reloads 4 of 64 bytes from a table of the same size but has 48 KiB of L1d to put it
in, and the scalar walk reads one offset per leaf and does not care. So the 2.5% is paid by one
kernel on one cache size, and the 4.5% of total RAM it buys does not cover it.

This is also the third time dev + 1235U agreed and a Mac disagreed (the write-combining store
path is the other,
[entry](#sparse-tier-the-rings-pushes-through-write-combining-lines-and-non-temporal-stores-tried-reverted-2026-11-25)).
LM_B_SET = 6 stays buildable and correct; the default stays at 5. Not retried without either a
per-kernel wheel (the layout would differ by kernel, for 4.5% of RAM) or the AVX2 walk learning
to rebuild its offsets instead of loading them. Unmeasured: the server, whose walk is AVX-512
like the dev PC's, so it is expected to gain and was not the question.

### Where count's memory is, by N, and the index windows' floor, 2^24 -> 2^22 (kept, 2026-12-19)

ERA_MEM=1 on the dev PC, 12 threads, the mod-2310 wheel. Every structure scales with y except
the index windows and the count index, which are flat, so the picture turns over between the two:

| | 1e20 (0.808 GiB) | 1e21 (1.462 GiB) |
| --- | ---: | ---: |
| mu/lpf table | 29.7% | 43.7% |
| index windows | **38.7%** | 21.4% |
| A + C's primes | 8.7% | 9.6% |
| prime list | 7.9% | 8.8% |
| reciprocals | 5.9% | 7.9% |
| candidate tiers | 3.7% | 5.5% |
| count index | 5.2% | 2.9% |

The windows are 320 MiB whatever N is, from two buffers of pi_window_words() = max(2^24, 2
threads base_window_bytes(sqrt N) / 8) words at 10 bytes a word. The floor is what binds, and by a
long way: par is 0.4M words at 1e20 against the floor's 16.8M, and it only overtakes it at 1e26
(20 threads) or 1e27 (12), so the floor sets the window at every N this is run at today.

Lowering it to 2^22 measured, ABBA, pi right in every run:

| | peak | time |
| --- | ---: | ---: |
| 1e17, 1e18, 1e19 | identical to 0.2 MiB | identical |
| 1e20, floor 2^24 | 778.0 MiB | 53.5 s |
| 1e20, floor 2^22 | **545.1 MiB** | 53.5 s |
| 1e21, floor 2^24 | 1.33 GiB | 223.1 s |
| 1e21, floor 2^22 | 1.26 GiB | 220.1 s |

So -233 MiB at 1e20 and -72 MiB at 1e21, for no time; the 1e21 figure reproduces an earlier
measurement on the mod-30 build to 0.3 MiB, so it is the shape of the thing and not noise. Below
1e20 nothing moves at all: the allocation is the same 320 MiB, but a range that fits in less than
one window only ever touches part of it, so it never becomes resident. That also disposes of the
puzzle this left open before -- the saving is not the allocation, it is how much of the allocation
is resident at the peak, and that is 271 MiB of the 320 at 1e20 but only 185 at 1e21. Why it falls
with N is not explained here.

Worth it for the mid range on its own terms: 545.1 MiB at 1e20 is within 1 MiB of primecount's
546.1 on the server, i.e. the 1.44x of the BENCHMARK table becomes 1.00x. It is not a lever for
the target sizes -- 320 MiB is 0.7% of 1e25's 46.3 GiB.

Lowered to 2^22 the same day, once the floor's reason was looked for and found not to exist. What
a window has to be big enough for is the two overlaps it is there to hide: the `threads` threads
that sieve one fill (par) and the worker filling window k + 1 keeping ahead of the others
consuming window k's segments. Neither binds anywhere near 2^24 -- a window of 2^22 words still
holds 8,192 segments of AC_SEG_WORDS, and par is 0.4M words at 1e20 -- so what the old floor was
doing was holding 320 MiB of buffer over a range that comes to 400 MiB at 1e20, which is not
streaming a range, it is keeping it in two pieces. Measured again at the narrow entry width, ABBA
at 1e20 on the 4770HQ (8 threads), pi right in all four runs:

| floor | peak | wall |
| --- | ---: | ---: |
| 2^24 | 733 MiB, 733 MiB | 188 s, 189 s |
| 2^22 | **499 MiB, 482 MiB** | 188 s, 188 s |

A third of the peak for no time. The two wide runs agree to the MiB and the two narrow ones differ
by 17, and that difference is the result itself: the peak stops being a fixed allocation and
becomes whichever phase happens to hold the most, which is also why 2^21 took nothing further.
Where many windows would eventually cost is where the floor stops applying anyway, par passing it
at 1e26 on 20 threads and 1e27 on 12.

Confirmed on the server (i5-13500, 20 threads, Debian, exact VmHWM) by a BENCHMARK round before and
after, which also reproduces the figures measured by forcing the window: 1e20 745.0 -> 513.6 MiB
(-231.4, against the -233 forced) and 1e21 1.24 -> 1.17 GiB (-72 MiB, the same -72), for 40.770 s
against 40.447 and 164.501 against 164.060, i.e. nothing. With that, no row of the count table uses
more memory than primecount any more -- the RAM ratios run 0.71, 0.82, 1.00, 0.95 and 0.99 where
1e20 stood at 1.36 -- while the time ratios stay 0.89 to 0.96. test_count.sh passes at the new floor on the seven variants
that machine builds over ten cases, `small` among them, which lowers the window threshold to 480
numbers so the windowed path runs at small N; on that machine primecount's y did not match
count's, so the terms were checked across variants and not against primecount.

Done next, for the sizes that matter: the entries' width, which is the entry below. Still
unexamined: A + C's primes and the reciprocals, 17.5% together at 1e21 and growing with y.

### The mu/lpf table at 20 bits: two planes, a sixth off the table for 0.77% of D (kept, 2026-12-19)

Twenty-four bits an entry was right for a table indexed to 2^104, and five bits too many for any N
that will be run. A reader never wants pi(lpf(n)) itself; it only has to tell it from pi(p) of its
own level, and every level's p is below N^(1/4), so the width has to resolve pi(N^(1/4)) and no
more: 2.7e4 at 1e22, 1.3e5 at 1e25, 2.3e5 at 1e26, 2.0e6 at 1e30. Eighteen bits and a sign carry
1e26; nineteen and a sign carry 3.5e27, a hundred times past the largest count anyone has run. Two
bytes would reach only ~2.2e22, so 20 bits -- 2.5 bytes an entry -- is the width, a sixth off a
table that is 58% of the peak at 1e25.

What 2.5 bytes costs is not arithmetic but the layout, and that is the walk's business: it breaks
both "entry k at 3k" and the two vector unpackers. The table therefore splits in two planes, the
low 16 bits of every entry and then a nibble each, both byte-addressable. Unpacking 16 entries is
then ten vector operations where three bytes took four: widen the low halves, double each nibble
byte so two lanes share it, shift the odd lanes' nibble down, mask it, raise it 16 and recompose,
then shift the sign in from bit 19. The builder's blocks start on even entries and cover an even
count of them, so a nibble byte is never shared between threads and never read before it is
written: the even entry writes the byte, the odd one adds to it.

The table on the dev PC at 1e20 falls from 0.623 to 0.519 bytes a number -- exactly 2.5/3, so
nothing was lost to padding -- and the peak from 777.8 to 736.8 MiB, -5.27%, which is the sixth
off a table that is 31.6% of the peak there and no more. The gain is up top, where the table is
most of the peak: -9.7% of the total at 1e25 and 1e26, 60.15 to 54.31 GiB at 1e26 (projection: the
factor is measured here, its share at 1e25 on the server).

What it costs, D alone at 1e21 on the dev PC, two rounds that agree to the fifth decimal in
instructions: +1.23% instructions for +0.77% cycles, and -1.19% L1d misses, since the walk reads
the whole table and a sixth less of it fits better. Less than the instruction count suggests,
because the unpack is amortised over a division and a count per surviving leaf. The run at 1e20
cannot see it: 52.44 / 54.01 / 51.97 / 52.00 s in ABBA order, 2.03 s of spread within the narrow
pair against 0.44 within the wide one, so the first narrow run is a start-up and not a cost. With D
at 43-50% of a run, +0.77% of D is +0.4% of the whole.

Default since this entry (LM_BITS_SET=20; 24 still builds and is byte-strided as before). The
narrow build cannot answer wrongly past its reach, only refuse: the level guard already threw when
a level passed the table's cap, and with the cap at 2^19 - 1 that is N above ~3.5e27. Checked by
lowering the cap on purpose (LM_CAP_SET=16, which moves the wall down to N ~ 7.9e6) and confirming
it aborts rather than counting. 1e30 will want 24 bits, or a width chosen from N: both layouts are
compiled from one source today, but the choice is at build time, since a runtime one would double
the hottest kernel.

### D per CPU on the hybrids: the P-cores' segments up to 256 KiB and the walk by vectors, the E-cores' 32 KiB without it (kept, 2026-12-14)

The hybrids kept D's segments at 32 KiB on every core, since four E-cores sieving segments out
of L1 saturate their shared L2 ([entry](#ds-segments-grow-along-the-sieve-up-to-a-quarter-of-the-l2-32-kib-where-cores-share-an-l2-kept-2026-12-12)).
On the server (i5-13500, 6 P-cores and 8 E-cores, 20 threads, one run each) larger segments for
every core won from 1e21: D -0.7% (up to 64 KiB) and -2.7% (128) at 1e21, mean of 2; at 1e22,
with the AVX2 walk too, -8.6% (128) and -9.7% (256), D 388.9 -> 351.1 s against primecount's
356.3 at the same y. The gain grows with N: each segment pays a setup per level, and the levels
grow with y. On the i5-1235U (2 P-cores, 8 E-cores, 12 threads, native, mean of 2 rounds in
reverse order) they lost at 1e18 and still at 1e20:

| D against 32 KiB everywhere | 1e18 (3.34 s) | 1e20 (49.05 s) |
|---|---:|---:|
| the walk (`LMO_VWALK_SET=1`) | +1.6% | +0.1% |
| up to 128 KiB everywhere | +8.7% | +6.5% |
| up to 256 KiB everywhere | +8.8% | +6.3% |
| the walk, up to 256 KiB everywhere | +11.6% | +7.8% |
| **per CPU: 256 KiB on the P-cores, 32 on the E-cores** | **-2.4%** | **-3.5%** |
| per CPU, the walk | 0.0% | -1.6% |

So each logical CPU gets its own cap: a quarter of its L2 as a power of 2 from 32 to 256 KiB
(was up to 128), 32 where its L2 has more logical CPUs on it than its L1d. A chunk's segments
grow up to the cap of the CPU that takes it (`sched_getcpu`, `GetCurrentProcessorNumberEx`,
once per chunk; a smaller power of 2 still divides the chunk); the buffers take the largest cap.
Machines without E-core clusters change only where a quarter of the L2 passes 128 KiB (the
server's P-cores: 320 KiB). Total at 1e20 on the 1235U 88.11 -> 86.42 s. Checked: `make test`.

The server at 1e22, one run each (D / total): 32 KiB everywhere 387.3 / 708.1 s; 256 everywhere
with the walk 359.3 / 683.9 (-7.2% D; 351.1 in the run above); per CPU 367.4 / 701.1 (-5.1%); per
CPU with the walk 353.8 / 675.2 (-8.7%). π exact in all four. Per CPU beats 256 everywhere there
too; the walk is -3.7% on top of it on the server and +2.0% on the 1235U (1e20), as on their
cores alone (a Golden Cove P-core -8.3%, a Gracemont E-core +3.2%).

So the walk is chosen per CPU as well: with AVX2 and AVX-VNNI (the hybrids) `LMO_VWALK_SET`
defaults to 2, D's segment loop is a template on the walk built both ways, and a chunk walks by
vectors when its CPU has an L2 of its own (the same lookup as its cap). AVX-512 keeps the walk
everywhere, the other AVX2 chips (Haswell to Comet Lake) and the scalar builds keep it off. The
1235U, D, mean of 2 rounds in reverse order:

| D | 1e18 | 1e20 |
|---|---:|---:|
| per-CPU segments, no walk | 3.273 s | 47.24 s |
| per-CPU segments, the walk per CPU | 3.238 s (-1.1%) | 47.15 s (-0.2%) |
| per-CPU segments, the walk everywhere | 3.330 s (+1.7%) | 48.08 s (+1.8%) |

Checked: `make test`; on the dev PC the AVX-512, AVX2 and AVX2-with-walk builds at 704970-1e20
(63 of 63); on the 1235U, where both forms run, 704970-1e19 with -t 1 / 3, --alpha 3, --int128,
--lmo and --seg 64 (48 of 48).

### D's hyperbola past N / q = 2^64: its quotients by div_fp (kept, 2026-12-14)

The server at 1e24 (17e2d6e, one run) was 1.38x primecount, 14890.3 / 10818.9 s, against
1.13-1.15x at 1e23. The hyperbola was off at the levels with X = N / q past 2^64, q below
N / 2^64: 5,421 at 1e23, 54,210 at 1e24. Its levels are the q in (~y^(1/3), N^(1/5)], so at 1e23
it lost ~417 of ~3,880 (the 3,467 the server printed), the heaviest, and at 1e24 ~5,100 of
~5,900. A + C's wide path (`div_fp` per quotient past N / p = 2^64) was not it. The dev PC (WSL)
at 1e21, mean of 2 rounds in reverse order, each wall forced from 2^56 (the hyperbola then on
208 of 1,674 levels, as at 1e24):

| 1e21 | A+C | D | total |
|---|---:|---:|---:|
| as it was | 86.6 s | 107.7 s | 219.3 s |
| A+C's wide path from 2^56 | 85.2 s | 105.4 s | 215.2 s |
| no hyperbola from 2^56 | 86.6 s | 145.6 s (+35%) | 256.7 s (+17%) |

Only X itself passes 2^64: every quotient the hyperbola reads, X / n for n in (G, U] and the
events' X / (r s), is below U <= y. So the level takes H = isqrt(X) and G = X / U in N's type;
the sums 2 pi(X / p_j) + pi(X / (q p_j)) take X / p_j by `div_fp` and X / (q p_j) =
(X / p_j) / q by q's reciprocal; the events divide X by r s (below H < 2^52) by `div_fp`; and
X / r^2 is in N's type. The reciprocals stay sized by the levels below 2^64: taking them to every
level would add ~6 GB at 1e24. `LMO_HYP_WIDE_BITS_SET` takes the wide path from fewer bits, to
test it at small N.

On the dev PC, the wide path forced on every level (from 2^53 at 1e20, 2^56 at 1e21) against
the narrow one:

| D, one run each | 1e20 | 1e21 |
|---|---:|---:|
| narrow | 27.44 s | 105.60 s |
| wide | 28.53 s (+4.0%) | 109.65 s (+3.8%) |

By perf (cycles:u, 1e20) the sums are what costs: 6.1% of the cycles wide against 3.9% narrow,
the rest unchanged. Two quotients by `div_fp` were 8.1%, the same with 1 / p_j shared by both;
the events' divide by r s, instead of X / r once per r, changed nothing. (A second round at 1e21
ran 6-8% slower on all three builds, from the desktop, and is left out.) The narrow path is unchanged
(D at 1e21 105.3 against 105.7 s). Expected at 1e24: D back by about a fifth.

The server at 1e23, 20 threads, one run each, back to back: a6a90f2 (from `git archive`) against
dc38e7b, the wide path's commit. pi correct on both.

| 1e23 | a6a90f2 | dc38e7b |
|---|---:|---:|
| hyperbola levels | 3,467 | 3,888 |
| its primes / events | 208.1e9 / 36.2e9 | 233.5e9 / 49.5e9 |
| D's segments | 5,256,193 | 5,141,347 |
| A+C | 1132.0 s | 1134.3 s |
| D | 1471.8 s | 1439.6 s (-2.2%) |
| total | 2945.2 s (1.09x) | 2911.5 s (1.08x) |

The ratios are against primecount's 2695.3 s from the f0bae90 round, where count was 3100.3 s
(1.15x, D 1617.1 s): a6a90f2's D per CPU took 9% off D there, and the 421 levels back another 2.2%.

Checked: `make test`; on the dev PC, native, the wide path from 2^40 in the AVX-512 and AVX2 builds
and with the events by E(t) (`LMO_HYP_EV_SET=0`), 704970-1e20 with --int128, --alpha 3 / 900 and
-t 1 (133 of 133).

### count term by term: 9 builds, every size threshold lowered (kept, 2026-12-14)

The 1e24 error above (open threads) passed `make test`, which checks pi(N) only, up to 1e15, on
the default build. `make test-count` (scripts/test_count.sh) builds count 9 ways and runs every
case on all of them:

- default; no walk by vectors; AVX2 only; AVX2 with the walk (as on the hybrids' P-cores); scalar;
  no hyperbola; the other kernels (events by E(t), the pre-pass by quotients, leaves by divq);
- "hybrid": D as on the i5-13500, whose runs each mix segment sizes their own way (a chunk takes
  its CPU's: 256 KiB with the AVX2 walk on a P-core, 32 KiB without it on an E-core cluster): a
  hook (`LMO_SEG_MIX_SET`) gives the odd chunks the E-core's, wherever they run, with AVX2 and
  the leaves by scalar division as with AVX-VNNI;
- "small": every size threshold lowered, so that the paths of ~1e20-1e24 run at 1e12-1e19: the
  hyperbola and A + C by `div_fp` from 2^36, the big reciprocals from 2^24, the count index's
  windows from 480, the mu/lpf cap at 16383, NBASE from y = 65535 and its narrow walk up to 2^16
  numbers (two new hooks, `LMO_NBASE_FROM_SET` and `LMO_LEAF_SPAN_BITS_SET`), small A + C segments,
  tiers by 2, 16-word blocks, masks below 32 and direct crossing from 64, segments to 256 KiB
  (32 KiB in the odd chunks, as hybrid).

Each case checks pi(N) against primecount; each of the five terms equal in every build and thread
count, as a term is one number however computed, so the build that differs names the path; and
B, Phi0 and Sigma against primecount's (`--B`, `--Phi0`, `--Sigma`) at the same y. primecount
splits A + C and D otherwise (at 1e15 by 50,212,877,857 each way, the same sum), and its y is alpha
cut to 3 decimals times the integer cube root, so the script passes it the alpha k / 1000 that
gives count's y (none for count's default alpha off the powers of 10).

On the dev PC (WSL, 12 threads) the default list, 10 cases from 1e12 to 1e19 (alpha 3 to 400,
`--seg 1`, `--int128`, an odd N, `-t 1` on four), passes in 390 s with the 9 builds; `DEEP=1` adds
alpha 900-1400 at 1e18-1e19 (3-13 min each) and 1e20-1e21. Its first run stopped the kernels build
at 1e19: A + C by `Counter::upto` (`AC_PI_SEG_SET=0`) refuses the count index's windows, by design,
and is out of that build. The AVX2 walk forced with the hyperbola's wide path from 2^40 also gives
every build's A + C and D at 1e12-1e20 (52 runs, -t 1 among them).

Two more hooks take D apart at large N: `COUNT_D_ONLY_SET` leaves A + C and B out (D alone, about
44% of a 1e24 run), and `COUNT_D_LEVELS_SET` writes D's hard leaves level by level (the sieve's
part, the hyperbola's closing term and its primes' E, Phi at G, H and U; their sum is D), so runs
that differ in D name the levels. At 1e20 and 1e21 D is the same at every one of 9,586 and 16,138
levels in 128 KiB segments, uniform 32 KiB, the hybrid mix, and the small thresholds with and
without it.

What no threshold fakes: a forced wide path runs with X's high word 0. With the hyperbola X >= 2^k
needs N > 2^(7k/6) at any alpha (q above both y^(1/3) and N / y^2, below N / 2^k): X past 2^64
from ~3e22, past 2^66 from ~1.5e23, past 2^68 from ~8e23. Those take a large machine:
`CASES="1e23; 1e24" VARIANTS="default nowalk" TERMS=0 make test-count`.

### count's candidate tiers: the time is flat from 1 to 13 bitmaps (measured, 2026-12-16)

Native, dev PC (GCC 16.2.0, `-O3 -march=native`, 12 threads), D's own clock so the process's
start is out of it, 3 interleaved rounds per point, pi right in all 48 runs. A copy of count.cpp
outside the repo prints `nt`, so the tier count is read and not modelled:

| `LMO_TIER_STEP_SET` | 2 | 4 | 8 | 16 | 64 | 256 | 1024 | 4096 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1e19: nt | 12 | 6 | 4 | 3 | 2 | 2 | 2 | 1 |
| D median | 6.876 | 6.827 | 6.833 | 6.833 | 6.818 | 6.840 | 6.833 | 6.883 |
| 1e20: nt | 13 | 7 | 5 | 4 | 3 | 2 | 2 | 2 |
| D median | 26.469 | 26.388 | 26.437 | 26.466 | 26.497 | 26.435 | 26.587 | 26.531 |

The whole range is 0.95% at 1e19 and 0.75% at 1e20, under one configuration's own spread (step
256 at 1e19 runs 6.808-6.891, 1.2%). At 1e19 steps 64, 256 and 1024 all give nt = 2 with
thresholds 1,091, 4,357 and 17,417: the second bitmap goes from helping every level past the
180th to helping the top 3% of 5,697, a factor 16 of selectivity, and D does not move. The
comment's own claim (4 over 2 by 1-3% at 1e17-1e18) does not reproduce: 9 rounds give 0.492
against 0.489 s at 1e17 (+0.6%, and step 4's spread is 0.8% against step 2's 4.5%) and 1.819
against 1.821 s at 1e18, where the sign flips. nt = 1 is not "no filter": the one bitmap still
marks lpf past the first level's prime, 17, which cuts (6/7)(10/11)(12/13)(16/17) = 32% of the n
coprime to 30, and every tier after it removes a ~1/ln p slice of what is left. So the first
bitmap does the work and the rest are refinements that pay for nothing measurable here.

Memory is exact, not a model: tiers take nt * y/30 bytes, and the thresholds are a deterministic
chain from 17, cut at p_max = N^(1/4) -- step 4 gives 17, 71, 293, 1,181, 4,729, 18,917, 75,679,
302,723, 1,210,897 and step 64 gives 17, 1,091, 69,827, 4,468,939. Four of those are confirmed
against the measured `nt` and last threshold (1e19 and 1e20, steps 4 and 64). At 1e21 `--alpha
1630` (y = 1.63e10, y/30 = 0.506 GiB) the peaks were 21.86, 20.35 and 19.84 GiB for steps 4, 16
and 64, whose differences are 2.98 and 3.99 tiers, and D was 409.0, 404.4 and 404.5 s: the
largest table that fits on this machine agrees with the small ones. At 1e25's default alpha
215.6 (y = 4.645e10, y/30 = 1.442 GiB) the chain gives nt = 9 at step 4 and nt = 3 at step 64,
so 12.98 against 4.33 GiB of bitmaps over a fixed 52.2 GiB (lm 34.6, prime list 14.1,
index and accumulators ~3.5): 65.2 against 56.5 GiB, which is what decides whether 1e25 fits a
62.6 GiB machine. Measured on the i5-13500 (62.6 GiB, 20 threads, Linux, 2026-12-16), not
extrapolated: `1e22 --alpha 2157` gives y = 4.647e10, 1e25's own y, and its levels reach p =
316,223, so the chain 17 - 1,091 - 69,827 gives nt = 3 there and at 1e25 too (the next threshold
is 4,468,939, past both N^(1/4)). Same y and same bitmaps, so that run's peak is 1e25's: pi right
(201,467,286,689,315,906,290), 2,464.9 s, **peak 54.88 GiB** against the 56.5 modelled, 2.9% high.
`VmHWM` held 51.83 GiB through A+C and stepped to 54.88 on entering D, 3.05 GiB where three
bitmaps are 4.33: A+C's buffers are freed and D reuses the pages, so the step measures
`tiers - freed` and not nt. 1e25 with step 64 leaves 7.7 GiB of headroom; with the default 4 it
needs those six further bitmaps, 63.5 GiB, which does not fit. The default is kept for now
because every table in BENCHMARK.md and every primecount comparison was taken at 4, not because
4 measured better than 64 anywhere.

**Confirmed on a second machine (2026-12-17).** On the 255HX (8P+12E, 20 threads, no SMT), after
warming with six 1e20 runs, eight interleaved rounds of step 4 (nt 7) against step 4096 (nt 2) at
1e20: medians 29.519 against 29.541 s (+0.07%), means 29.690 against 29.819 (+0.43%), each
config's own spread 4.3% and 5.9%. Round 1 is the maximum of both configs (31.013 and 33.812)
despite the warm-up, so the first measured round is still outside the steady regime even after six
runs - the rounds below drop it. Two machines of different architecture now say the same thing, so
the one argument for keeping the default at 4 (the tables were taken there) falls: a flat time
means those tables hold at 64 too, and what is left is the memory.


### The prime list, compressed by blocks: 2.06 bytes a prime (2026-12-16)

Memory, not cores, is what decides how far pi(N) reaches: the tables are read-only lookups, so
the threads of one node share them but two nodes each need a full copy. Parallelism multiplies
the memory and divides only the time, which makes every byte per unit of y a hard gate and every
core an invoice. Of the 1.269 B/y measured at y = 4.645e10, the prime list is 0.326 (25.7%,
14.1 GiB), second only to the mu/lpf table.

The list only ever gets read, so it is kept by blocks: an anchor of 64 bits every 128 primes and,
per prime, its cumulative distance from that anchor in 16 bits, in halves (every prime but 2 is
odd, so the distance between two of them is even). The index 0, the 2, sits apart: its gap to the
3 is the only odd one.

Two encodings were written and measured apart from count, validated against the plain vector over
the 190 million primes below 4e9 (every index, a full cursor pass and seeks to four points):

| | B/prime | memory | sequential | random |
|---|---:|---:|---:|---:|
| gaps of 1 byte, 255 escaping to 2 | 1.234 | 6.48x less | 1.84x | 5.99x slower |
| cumulative from the anchor, 2 bytes | 2.063 | 3.88x less | 1.44x | 1.09x |

The cumulative, not the gap to the previous prime, because p[j] is then two loads and an add that
do not depend on p[j - 1]: `v += 2 * d` is a dependency chain, and that alone costs the gap
encoding six times the random access. The 16 bits have room to spare - the largest cumulative
inside a block below 4e9 was 1,870 of 65,535, and it grows with the logarithm - so the escape the
gap encoding needs does not exist here.

Routing it into count took 58 lines: of the 48 uses, the 30 indexed lines compile unchanged on
`operator[]` and only the 13 raw-pointer lines needed work - seven local aliases (one of them
`--stream-sigma`'s), three helper signatures
(`recip_quot`, `sum_pi_pairs`, `sum_pi_pairs_fp`), the checksum hook, and the two STL searches.
`prime_after`'s `upper_bound` and `--stream-sigma`'s `lower_bound` became methods that binary
search the anchors (128 times fewer) and then walk inside the block. The stored sentinel
`p[n] = UINT64_MAX` is gone: `operator[]` returns it past the last index, for the loops that read
one index ahead and compare against it.

`COUNT_PLIST_SET=0` builds the plain 64-bit list from the same source, for A/B. pi agrees exactly
between the two at 1e10, 1e12, 1e13, 1e14 and 1e15, and the nine variants of `make test-count`
pass at 1e12 and 1e14 with every term equal across variants and B/Phi0/Sigma equal to
primecount's.

A unit test of the two searches against the STL's, over every value up to 1e7, caught a real bug
that the suite could not: `upper_bound(v, n)` with n below the list's size searched all the
anchors and could return an index past n. Since p ascends, the answer is `min(J, n)`. Both calls
in count pass `C.n`, the full size, so it would never have fired there - a latent trap, found
because the test covered what the callers happen not to use.

On the dev PC (12 threads, three interleaved rounds at 1e20 after a 40 s warm-up, one round at
1e21), with pi right and identical in all eight runs:

| | 1e20 time | 1e20 peak | 1e21 time | 1e21 peak |
|---|---:|---:|---:|---:|
| plain | 54.0 / 53.6 / 54.1 -> 53.90 s | 972 MiB | 213.3 s | 1.822 GiB |
| compressed | 54.5 / 53.6 / 53.6 -> 53.90 s | 848 MiB | 214.1 s | 1.515 GiB |

The 1e20 means are identical; 1e21's +0.8 s is one round against one, so it measures nothing. The
saving matches the arithmetic to the byte: at 1e21 the list is 425 MiB and 74.2% of it goes, 315
MiB predicted against 307 measured (124 against 125 at 1e20). So the list costs 25.8% of what it
did and the time is unchanged, which takes 1e25's peak from the 54.88 GiB measured on the server
to about 44.4, and 1e30's 4.58 TiB to 3.71 (3.07 with the mod 2310 wheel on top).

### count's peak against primecount, by thread count: ours is flat, theirs grows (measured, 2026-12-20)

The count table now reaches four Linux machines with exact VmHWM and 4, 8, 12 and 20 threads, every
one at ea286de against primecount 9.1 and at the same alpha, so what each thread costs can be read
off the rows. Ours hardly moves with the threads; primecount's does.

| N | | 4 (i7-620M) | 8 (i7-4770HQ) | 12 (i5-1235U) | 20 (i5-13500) | 4 -> 20 |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1e19 | count | 268.3 MiB | 271.6 MiB | 271.7 MiB | 280.3 MiB | +4.5% |
| 1e19 | primecount | 175.4 MiB | 194.2 MiB | 223.6 MiB | 280.6 MiB | +60.0% |
| 1e20 | count | 494.3 MiB | 499.2 MiB | 504.2 MiB | 513.6 MiB | +3.9% |
| 1e20 | primecount | 401.8 MiB | 437.9 MiB | 472.1 MiB | 538.2 MiB | +33.9% |
| 1e21 | count | 1.15 GiB | 1.15 GiB | 1.16 GiB | 1.17 GiB | +1.7% |
| 1e21 | primecount | 1.04 GiB | 1.08 GiB | 1.11 GiB | 1.18 GiB | +13.5% |

So the rows where we read worst -- 1.53x at 1e19 on four threads, 1.23x at 1e20 -- are not a cost of
ours but an economy of theirs that runs out as the cores arrive. Our peak is set by the mu/lpf table
and the index windows, both shared by every thread; theirs carries more per thread. The ratio
crosses in our favour as the threads grow: at 20 it is 1.00x at 1e19 and 0.95x at 1e20. For a node
with many cores, which is the shape the hunt for pi(1e30) needs, the slope points our way.

Machine and thread count move together in these four rows, so the trend is clean but not an
isolation. What is isolated is the flat part: our own peak agrees to within 4.5% across four
machines of four generations, which is what a shared structure sized by N and alpha should do.

## Open threads

Where the time still goes, and what nothing measured so far has fixed:

- **One thread at 1e11 against primesieve 13.0**: 1.14-1.32x on the fleet (13.0 is 0.76-0.92x of
  12.18 there); with all threads we stay at 0.71-0.92x. 13.0 crosses off whole mod-30 wheel turns
  with an overflow area; the same in our small tier (`ERA_S30A`) takes it to 1.05-1.17x
  ([entry](#small-tier-by-whole-mod-30-turns-the-spill-in-the-next-sub-block-the-cutoff-up-to-the-whole-sub-block-kept-2026-12-01)).
  On an SMT core most of it was the segment: one thread per core got the sibling's half of the
  L2; the core's L2 takes 1e11 on one thread from 1.17x to ~1.0x of 13.0 on the dev PC, -13..-15%
  on the Macs ([entry](#one-thread-per-core-on-an-smt-core-the-whole-l2-was-the-siblings-half-kept-2026-12-07)).
- **med64 is 50-64% of the cycles at 1e13-1e14 on every machine**, bound by
  L1 misses, with no lever found
  ([i5-3470 profile](#i5-3470-profile-at-1e12-the-med64-tier-over-the-whole-l2-segment-is-59-of-the-cycles-open-2026-10-04)).
  Not L1<->L2 bandwidth: L2 latency at 2.4-3.4 misses in flight
  ([counters](#med64-l2-latency-at-24-34-misses-in-flight-not-l1-l2-bandwidth-measured-2026-10-11)),
  so a lever needs fewer misses per hit. Up top (12 threads, dev PC) its cost per
  hit grows 19% from 1e13 to 1e17 against 6% for EratMedium's, from the SMT sibling
  and not from L2 or RAM
  ([entry](#cycles-per-hit-against-primesieve-1218-on-the-dev-pc-and-where-med64-gets-dearer-up-top-measured-2026-11-24)).
- **`process_big` at 12 threads is issue-bound**
  ([entry](#sparse-tier-process_big-is-issue-bound-at-12-threads-the-rings-wrap-mask-and-the-spills-are-what-is-left-open-2026-10-05));
  the wrap mask is gone, and taking the last spills out cut 1.4% of its
  instructions for no change in cycles
  ([entry](#sparse-tier-process_bigs-last-spills-out-of-the-loop-tried-neutral-2026-10-11)).
- **Activation at the top of N on old cores**: why taking the independent
  work away from the 64-bit division costs Ivy Bridge ~35 cycles per prime;
  hence `ERA_ACT_IDX` only with BMI2
  ([entry](#activation-at-the-top-of-n-on-old-cores-83-ns-per-prime-on-nehalem-two-flags-to-split-it-open-2026-10-04)).
  Haswell gains from it, so the gate is right there
  ([entry](#top-tails-against-primesieve-on-the-laptops-profile-sub-block-sparse-cutoff-era_act_idx-on-haswell-measured-2026-11-17));
  Skylake was never measured.
- **1e10-1e11 full counts on the 2-vCPU VMs** stay at 1.03-1.10x primesieve.
  `--tune small=1/2` helps Emerald Rapids by 3% and hurts the dev PC (Rocket
  Lake): per microarchitecture, so it stays a manual `--tune`.
- **Wall time has two power regimes** (burst and sustained) on the
  server and the laptops, not on the dev PC, which short A/B windows can
  confuse with a code effect
  ([entry](#two-power-regimes-on-every-machine-burst-and-sustained-open-2026-10-04)).
- **count at 1e22-1e23**: the server's 60c7115 round is 1.07x / 1.15x primecount there; on the dev
  PC (native, 3a4ef19, one run each) 0.74-0.88x from 1e15 to 1e22, rising from 1e19 up: 0.74 /
  0.78 / 0.82 / 0.85x at 1e19-1e22 (885.3 / 1041.6 s at 1e22). Earlier, 1e22 was 0.92x with the base walk and the 10-byte index, by term A+C 0.71x, B 1.33x,
  D 1.10x ([entry](#count-past-y--231-the-narrow-walk-with-a-base-and-the-reciprocals-past-260-kept-2026-12-12)).
  Swept at 1e22, alpha is flat from 133 to 213, and at primecount's y B is 0.78x of its: D
  (1.08x there) is the term behind
  ([entry](#count-alpha-at-1e22-flat-from-133-to-213-measured-2026-12-13)). The server at 1e23
  (f0bae90 or later, one run each) is 1.15x: A+C 1146.7 / 1231.1 s (0.93x), B 312.2 / 226.5 s
  (1.38x), D 1617.1 / 1234.0 s (1.31x), total 3100.3 / 2695.3 s, at y = 7.35e9 (alpha 158.4)
  against primecount's 1.25e10 (269.8). B and D sieve up to N / y, 1.7x farther for us: per
  unit of that range both are ahead. At primecount's y (`--alpha 270`, one run): A+C 1244.1 s
  (1.01x), B 188.4 s (0.83x), D 1575.9 s (1.28x; 986e9 hard leaves against 754e9, its range 1.7x
  shorter), total 3040.2 s (1.13x): D is all of the gap, leaf-bound. On the server the leaf
  vectors lose (+3.3% of D at 1e21); the P-cores' segments and walk, per CPU, take ~9% off D at
  1e22 ([entry](#d-per-cpu-on-the-hybrids-the-p-cores-segments-up-to-256-kib-and-the-walk-by-vectors-the-e-cores-32-kib-without-it-kept-2026-12-14)).
  The server at 1e23 (one run each): a6a90f2 1.09x (D 1471.8 s, total 2945.2 s), dc38e7b 1.08x
  (D 1439.6 s, total 2911.5 s). At 1e24 (17e2d6e, one run) it was 1.38x: 14890.3 / 10818.9 s,
  from the hyperbola lost past N / q = 2^64
  ([entry](#ds-hyperbola-past-n--q--264-its-quotients-by-div_fp-kept-2026-12-14)). dc38e7b there
  (13295.0 s) gave pi short by 163,191,375,904, and again without the walk by vectors (13277.7 s)
  over by 1,652,321,476,380: open. The two runs' A + C and hyperbola (levels, primes, events) are
  equal and their D's segments are not (19,383,472 and 18,496,469: a chunk takes the segments of
  the core that runs it), so the error moves from run to run with the hybrid's mix, and each is
  the size of one phi(v) at 1e24 (up to ~2e12): a leaf or event dropped or doubled. Not yet known:
  whether D is the term (the first run's B was not kept). 17e2d6e was right at 1e24, and
  a6a90f2 and dc38e7b at 1e23; new at 1e24 are a6a90f2's walk by AVX2 vectors on the P-cores and
  the hyperbola's levels past 2^64 (X up to 2^68.2, G and H past 2^34). div_fp and q's reciprocal
  are exact there (400 million divisors at 11 levels from q = 2897 to 54193, against 128-bit
  division), and every build of `make test-count` agrees up to 1e20, the AVX2 walk with the wide
  path forced too, and the hybrid's mix ([entry](#count-term-by-term-9-builds-every-size-threshold-lowered-kept-2026-12-14)).
  Since, on the dev PC (native Windows, 31.9 GiB, 2026-12-16): neither commit named a fix changes
  the arithmetic. edc5fef is `test-count`, the hooks and `COUNT_D_LEVELS_SET`; its one code change
  (`<= UINT32_MAX` to `< (1 << LMO_LEAF_SPAN_BITS_SET)`) is the same at the default 32. e724929 is
  the seeded chunk mix, inert unless built with `-DLMO_SEG_MIX_SET=2`. The server's right 1e24 at
  e724929 (13372.5 s, against dc38e7b's 13295.0 and 13277.7, 0.7%) therefore ran the arithmetic of
  the two wrong ones. Their assemblies differ by 250 instructions of 99,467, all of it the dead
  scaffolding of edc5fef's zero-sized vectors and a stack frame moved 8 bytes; that cuts both ways,
  since a layout change can hide a stray write as easily as expose one. Three structural candidates
  for what is new at 1e24 are refuted. The wheel index past 2^32, forced at 1e21 `--alpha 1630`
  (y = 1.63e10, index 4,346,666,666, so 51,699,370 past 2^32): pi right, 19.84 GiB peak against
  ~20.8 modelled, D 608.3 s of 983.5 s. The wide hyperbola, forced from 40 bits at 1e16-1e20: equal
  to the narrow path digit for digit, only the level's flag changing from h to hw. NBASE: true since
  ~1e22, which is right. Nine forced-path builds (walk 0/1/2, NBASE, wide, 8-bit spans, scalar
  leaves, and the combinations) agree at 1e17-1e20 over 36 runs: pi right, D equal to base, levels
  equal field by field. The four tables are unchanged across the hard leaves at 1e18
  (`COUNT_TABLE_CHECK_SET`, whose checksum catches all of 20,000 single-bit flips and 5,000 word
  swaps). 1e15-1e19 by 2 builds, 2 thread counts and 6 chunk seeds: 384 passes, 0 failures. No
  condition reproducible here fails, which bounds the rate and does not find the bug: 3 right runs
  bound it only below 63.2% at 95% confidence, 10 below 25.9%. Untested is the whole combination at
  1e24 itself, by the differential of walk 0 against walk 1 on the server.
- **count at 1e15-1e16 on the 20-thread hybrids**: the i5-13500 (Linux) and the 255HX (Windows),
  b517c00, are 1.28x primecount at 1e15 (12-18 ms behind) and 1.05-1.13x at 1e16, level from 1e17
  to 1e20 (0.93-1.01x); the dev PC wins there. The 255HX at 5479111 (one run, other jobs on it):
  1.30x at 1e15, 1.01x at 1e16, 0.94 / 0.96 / 0.89 / 0.93x at 1e17-1e20. The i5-13500 at a6a90f2
  (D per CPU, one run): 1.36 / 1.09x at 1e15-1e16, 0.91 / 0.91 / 0.86 / 0.92x at 1e17-1e20.
  Unmeasured where the milliseconds go.
- **count's D on AVX2**: the walk by vectors wins on Golden Cove P-cores (-8%) and loses on the
  E-cores and Haswell; on the hybrids it now runs on the P-cores only, per chunk
  ([entry](#d-per-cpu-on-the-hybrids-the-p-cores-segments-up-to-256-kib-and-the-walk-by-vectors-the-e-cores-32-kib-without-it-kept-2026-12-14));
  the 255HX (Lion Cove, Skymont) is unmeasured with it.
- **One AMD, no ARM**: Zen 4c only
  ([entry](#first-amd-zen-4c-the-lead-is-the-smt-siblings-measured-2026-12-06)); no ARM machine
  has been measured.
