## <img src="assets/eratostenes.jpg" alt="Eratosthenes" width="26" height="26" style="vertical-align: middle"> Eratostenes

An ultra fast Sieve of Eratosthenes written in C++. It counts and prints the primes up to very large N, to the top of the 64-bit range, and only that: everything in it is about sieving fast.

## 💡 Intro

I started sieving for primes back in 2001, when I first learned to program, on my first computer, an AMD Athlon with 1 GB of RAM. Back then, reaching primes around 10¹⁸ felt like a milestone. Over the years I have kept playing with these amazing numbers. **Thanks** to [GordonBGood](https://stackoverflow.com/users/549617/gordonbgood) and [Kim Walisch](https://github.com/kimwalisch), I have learned many new optimizations, and their work inspired me to rekindle this old passion with this project.

## 🔨 Build

Requires a C++20 compiler (GCC or Clang) and `make`, nothing else. It builds on Linux and on Windows.

Linux (or WSL):

```sh
sudo apt-get install build-essential
```

Windows, natively: [MSYS2](https://www.msys2.org)'s GCC. In PowerShell:

```powershell
winget install --id MSYS2.MSYS2 -e --source winget
```

then, in the "MSYS2 UCRT64" shell (from the Start menu; run `pacman -Syu` again if it closes the window), and `make` there:

```sh
pacman -Syu
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc
```

The result is `eratostenes.exe`, linked statically: it runs on any Windows, without MSYS2. The caches come from Windows itself, so a hybrid CPU's P-cores and E-cores are told apart (WSL2 shows every core as a P-core); Windows has no transparent huge pages, so the sparse tier's buffers stay at normal pages there.

`make test` additionally needs [primecount](https://github.com/kimwalisch/primecount) on `PATH` -- it's the source of truth:

`make benchmark` requires [primesieve](https://github.com/kimwalisch/primesieve) on `PATH` to compare times.

```sh
sudo apt-get install primecount-bin primesieve                  # Debian/Ubuntu/WSL
pacman -S --needed diffutils mingw-w64-ucrt-x86_64-primecount   # MSYS2 (brings primesieve too)
```

Those packages may be old (Debian 12's primecount is 7.6): `make benchmark-count` needs the latest
primecount, built from source as [docs/GUIDES.md](docs/GUIDES.md#install-primecount) shows.

```sh
make                  # release build: -O3 -march=native -flto
make portable         # no -march=native, for a binary you'll copy to another machine
make debug            # ASan/UBSan, for debugging (Windows: no sanitizers, -O0 -g only)
make test             # checks counts and --print against primecount and an
                      # independent sieve, across N and parameter combinations
make test-count       # count term by term across 8 builds of it, its large-N
                      # paths forced at small N, against primecount
make benchmark        # Count-only times against primesieve, N = 1e10..1e13
make benchmark-tails  # Count-only, the last 1e11 numbers below 1e13..1e18
make benchmark-count  # count (pi(N) by Gourdon) against primecount, N = 1e10..1e18
make benchmark-print  # --print against primesieve --print, N = 1e8..1e10
```

## <img src="https://cdn.simpleicons.org/docker" width="26" height="26" align="absmiddle"> Docker

```sh
make docker                             # build the image
make run ARGS="100b -t 8"               # run it
```

## 🚀 Usage

```sh
./eratostenes N [options]

  N                       Upper bound (inclusive), positional (no flag --
                          primesieve-style). Accepts suffixes:
                          k=1e3  m=1e6  b=g=1e9 (short-scale billion)  t=1e12
      --print             Print the primes on stdout, one per line
                          (without it, it only counts them)
  -t, --threads N         Thread count (default: available cores)
  -s, --segment-width N   Numeric width per segment
                          (default: auto, sized from N and the caches)
      --start N0          Only the range [N0, N]: count it, or print
                          just its primes
      --max-mem N         Memory the run may take, e.g. 8g (default: 90% of
                          the available RAM; 0 = no limit): fewer threads
                          run when they wouldn't fit (each keeps ~8 bytes
                          per prime up to sqrt(N): ~1.5 GiB near 2^64)
  -h, --help              Help
```

```sh
./eratostenes 10b -t 12                   # Count using 12 threads
./eratostenes 1m --print > primes_1M.txt  # Print them
./eratostenes 1e18 --start 999999e12 --print > tail.txt  # Print only a range (a tail)
```

## 🧮 Algorithms

What this project is built from, one term each — follow the link for the concept itself. See [docs/ALGORITHM.md](docs/ALGORITHM.md) for how they combine, and [docs/RESEARCH.md](docs/RESEARCH.md) for the log of tried, measured, and reverted optimization attempts behind the current design.

- [Segmented sieve](https://en.wikipedia.org/wiki/Sieve_of_Eratosthenes#Segmented_sieve)
- [Wheel factorization](https://en.wikipedia.org/wiki/Wheel_factorization)
- [Bucket sieve](https://en.wikipedia.org/wiki/Bucket_queue)
- [Memory pool](https://en.wikipedia.org/wiki/Memory_pool)
- [CPU cache](https://en.wikipedia.org/wiki/CPU_cache)
- [Load balancing](https://en.wikipedia.org/wiki/Load_balancing_(computing))

## 📊 Benchmark

`./eratostenes N` (counts only) on an Intel Core i5-13500 (Raptor Lake, 2023), [primesieve](https://github.com/kimwalisch/primesieve) alongside it for reference:

| N | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e10 | 0.088s | 0.112s | 0.79x |
| 1e11 | 1.196s | 1.489s | 0.80x |
| 1e12 | 15.571s | 18.181s | 0.86x |
| 1e13 | 199.309s | 216.318s | 0.92x |
| 1e14 | 2565.970s | 2722.550s | 0.94x |
| 1e15 | 29729.598s | 32355.391s | 0.92x |

At the top of the 64-bit range, counting only the last numbers below 18446744004990074879 = 2^64 − 2^36 − 1, the largest N eratostenes takes (`make benchmark-tails`):

| window | eratostenes | primesieve | ratio |
|---|---:|---:|---:|
| 1e9 | 1.777s | 2.071s | 0.86x |
| 1e10 | 2.617s | 3.598s | 0.73x |
| 1e11 | 9.554s | 12.266s | 0.78x |
| 1e12 | 66.965s | 80.731s | 0.83x |
| 1e13 | 622.620s | 744.640s | 0.84x |

For more machines and results, see: [docs/BENCHMARK.md](docs/BENCHMARK.md).

## ✅ Validation

`make test` checks pi(N) and primes by position against [primecount](https://github.com/kimwalisch/primecount) across several N and parameter combinations (threads, segment width, cache-size overrides, tier cutoffs), every printed prime up to 2e6 against an independent sieve, and that no combination changes a byte of `--print`.

## 🏛️ License

This product is created by [Jorge Martinez Pizarro](https://ideniox.com) and licensed as a [haat](https://github.com/JorgeMartinezPizarro/haat/blob/main/LICENSE.md).
