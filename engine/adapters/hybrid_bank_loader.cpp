// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
// hybrid_bank_loader.cpp - defines the kHybrid*Bank symbols as BSS buffers loaded from
// disk at runtime, replacing the generated C++ arrays (hybrid_*_bank.cpp).
//
// The four large BSS arrays live in BSS (zero pages, writable, no space in the binary).
// loadHybridBanks() fills them from .bank files before any Engine is constructed.
//
// The bank headers declare these symbols as `extern const uint8_t[]` inside namespace pmp
// (renamed to pmp_hybrid by -Dpmp=pmp_hybrid). We define them here without `const` so the
// compiler places them in BSS rather than .rodata. The linker matches by mangled name and
// does not check cv-qualifiers across TUs. No other TU writes to these arrays after init.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#if defined(_WIN32)
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#else
#  include <fcntl.h>
#  include <sys/mman.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

// Bank sizes — must stay in sync with hybrid_*_bank.h
static constexpr size_t kSplendidSize   =  6257024;
static constexpr size_t kClavSize       = 10368464;
static constexpr size_t kUprightSize    =  4725504;
static constexpr size_t kSalamanderSize = 17975008;

// Define the arrays in the renamed namespace (pmp -> pmp_hybrid via -Dpmp=pmp_hybrid).
// Non-const so they go into BSS; the linker resolves the extern-const references by name.
namespace pmp {
alignas(16) uint8_t kHybridSplendidBank  [kSplendidSize];
alignas(16) uint8_t kHybridClavBank      [kClavSize];
alignas(16) uint8_t kHybridUprightBank   [kUprightSize];
alignas(16) uint8_t kHybridSalamanderBank[kSalamanderSize];
} // namespace pmp

namespace {

bool loadFile (const std::string& path, uint8_t* dst, size_t size, std::string& err)
{
#if defined(_WIN32)
    HANDLE h = CreateFileA (path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { err = "cannot open " + path; return false; }
    LARGE_INTEGER fs{};
    GetFileSizeEx (h, &fs);
    if (static_cast<size_t> (fs.QuadPart) != size) {
        err = path + ": unexpected size " + std::to_string (fs.QuadPart)
            + " (expected " + std::to_string (size) + ")";
        CloseHandle (h); return false;
    }
    HANDLE m = CreateFileMappingA (h, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!m) { err = "cannot map " + path; CloseHandle (h); return false; }
    const void* view = MapViewOfFile (m, FILE_MAP_READ, 0, 0, 0);
    if (!view) { err = "cannot view " + path; CloseHandle (m); CloseHandle (h); return false; }
    std::memcpy (dst, view, size);
    UnmapViewOfFile (view); CloseHandle (m); CloseHandle (h);
    return true;
#else
    int fd = ::open (path.c_str(), O_RDONLY);
    if (fd < 0) { err = "cannot open " + path; return false; }
    struct stat st{};
    ::fstat (fd, &st);
    if (static_cast<size_t> (st.st_size) != size) {
        err = path + ": unexpected size " + std::to_string (st.st_size)
            + " (expected " + std::to_string (size) + ")";
        ::close (fd); return false;
    }
    void* map = ::mmap (nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
    ::close (fd);
    if (map == MAP_FAILED) { err = "cannot mmap " + path; return false; }
    std::memcpy (dst, map, size);
    ::munmap (map, size);
    return true;
#endif
}

} // namespace

namespace tw::engines {

bool loadHybridBanks (const std::string& dir, std::string* error)
{
    const std::string sep = (!dir.empty() && dir.back() != '/' && dir.back() != '\\') ? "/" : "";
    struct Entry { const char* file; uint8_t* dst; size_t size; };
    const Entry entries[] = {
        { "splendid.bank",   pmp::kHybridSplendidBank,   kSplendidSize   },
        { "clav.bank",       pmp::kHybridClavBank,       kClavSize       },
        { "upright.bank",    pmp::kHybridUprightBank,    kUprightSize    },
        { "salamander.bank", pmp::kHybridSalamanderBank, kSalamanderSize },
    };
    for (const auto& e : entries) {
        std::string err;
        if (!loadFile (dir + sep + e.file, e.dst, e.size, err)) {
            if (error) *error = err;
            std::fprintf (stderr, "ToneWerk: hybrid bank load failed: %s\n", err.c_str());
            return false;
        }
    }
    return true;
}

void setHybridBanksDir (const std::string& executablePath, std::string* error)
{
    if (const char* env = std::getenv ("TONEWERK_BANKS_DIR")) {
        loadHybridBanks (std::string (env), error);
        return;
    }

    std::string exeDir = executablePath;
    const auto slash = exeDir.find_last_of ("/\\");
    if (slash != std::string::npos) exeDir = exeDir.substr (0, slash);

    const char* candidates[] = {
        "../Resources/banks",       // macOS bundle
        "../banks",                 // Linux next to binary
        "../share/ToneWerk/banks",  // Linux install prefix
        "banks",                    // flat / development layout
    };
    for (const char* rel : candidates) {
        std::string dir = exeDir + "/" + rel;
        std::string err;
        if (loadHybridBanks (dir, &err))
            return;
    }

    std::string err;
    loadHybridBanks (exeDir + "/banks", &err);
    if (error) *error = "hybrid banks not found (set TONEWERK_BANKS_DIR); last attempt: " + err;
}

} // namespace tw::engines
