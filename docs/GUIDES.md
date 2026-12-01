## Install primesieve 

To install the latest version (v13.0) from primesieve, use:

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
