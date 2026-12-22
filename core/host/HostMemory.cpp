#include "HostMemory.h"
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

namespace host {

static int MemfdCreate(const char* name) {
#ifdef SYS_memfd_create
    return (int)syscall(SYS_memfd_create, name, 0u);
#else
    errno = ENOSYS; return -1;
#endif
}

static bool MapFixed(void* want, size_t size, int prot, int fd) {
    int flags = MAP_SHARED | MAP_FIXED_NOREPLACE;
    void* p = mmap(want, size, prot, flags, fd, 0);
    if (p == MAP_FAILED) return false;
    if (p != want) { munmap(p, size); return false; } // old kernels ignore the flag
    return true;
}

bool CreateXboxMemory(XboxMemoryMap& m, bool mapFixedAliases) {
    m.ramFd = MemfdCreate("xbox-ram");
    if (m.ramFd < 0) return false;
    if (ftruncate(m.ramFd, XBOX_RAM_SIZE) != 0) return false;
    void* p = mmap(nullptr, XBOX_RAM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, m.ramFd, 0);
    if (p == MAP_FAILED) return false;
    m.ram = (uint8_t*)p;
    if (!mapFixedAliases) return true;
    // 64-bit host only: addresses below 4 GiB must be free for these to work.
    if (sizeof(void*) < 8) return false;
    m.kseg0Mapped = MapFixed((void*)(uintptr_t)KSEG0_BASE, XBOX_RAM_SIZE,
                             PROT_READ | PROT_WRITE | PROT_EXEC, m.ramFd);
    m.wcMapped = MapFixed((void*)(uintptr_t)WRITE_COMBINED_BASE, XBOX_RAM_SIZE,
                          PROT_READ | PROT_WRITE, m.ramFd);
    return m.kseg0Mapped && m.wcMapped;
}

void DestroyXboxMemory(XboxMemoryMap& m) {
    if (m.kseg0Mapped) munmap((void*)(uintptr_t)KSEG0_BASE, XBOX_RAM_SIZE);
    if (m.wcMapped)    munmap((void*)(uintptr_t)WRITE_COMBINED_BASE, XBOX_RAM_SIZE);
    if (m.userRangeReserved) munmap((void*)(uintptr_t)XBE_IMAGE_BASE, KSEG0_BASE - XBE_IMAGE_BASE);
    if (m.ram) munmap(m.ram, XBOX_RAM_SIZE);
    if (m.ramFd >= 0) close(m.ramFd);
    m = XboxMemoryMap{};
}

bool ReserveUserRange(XboxMemoryMap& m) {
    void* p = mmap((void*)(uintptr_t)XBE_IMAGE_BASE, KSEG0_BASE - XBE_IMAGE_BASE, PROT_NONE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED_NOREPLACE, -1, 0);
    if (p == MAP_FAILED) return false;
    if (p != (void*)(uintptr_t)XBE_IMAGE_BASE) { munmap(p, KSEG0_BASE - XBE_IMAGE_BASE); return false; }
    m.userRangeReserved = true;
    return true;
}

bool CommitUser(uint32_t a, size_t n, bool exec) {
    int prot = PROT_READ | PROT_WRITE | (exec ? PROT_EXEC : 0);
    return mprotect((void*)(uintptr_t)a, n, prot) == 0;
}
bool DecommitUser(uint32_t a, size_t n) {
    return mprotect((void*)(uintptr_t)a, n, PROT_NONE) == 0 &&
           madvise((void*)(uintptr_t)a, n, MADV_DONTNEED) == 0;
}

} // namespace host
