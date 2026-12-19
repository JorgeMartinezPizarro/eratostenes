# Benchmarks

`eratostenes` against [primesieve](https://github.com/kimwalisch/primesieve) and `count` against [primecount](https://github.com/kimwalisch/primecount), one section per machine, newest CPU first: the sieve table (`make benchmark`, every prime up to N, counted), the tails table (`make benchmark-tails`, the last 1e11 numbers below each N) and the count table (`make benchmark-count`, pi(N) by Gourdon's method, which never enumerates the primes). Both programs of a pair get the same thread count. Ratio = ours / theirs: below 1 means ours is faster. Each time is the mean of REPS interleaved pairs (ours, theirs, ours, ...). The count table carries each program's peak resident memory as well, because for counting past 1e25 the memory per node is what binds, not the cores. On Linux that is the kernel's own high-water mark; on Windows only the working set can be read, sampled as the run goes, so those figures are a little low and a run too short to sample says `?`.

## Intel Core Ultra 7 255HX

Intel Core Ultra 7 255HX (Arrow Lake, 2025), 32 GB. 20 threads (1 per core); L1d 768 KiB (20 instances); L2 36 MiB (11 instances); L3 30 MiB. Windows.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.044s | 0.053s | 0.83x |
| 1e11 | 0.584s | 0.647s | 0.90x |
| 1e12 | 8.239s | 8.882s | 0.93x |
| 1e13 | 116.783s | 115.853s | 1.01x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 1.276s | 1.230s | 1.04x |
| 1e14 | 1.461s | 1.664s | 0.88x |
| 1e15 | 1.892s | 2.143s | 0.88x |
| 1e16 | 2.455s | 2.790s | 0.88x |
| 1e17 | 3.367s | 3.730s | 0.90x |
| 1e18 | 4.844s | 5.280s | 0.92x |

## AMD EPYC 8024P

AMD EPYC 8024P (Zen 4c, 2023), 64 GB. 16 threads (2 per core); L1d 256 KiB (8 instances); L2 8 MiB (8 instances); L3 32 MiB (2 instances). Debian.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.131s | 0.148s | 0.89x |
| 1e11 | 1.572s | 1.796s | 0.88x |
| 1e12 | 19.404s | 21.329s | 0.91x |
| 1e13 | 240.310s | 263.051s | 0.91x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 2.847s | 2.986s | 0.95x |
| 1e14 | 3.498s | 3.656s | 0.96x |
| 1e15 | 4.246s | 4.386s | 0.97x |
| 1e16 | 4.969s | 5.104s | 0.97x |
| 1e17 | 5.924s | 5.998s | 0.99x |
| 1e18 | 7.614s | 7.564s | 1.01x |

## Intel Core i5-13500

Intel Core i5-13500 (Raptor Lake, 2023), 64 GB. 20 threads (2 per core); L1d 544 KiB (14 instances); L2 11.5 MiB (8 instances); L3 24 MiB. Debian.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.088s | 0.112s | 0.79x |
| 1e11 | 1.196s | 1.489s | 0.80x |
| 1e12 | 15.571s | 18.181s | 0.86x |
| 1e13 | 199.309s | 216.318s | 0.92x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 2.179s | 2.371s | 0.92x |
| 1e14 | 2.636s | 2.905s | 0.91x |
| 1e15 | 3.150s | 3.546s | 0.89x |
| 1e16 | 3.721s | 4.340s | 0.86x |
| 1e17 | 4.543s | 5.372s | 0.85x |
| 1e18 | 5.990s | 7.172s | 0.84x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 0.674s | 0.738s | 0.91x | 69.3 MiB | 101.2 MiB | 0.68x |
| 1e18 | 2.500s | 2.698s | 0.93x | 144.9 MiB | 176.9 MiB | 0.82x |
| 1e19 | 10.181s | 11.239s | 0.91x | 282.0 MiB | 281.5 MiB | 1.00x |
| 1e20 | 40.447s | 44.011s | 0.92x | 745.0 MiB | 546.2 MiB | 1.36x |
| 1e21 | 164.060s | 171.232s | 0.96x | 1.24 GiB | 1.20 GiB | 1.04x |

## Intel Core i5-1235U

Intel Core i5-1235U (Alder Lake, 2022), 8 GB. 12 threads (2 per core); L1d 352 KiB (10 instances); L2 6.5 MiB (4 instances); L3 12 MiB. Ubuntu.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.193s | 0.249s | 0.78x |
| 1e11 | 2.873s | 3.560s | 0.81x |
| 1e12 | 38.549s | 45.239s | 0.85x |
| 1e13 | 500.021s | 562.198s | 0.89x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 5.590s | 6.180s | 0.90x |
| 1e14 | 7.079s | 7.867s | 0.90x |
| 1e15 | 8.473s | 9.737s | 0.87x |
| 1e16 | 10.000s | 11.913s | 0.84x |
| 1e17 | 11.913s | 14.955s | 0.80x |
| 1e18 | 15.035s | 19.685s | 0.76x |

## Intel Core i5-11400F

Intel Core i5-11400F (Rocket Lake, 2021), 32 GB. 12 threads (2 per core); L1d 288 KiB (6 instances); L2 3 MiB (6 instances); L3 12 MiB. Windows.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.120s | 0.178s | 0.67x |
| 1e11 | 1.492s | 2.079s | 0.72x |
| 1e12 | 20.295s | 25.695s | 0.79x |
| 1e13 | 273.163s | 324.982s | 0.84x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 2.918s | 3.539s | 0.82x |
| 1e14 | 3.660s | 4.416s | 0.83x |
| 1e15 | 4.457s | 5.684s | 0.78x |
| 1e16 | 5.464s | 6.943s | 0.79x |
| 1e17 | 6.683s | 8.594s | 0.78x |
| 1e18 | 9.081s | 10.937s | 0.83x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 1.059s | 1.298s | 0.82x | 50.7 MiB | 36.9 MiB | 1.37x |
| 1e18 | 3.934s | 4.756s | 0.83x | 110.9 MiB | 71.9 MiB | 1.54x |
| 1e19 | 14.812s | 19.514s | 0.76x | 267.4 MiB | 164.7 MiB | 1.62x |
| 1e20 | 62.327s | 82.069s | 0.76x | 715.5 MiB | 401.4 MiB | 1.78x |
| 1e21 | 238.888s | 297.829s | 0.80x | 1.22 GiB | 1.04 GiB | 1.17x |

## Intel Core i7-4770HQ

Intel Core i7-4770HQ (Haswell, 2014), 16 GB. 8 threads (2 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB. Debian.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.418s | 0.739s | 0.57x |
| 1e11 | 5.410s | 8.805s | 0.61x |
| 1e12 | 69.261s | 104.359s | 0.66x |
| 1e13 | 850.211s | 1236.063s | 0.69x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 9.338s | 13.183s | 0.71x |
| 1e14 | 11.177s | 14.816s | 0.75x |
| 1e15 | 12.858s | 15.604s | 0.82x |
| 1e16 | 14.854s | 17.415s | 0.85x |
| 1e17 | 17.073s | 19.647s | 0.87x |
| 1e18 | 20.686s | 22.996s | 0.90x |

## Intel Core i5-3470

Intel Core i5-3470 (Ivy Bridge, 2012), 8 GB. 4 threads (1 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB. Windows.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.312s | 0.349s | 0.89x |
| 1e11 | 4.181s | 4.863s | 0.86x |
| 1e12 | 54.269s | 74.812s | 0.73x |
| 1e13 | 728.862s | 874.822s | 0.83x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 8.146s | 9.723s | 0.84x |
| 1e14 | 10.674s | 13.066s | 0.82x |
| 1e15 | 12.877s | 16.305s | 0.79x |
| 1e16 | 13.991s | 18.134s | 0.77x |
| 1e17 | 17.304s | 21.962s | 0.79x |
| 1e18 | 19.983s | 27.808s | 0.72x |

## Intel Core i7-620M

Intel Core i7-620M (Arrandale, 2010), 8 GB. 4 threads (2 per core); L1d 64 KiB (2 instances); L2 512 KiB (2 instances); L3 4 MiB. Debian.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.911s | 1.437s | 0.63x |
| 1e11 | 11.528s | 17.008s | 0.68x |
| 1e12 | 154.705s | 199.556s | 0.78x |
| 1e13 | 2039.484s | 2434.819s | 0.84x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 23.052s | 27.522s | 0.84x |
| 1e14 | 27.682s | 32.235s | 0.86x |
| 1e15 | 32.225s | 36.539s | 0.88x |
| 1e16 | 36.972s | 40.448s | 0.91x |
| 1e17 | 42.027s | 45.170s | 0.93x |
| 1e18 | 48.923s | 52.288s | 0.94x |
