#pragma once
// What differs between Linux and Windows, in one place: terminals and
// stdout, aligned memory and huge pages, the memory available. The CPU
// caches have their own two backends in cpu_cache.hpp. Windows is built
// with MinGW-w64 GCC (MSYS2 UCRT64, see the README); Linux with GCC or
// Clang.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <fstream>
#include <string>
#include <unistd.h>
#ifdef __linux__
#include <sys/mman.h>
#endif
#endif

namespace platform {

inline bool is_terminal(std::FILE* f) {
#ifdef _WIN32
    return _isatty(_fileno(f)) != 0;
#else
    return isatty(fileno(f)) != 0;
#endif
}

// A Windows console shows ANSI colors only once virtual-terminal processing
// is on for its handle: false when it can't be turned on (not a console, or
// one too old), and the colors stay off. Nothing to do elsewhere.
inline bool enable_ansi_colors(std::FILE* f) {
#ifdef _WIN32
    const HANDLE h = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f)));
    DWORD mode = 0;
    if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode)) return false;
    return (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) ||
           SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
    (void)f;
    return true;
#endif
}

// stdout in binary mode on Windows: --print's lines end in "\n" there too,
// the same bytes as on Linux, and fwrite doesn't scan the text for them.
inline void binary_stdout() {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
}

// `bytes` aligned to `align` (a power of 2 that divides `bytes`); nullptr
// when out of memory. Freed with aligned_free.
inline void* aligned_alloc_bytes(size_t align, size_t bytes) {
#ifdef _WIN32
    return _aligned_malloc(bytes, align);
#else
    return std::aligned_alloc(align, bytes);
#endif
}
inline void aligned_free(void* p) {
#ifdef _WIN32
    _aligned_free(p);
#else
    std::free(p);
#endif
}

// Transparent huge pages exist on Linux only (madvise, best effort: THP in
// "madvise" or "always" mode). Windows has large pages only with the "Lock
// pages in memory" privilege, so tuning.hpp leaves the sparse ring's arenas
// at normal pages there.
constexpr bool HAS_HUGE_PAGES =
#ifdef __linux__
    true;
#else
    false;
#endif
inline void advise_huge_pages(void* p, size_t bytes) {
#ifdef __linux__
    madvise(p, bytes, MADV_HUGEPAGE);
#else
    (void)p;
    (void)bytes;
#endif
}

// The memory a run can take without swapping, in bytes: MemAvailable from
// /proc/meminfo, or the available physical memory on Windows. 0 when
// unknown.
inline uint64_t mem_available_bytes() {
#ifdef _WIN32
    MEMORYSTATUSEX s;
    s.dwLength = sizeof(s);
    return GlobalMemoryStatusEx(&s) ? s.ullAvailPhys : 0;
#else
    std::ifstream f("/proc/meminfo");
    std::string key;
    uint64_t kib = 0;
    std::string unit;
    while (f >> key >> kib >> unit)
        if (key == "MemAvailable:") return kib * 1024;
    return 0;
#endif
}

} // namespace platform
