// Host memory layer: replaces VirtualAlloc/CreateFileMapping from Cxbx-R's
// ReserveAddressRanges.cpp with mmap/memfd so it works on Linux and Android.
#pragma once
#include <cstddef>
#include <cstdint>

namespace host {

constexpr uint32_t XBOX_RAM_SIZE      = 64u << 20;     // retail Xbox: 64 MiB
constexpr uint32_t XBE_IMAGE_BASE     = 0x00010000;    // user space start
constexpr uint32_t KSEG0_BASE         = 0x80000000;    // contiguous RAM window
constexpr uint32_t WRITE_COMBINED_BASE = 0xF0000000;   // alias of RAM (tiled/WC)

struct XboxMemoryMap {
    int      ramFd = -1;       // memfd backing the 64 MiB of RAM
    uint8_t* ram   = nullptr;  // host-side view (any address)
    bool     userRangeReserved = false;
    bool     kseg0Mapped = false;
    bool     wcMapped = false;
};

// Creates RAM backing and maps its aliases at the fixed Xbox addresses.
// Fixed low addresses are only needed by in-process CPU backends; a backend
// that owns the guest address space itself (FEX) can skip fixed mappings and
// use only |ram| via an address-translation callback.
bool CreateXboxMemory(XboxMemoryMap& map, bool mapFixedAliases);
void DestroyXboxMemory(XboxMemoryMap& map);

// Reserve (PROT_NONE) the user range [0x10000, 0x80000000) so guest
// allocations can be committed page by page with CommitUser().
bool ReserveUserRange(XboxMemoryMap& map);
bool CommitUser(uint32_t guestAddr, size_t size, bool exec);
bool DecommitUser(uint32_t guestAddr, size_t size);

} // namespace host
