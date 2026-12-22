// Pluggable guest-CPU interface. Backends: FEX (chosen), Interpreter (fallback/testing).
#pragma once
#include <cstdint>

namespace cpu {

struct MmioHandler {            // called for guest accesses to device ranges
    virtual uint32_t Read(uint32_t addr, int size) = 0;
    virtual void     Write(uint32_t addr, uint32_t value, int size) = 0;
    virtual ~MmioHandler() = default;
};

struct KernelCallHandler {      // called when the guest hits an HLE-patched entry
    virtual void Call(uint32_t thunkId, struct GuestRegs& regs) = 0;
    virtual ~KernelCallHandler() = default;
};

struct GuestRegs { uint32_t eax,ecx,edx,ebx,esp,ebp,esi,edi,eip,eflags; };

class Backend {
public:
    virtual ~Backend() = default;
    virtual const char* Name() const = 0;
    // |ram| is the 64 MiB host view; backend maps it into the guest space.
    virtual bool Init(uint8_t* ram, uint32_t ramSize) = 0;
    virtual void SetMmio(uint32_t base, uint32_t size, MmioHandler* h) = 0;
    virtual void SetKernelCalls(KernelCallHandler* h) = 0;
    virtual void Run(const GuestRegs& start) = 0;     // runs one guest thread to exit
    virtual void RequestStop() = 0;
};

Backend* CreateFexBackend();          // core/cpu/fex/ (to be written, needs FEX tree)
Backend* CreateInterpreterBackend();  // fallback

} // namespace cpu
