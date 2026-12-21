## Install primesieve 

To install the latest version (v13.0) from primesieve on Linux or WSL, in bash:

```sh
rm -rf /tmp/primesieve && git clone https://github.com/kimwalisch/primesieve.git /tmp/primesieve
git -C /tmp/primesieve checkout 197ed860
cmake -S /tmp/primesieve -B /tmp/primesieve/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_PRIMESIEVE=ON -DBUILD_TESTS=OFF -DBUILD_EXAMPLES=OFF
cmake --build /tmp/primesieve/build -j"$(nproc)"
sudo install -m755 /tmp/primesieve/build/primesieve /usr/local/bin/primesieve && rm -rf /tmp/primesieve
hash -r && primesieve --version
```

v13.0 has no tag yet: commit 197ed860 is master's "Update version to 13.0" (2026-12-01), so every
machine builds the same code. Once the `v13.0` tag is published, clone it instead, as for earlier
versions:

```sh
rm -rf /tmp/primesieve && git clone --depth 1 --branch v13.0 https://github.com/kimwalisch/primesieve.git /tmp/primesieve
```

On Windows, in PowerShell, with MSYS2 installed as the README shows: MSYS2's bash builds the same commit
in its UCRT64 environment, linked statically, over the `primesieve.exe` that MSYS2's primecount package
brings (12.18; a later `pacman -Syu` may put it back, and the benchmark scripts print the version above
every table). Paste the whole block:

```powershell
$env:MSYSTEM = 'UCRT64'
C:\msys64\usr\bin\bash.exe -lc '
set -e
pacman -S --needed --noconfirm git mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gcc
rm -rf /tmp/primesieve
git clone https://github.com/kimwalisch/primesieve.git /tmp/primesieve
git -C /tmp/primesieve checkout 197ed860
cmake -S /tmp/primesieve -B /tmp/primesieve/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_PRIMESIEVE=ON -DBUILD_TESTS=OFF -DBUILD_EXAMPLES=OFF -DCMAKE_EXE_LINKER_FLAGS=-static
cmake --build /tmp/primesieve/build -j$(nproc)
install -m755 /tmp/primesieve/build/primesieve.exe /ucrt64/bin/primesieve.exe
rm -rf /tmp/primesieve
primesieve --version
'
```

## Install primecount

`make test` takes any primecount as the reference for pi(N). `make benchmark-count` compares times,
so it needs the latest release (v9.1): distribution packages lag far behind (Debian 12 ships 7.6,
Debian 13 7.16, Ubuntu 26.04 8.1), and an old primecount makes `count` look faster than it is --
9.1 is about twice the speed of 7.16 (1e16 in 0.299 s against 0.573 s on the same box).
primecount carries its own copy of libprimesieve and builds it as a static library, so only the
binary gets installed.

Linux or WSL, in bash:

```sh
rm -rf /tmp/primecount && git clone --depth 1 --branch v9.1 https://github.com/kimwalisch/primecount.git /tmp/primecount
cmake -S /tmp/primecount -B /tmp/primecount/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF
cmake --build /tmp/primecount/build -j"$(nproc)"
sudo install -m755 /tmp/primecount/build/primecount /usr/local/bin/primecount && rm -rf /tmp/primecount
hash -r && primecount --version
```

`/usr/local/bin` comes before `/usr/bin` on `PATH`, so it takes over from a distribution's
`primecount-bin` without removing it: `command -v primecount` should print `/usr/local/bin/primecount`.

With `cmake` 4.x (Ubuntu 26.04 and later) the configure step needs
`-DCMAKE_POLICY_VERSION_MINIMUM=3.5` as well, or it refuses the project's minimum.

**Without root.** Where there is no sudo, drop the `sudo install` line and put the binary in the
home directory instead, which is what the fleet's laptops do (`~/ps130/bin` holds primesieve 13.0
the same way):

```sh
mkdir -p ~/pc91/bin && install -m755 /tmp/primecount/build/primecount ~/pc91/bin/primecount
```

Then prepend it in whatever runs the round, so the benchmark pairs against 9.1 and not against the
distribution's copy: `export PATH=$HOME/pc91/bin:$PATH`. Each table's header prints the version it
measured, so check that line says 9.1 before trusting a count table.

Windows, in PowerShell, with MSYS2 installed as the README shows: MSYS2's bash builds the same tag in
its UCRT64 environment, linked statically so the `.exe` runs without MSYS2's DLLs, over the
`primecount.exe` of MSYS2's own package (a later `pacman -Syu` may put the package's back; it was 9.1
itself on 2026-12-10, so `pacman -S --needed mingw-w64-ucrt-x86_64-primecount` is enough while it keeps
up). Paste the whole block:

```powershell
$env:MSYSTEM = 'UCRT64'
C:\msys64\usr\bin\bash.exe -lc '
set -e
pacman -S --needed --noconfirm git mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gcc
rm -rf /tmp/primecount
git clone --depth 1 --branch v9.1 https://github.com/kimwalisch/primecount.git /tmp/primecount
cmake -S /tmp/primecount -B /tmp/primecount/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF -DCMAKE_EXE_LINKER_FLAGS=-static
cmake --build /tmp/primecount/build -j$(nproc)
install -m755 /tmp/primecount/build/primecount.exe /ucrt64/bin/primecount.exe
rm -rf /tmp/primecount
primecount --version
'
```

The Linux block and the Windows one differ: the Windows one links with `-static` and installs a
`primecount.exe`, so in bash on Linux it stops at `install: cannot stat '.../primecount.exe'`.

primecount 9.1 links Windows' `synchronization` library (`WaitOnAddress`), which needs Windows 8 or
later: it does not run on Windows 7.
