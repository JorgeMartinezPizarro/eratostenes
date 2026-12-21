# Benchmarks

`eratostenes` against [primesieve](https://github.com/kimwalisch/primesieve) and `count` against [primecount](https://github.com/kimwalisch/primecount), one section per machine, newest CPU first: the sieve table (`make benchmark`, every prime up to N, counted), the tails table (`make benchmark-tails`, the last 1e11 numbers below each N) and the count table (`make benchmark-count`, pi(N) by Gourdon's method, which never enumerates the primes). Both programs of a pair get the same thread count. Ratio = ours / theirs: below 1 means ours is faster. Each time is the mean of REPS interleaved pairs (ours, theirs, ours, ...). Every table carries each program's peak resident memory as well, because for counting past 1e25 the memory per node is what binds, not the cores. On Linux that is the kernel's own high-water mark; on Windows only the working set can be read, sampled as the run goes, so those figures are low, and not evenly: against the same N on a Linux machine of the same thread count, measured exactly, ours comes out 5 to 6% under and primecount's 14 to 20% (the 255HX against the i5-13500 at 20 threads, the i5-11400F against the i5-1235U at 12), because sampling misses a brief peak more easily than a sustained one. The thread count has to match: primecount's peak grows with it and ours barely does. A long-held peak is read exactly: the tails row at 1e18 gives 7.45 GiB on both the 255HX (sampled) and the i5-13500 (exact), two machines of 20 threads. A Windows machine's RAM ratio therefore reads worse for us than it is, and the exact comparison is the one on Linux. A run too short to sample says `?`.

## Intel Core Ultra 7 255HX

Intel Core Ultra 7 255HX (Arrow Lake, 2025), 32 GB. 20 threads (1 per core); L1d 768 KiB (20 instances); L2 36 MiB (11 instances); L3 30 MiB. Windows.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.048s | 0.053s | 0.91x | ? | ? | N/A |
| 1e11 | 0.605s | 0.673s | 0.90x | 38.5 MiB | 30.9 MiB | 1.25x |
| 1e12 | 8.624s | 9.302s | 0.93x | 66.3 MiB | 43.4 MiB | 1.53x |
| 1e13 | 122.699s | 120.503s | 1.02x | 87.5 MiB | 63.4 MiB | 1.38x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 1.270s | 1.256s | 1.01x | 88.2 MiB | 61.5 MiB | 1.43x |
| 1e14 | 1.528s | 1.699s | 0.90x | 194.1 MiB | 130.7 MiB | 1.49x |
| 1e15 | 2.001s | 2.266s | 0.88x | 393.1 MiB | 345.9 MiB | 1.14x |
| 1e16 | 2.583s | 2.936s | 0.88x | 992.9 MiB | 927.1 MiB | 1.07x |
| 1e17 | 3.570s | 3.888s | 0.92x | 2.68 GiB | 2.61 GiB | 1.03x |
| 1e18 | 5.284s | 5.476s | 0.96x | 7.45 GiB | 7.56 GiB | 0.99x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 0.414s | 0.442s | 0.94x | ? | ? | N/A |
| 1e18 | 1.539s | 1.679s | 0.92x | 137.1 MiB | 75.2 MiB | 1.82x |
| 1e19 | 6.323s | 7.314s | 0.86x | 258.8 MiB | 184.6 MiB | 1.40x |
| 1e20 | 28.296s | 31.547s | 0.90x | 483.8 MiB | 430.7 MiB | 1.12x |
| 1e21 | 122.185s | 129.730s | 0.94x | 1.12 GiB | 1.07 GiB | 1.05x |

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

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.090s | 0.111s | 0.81x | 17.1 MiB | 16.2 MiB | 1.05x |
| 1e11 | 1.244s | 1.497s | 0.83x | 28.9 MiB | 19.7 MiB | 1.46x |
| 1e12 | 16.203s | 18.787s | 0.86x | 38.0 MiB | 31.1 MiB | 1.22x |
| 1e13 | 207.220s | 225.088s | 0.92x | 83.0 MiB | 51.9 MiB | 1.60x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 2.333s | 2.505s | 0.93x | 79.4 MiB | 51.1 MiB | 1.56x |
| 1e14 | 2.765s | 3.024s | 0.91x | 148.4 MiB | 120.5 MiB | 1.23x |
| 1e15 | 3.325s | 3.761s | 0.88x | 349.6 MiB | 337.6 MiB | 1.04x |
| 1e16 | 3.960s | 4.567s | 0.87x | 950.7 MiB | 920.7 MiB | 1.03x |
| 1e17 | 4.942s | 5.575s | 0.89x | 2.65 GiB | 2.61 GiB | 1.02x |
| 1e18 | 6.300s | 7.389s | 0.85x | 7.45 GiB | 7.59 GiB | 0.98x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 0.668s | 0.740s | 0.90x | 69.2 MiB | 97.0 MiB | 0.71x |
| 1e18 | 2.486s | 2.718s | 0.91x | 144.6 MiB | 176.9 MiB | 0.82x |
| 1e19 | 10.023s | 11.308s | 0.89x | 280.3 MiB | 280.6 MiB | 1.00x |
| 1e20 | 40.770s | 44.057s | 0.93x | 513.6 MiB | 538.2 MiB | 0.95x |
| 1e21 | 164.501s | 171.318s | 0.96x | 1.17 GiB | 1.18 GiB | 0.99x |

## Intel Core i5-1235U

Intel Core i5-1235U (Alder Lake, 2022), 8 GB. 12 threads (2 per core); L1d 352 KiB (10 instances); L2 6.5 MiB (4 instances); L3 12 MiB. Ubuntu.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.182s | 0.247s | 0.74x | 12.1 MiB | 12.5 MiB | 0.97x |
| 1e11 | 2.895s | 3.498s | 0.83x | 19.6 MiB | 14.7 MiB | 1.33x |
| 1e12 | 38.261s | 45.078s | 0.85x | 24.8 MiB | 21.4 MiB | 1.16x |
| 1e13 | 498.411s | 561.694s | 0.89x | 57.7 MiB | 34.5 MiB | 1.67x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 5.606s | 6.181s | 0.91x | 50.3 MiB | 32.9 MiB | 1.53x |
| 1e14 | 6.899s | 7.983s | 0.86x | 91.7 MiB | 74.4 MiB | 1.23x |
| 1e15 | 8.322s | 9.803s | 0.85x | 212.6 MiB | 204.7 MiB | 1.04x |
| 1e16 | 9.785s | 11.930s | 0.82x | 572.9 MiB | 554.6 MiB | 1.03x |
| 1e17 | 11.822s | 14.928s | 0.79x | 1.59 GiB | 1.57 GiB | 1.02x |
| 1e18 | 15.001s | 19.543s | 0.77x | 4.28 GiB | 4.69 GiB | 0.91x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 1.289s | 1.358s | 0.95x | 63.8 MiB | 76.5 MiB | 0.83x |
| 1e18 | 5.381s | 5.711s | 0.94x | 118.3 MiB | 146.2 MiB | 0.81x |
| 1e19 | 21.223s | 23.058s | 0.92x | 271.7 MiB | 223.6 MiB | 1.22x |
| 1e20 | 86.361s | 89.504s | 0.96x | 504.2 MiB | 472.1 MiB | 1.07x |
| 1e21 | 354.151s | 351.197s | 1.01x | 1.16 GiB | 1.11 GiB | 1.04x |

## Intel Core i5-11400F

Intel Core i5-11400F (Rocket Lake, 2021), 32 GB. 12 threads (2 per core); L1d 288 KiB (6 instances); L2 3 MiB (6 instances); L3 12 MiB. Windows.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.129s | 0.182s | 0.71x | ? | ? | N/A |
| 1e11 | 1.516s | 2.072s | 0.73x | 22.3 MiB | 16.2 MiB | 1.38x |
| 1e12 | 19.520s | 24.940s | 0.78x | 29.9 MiB | 24.9 MiB | 1.20x |
| 1e13 | 257.516s | 309.741s | 0.83x | 66.9 MiB | 36.1 MiB | 1.85x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 2.980s | 3.556s | 0.84x | 59.1 MiB | 33.9 MiB | 1.75x |
| 1e14 | 3.745s | 4.622s | 0.81x | 99.9 MiB | 76.1 MiB | 1.31x |
| 1e15 | 4.684s | 5.832s | 0.80x | 219.9 MiB | 205.7 MiB | 1.07x |
| 1e16 | 5.811s | 7.344s | 0.79x | 575.6 MiB | 555.6 MiB | 1.04x |
| 1e17 | 7.011s | 8.889s | 0.79x | 1.60 GiB | 1.57 GiB | 1.02x |
| 1e18 | 9.139s | 11.599s | 0.79x | 4.66 GiB | 4.70 GiB | 0.99x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 0.894s | 1.132s | 0.79x | 50.6 MiB | 30.9 MiB | 1.63x |
| 1e18 | 3.361s | 4.248s | 0.79x | 110.8 MiB | 64.1 MiB | 1.73x |
| 1e19 | 13.146s | 17.419s | 0.75x | 263.8 MiB | 163.1 MiB | 1.62x |
| 1e20 | 51.752s | 66.854s | 0.77x | 479.2 MiB | 404.3 MiB | 1.19x |
| 1e21 | 211.449s | 262.877s | 0.80x | 1.11 GiB | 1.04 GiB | 1.07x |

## Intel Core i7-4770HQ

Intel Core i7-4770HQ (Haswell, 2014), 16 GB. 8 threads (2 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB. Debian.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.422s | 0.720s | 0.59x | 7.7 MiB | 8.0 MiB | 0.96x |
| 1e11 | 5.415s | 8.817s | 0.61x | 12.9 MiB | 8.6 MiB | 1.50x |
| 1e12 | 68.654s | 104.436s | 0.66x | 27.8 MiB | 13.1 MiB | 2.12x |
| 1e13 | 843.020s | 1243.559s | 0.68x | 50.1 MiB | 21.6 MiB | 2.32x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 9.255s | 13.183s | 0.70x | 44.9 MiB | 21.4 MiB | 2.09x |
| 1e14 | 11.030s | 14.701s | 0.75x | 72.1 MiB | 49.2 MiB | 1.47x |
| 1e15 | 12.868s | 15.607s | 0.82x | 156.4 MiB | 143.5 MiB | 1.09x |
| 1e16 | 14.780s | 17.211s | 0.86x | 391.0 MiB | 371.9 MiB | 1.05x |
| 1e17 | 17.009s | 19.614s | 0.87x | 1.08 GiB | 1.17 GiB | 0.92x |
| 1e18 | 20.552s | 23.092s | 0.89x | 3.15 GiB | 3.17 GiB | 0.99x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 3.128s | 3.941s | 0.79x | 47.5 MiB | 67.6 MiB | 0.70x |
| 1e18 | 11.989s | 14.796s | 0.81x | 115.4 MiB | 132.4 MiB | 0.87x |
| 1e19 | 47.055s | 60.432s | 0.78x | 271.6 MiB | 194.2 MiB | 1.40x |
| 1e20 | 187.298s | 233.685s | 0.80x | 499.2 MiB | 437.9 MiB | 1.14x |
| 1e21 | 757.053s | 915.576s | 0.83x | 1.15 GiB | 1.08 GiB | 1.07x |

## Intel Core i5-3470

Intel Core i5-3470 (Ivy Bridge, 2012), 8 GB. 4 threads (1 per core); L1d 128 KiB (4 instances); L2 1 MiB (4 instances); L3 6 MiB. Windows.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.410s | 0.347s | 1.18x | ? | ? | N/A |
| 1e11 | 4.295s | 4.823s | 0.89x | 8.7 MiB | 5.5 MiB | 1.57x |
| 1e12 | 54.248s | 78.960s | 0.69x | 16.9 MiB | 7.6 MiB | 2.22x |
| 1e13 | 723.773s | 876.418s | 0.83x | 27.6 MiB | 12.3 MiB | 2.24x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 8.178s | 9.679s | 0.84x | 22.8 MiB | 11.8 MiB | 1.93x |
| 1e14 | 10.293s | 12.725s | 0.81x | 36.5 MiB | 25.9 MiB | 1.41x |
| 1e15 | 12.199s | 15.619s | 0.78x | 77.3 MiB | 70.1 MiB | 1.10x |
| 1e16 | 14.160s | 18.551s | 0.76x | 198.2 MiB | 186.9 MiB | 1.06x |
| 1e17 | 16.433s | 21.598s | 0.76x | 557.8 MiB | 572.3 MiB | 0.97x |
| 1e18 | 19.621s | 26.302s | 0.75x | 1.59 GiB | 1.58 GiB | 1.01x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 4.081s | 4.629s | 0.88x | 37.6 MiB | 29.0 MiB | 1.30x |
| 1e18 | 14.651s | 16.064s | 0.91x | 103.9 MiB | 65.8 MiB | 1.58x |
| 1e19 | 55.951s | 64.352s | 0.87x | 260.9 MiB | 152.0 MiB | 1.72x |
| 1e20 | 216.680s | 251.928s | 0.86x | 473.1 MiB | 390.4 MiB | 1.21x |
| 1e21 | 867.341s | 983.326s | 0.88x | 1.11 GiB | 1.03 GiB | 1.08x |

## Intel Core i7-620M

Intel Core i7-620M (Arrandale, 2010), 8 GB. 4 threads (2 per core); L1d 64 KiB (2 instances); L2 512 KiB (2 instances); L3 4 MiB. Debian.

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e10 | 0.936s | 1.425s | 0.66x | 5.5 MiB | 5.7 MiB | 0.96x |
| 1e11 | 11.509s | 16.982s | 0.68x | 8.2 MiB | 6.0 MiB | 1.36x |
| 1e12 | 154.684s | 196.603s | 0.79x | 16.0 MiB | 8.4 MiB | 1.91x |
| 1e13 | 2033.365s | 2419.323s | 0.84x | 29.5 MiB | 12.5 MiB | 2.36x |

| N | eratostenes | primesieve | ratio | eratostenes RAM | primesieve RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e13 | 22.926s | 27.599s | 0.83x | 24.2 MiB | 12.3 MiB | 1.96x |
| 1e14 | 27.505s | 32.095s | 0.86x | 38.0 MiB | 26.3 MiB | 1.44x |
| 1e15 | 32.192s | 36.874s | 0.87x | 78.6 MiB | 70.0 MiB | 1.12x |
| 1e16 | 36.748s | 41.433s | 0.89x | 199.8 MiB | 188.6 MiB | 1.06x |
| 1e17 | 41.816s | 45.371s | 0.92x | 560.0 MiB | 598.3 MiB | 0.94x |
| 1e18 | 48.791s | 52.298s | 0.93x | 1.59 GiB | 1.59 GiB | 1.00x |

| N | count | primecount | ratio | count RAM | primecount RAM | RAM ratio |
|---|---:|---:|---:|---:|---:|---:|
| 1e17 | 9.189s | 9.880s | 0.93x | 44.3 MiB | 48.0 MiB | 0.92x |
| 1e18 | 34.404s | 37.242s | 0.92x | 113.1 MiB | 97.9 MiB | 1.16x |
| 1e19 | 134.000s | 151.921s | 0.88x | 268.3 MiB | 175.4 MiB | 1.53x |
| 1e20 | 528.198s | 592.025s | 0.89x | 494.3 MiB | 401.8 MiB | 1.23x |
| 1e21 | 2109.534s | 2326.676s | 0.91x | 1.15 GiB | 1.04 GiB | 1.10x |
