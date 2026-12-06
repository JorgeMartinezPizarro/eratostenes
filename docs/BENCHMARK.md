# Benchmarks

`eratostenes` against [primesieve](https://github.com/kimwalisch/primesieve), one section per machine, newest CPU first: the count table (`make benchmark`, pi(N)) and the tails table (`make benchmark-tails`, the last 1e11 numbers below each N), same thread count for both programs. Ratio = eratostenes / primesieve: below 1 means eratostenes is faster. Each time is the mean of REPS interleaved pairs (eratostenes, primesieve, eratostenes, ...).

## Intel Core Ultra 7 255HX

Intel Core Ultra 7 255HX (Arrow Lake, 2025), 32 GB. 20 threads (1 per core); L1d 768 KiB (20 instances); L2 36 MiB (11 instances); L3 30 MiB.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.067s | 0.063s | 1.06x |
| 1e11 | 0.805s | 0.828s | 0.97x |
| 1e12 | 10.023s | 10.271s | 0.98x |
| 1e13 | 120.935s | 128.418s | 0.94x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 1.340s | 1.441s | 0.93x |
| 1e14 | 1.782s | 1.846s | 0.97x |
| 1e15 | 2.043s | 2.295s | 0.89x |
| 1e16 | 2.482s | 2.868s | 0.87x |
| 1e17 | 3.094s | 3.800s | 0.81x |
| 1e18 | 4.460s | 5.417s | 0.82x |

## Intel Core i5-13500

Intel Core i5-13500 (Raptor Lake, 2023), 64 GB. 20 threads (2 per core); L1d 544 KiB (14 instances); L2 11.5 MiB (8 instances); L3 24 MiB.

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

## Intel Core i5-1235U

Intel Core i5-1235U (Alder Lake, 2022), 8 GB. 12 threads (2 per core); L1d 352 KiB (10 instances); L2 6.5 MiB (4 instances); L3 12 MiB.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.191s | 0.252s | 0.76x |
| 1e11 | 2.829s | 3.542s | 0.80x |
| 1e12 | 38.461s | 45.239s | 0.85x |
| 1e13 | 502.517s | 562.941s | 0.89x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 5.482s | 6.294s | 0.87x |
| 1e14 | 6.797s | 7.868s | 0.86x |
| 1e15 | 8.333s | 9.724s | 0.86x |
| 1e16 | 9.867s | 11.875s | 0.83x |
| 1e17 | 11.863s | 14.912s | 0.80x |
| 1e18 | 14.950s | 19.686s | 0.76x |

## Intel Core i5-11400F

Intel Core i5-11400F (Rocket Lake, 2021), 32 GB. 12 threads (2 per core); L1d 288 KiB (6 instances); L2 3 MiB (6 instances); L3 12 MiB.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.121s | 0.172s | 0.70x |
| 1e11 | 1.487s | 2.073s | 0.72x |
| 1e12 | 19.431s | 25.248s | 0.77x |
| 1e13 | 259.972s | 319.565s | 0.81x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 2.913s | 3.573s | 0.82x |
| 1e14 | 3.688s | 4.550s | 0.81x |
| 1e15 | 4.608s | 5.780s | 0.80x |
| 1e16 | 5.725s | 7.170s | 0.80x |
| 1e17 | 7.208s | 8.989s | 0.80x |
| 1e18 | 9.568s | 11.613s | 0.82x |

## Intel Core i7-4770HQ

Intel Core i7-4770HQ (Haswell, 2014), 16 GB. 8 threads (2 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB.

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

Intel Core i5-3470 (Ivy Bridge, 2012), 8 GB. 4 threads (1 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB.

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.438s | 0.437s | 1.00x |
| 1e11 | 5.506s | 5.524s | 1.00x |
| 1e12 | 69.078s | 70.178s | 0.98x |
| 1e13 | 868.821s | 910.464s | 0.95x |

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e13 | 9.656s | 10.473s | 0.92x |
| 1e14 | 12.341s | 14.575s | 0.85x |
| 1e15 | 14.808s | 18.530s | 0.80x |
| 1e16 | 17.175s | 21.861s | 0.79x |
| 1e17 | 19.207s | 25.711s | 0.75x |
| 1e18 | 21.161s | 26.772s | 0.79x |

## Intel Core i7-620M

Intel Core i7-620M (Arrandale, 2010), 8 GB. 4 threads (2 per core); L1d 64 KiB (2 instances); L2 512 KiB (2 instances); L3 4 MiB.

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
