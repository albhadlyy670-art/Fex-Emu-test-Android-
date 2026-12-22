#include "../core/host/HostMemory.h"
#include <cstdio>
#include <cstring>
int main() {
    host::XboxMemoryMap m;
    if (!host::CreateXboxMemory(m, true)) { std::puts("FAIL: create/alias map"); return 1; }
    auto* kseg0 = (volatile uint8_t*)(uintptr_t)host::KSEG0_BASE;
    auto* wc    = (volatile uint8_t*)(uintptr_t)host::WRITE_COMBINED_BASE;
    kseg0[0x1234] = 0xAB;
    if (wc[0x1234] != 0xAB || m.ram[0x1234] != 0xAB) { std::puts("FAIL: alias mismatch"); return 1; }
    if (!host::ReserveUserRange(m)) { std::puts("FAIL: reserve user range"); return 1; }
    if (!host::CommitUser(host::XBE_IMAGE_BASE, 0x10000, true)) { std::puts("FAIL: commit"); return 1; }
    std::memset((void*)(uintptr_t)host::XBE_IMAGE_BASE, 0x90, 0x10000);
    host::DestroyXboxMemory(m);
    std::puts("OK: fixed Xbox address map (0x10000 user, 0x80000000 RAM, 0xF0000000 WC) works");
    return 0;
}
