// Diagnostics for the three make-or-break questions on the target phone:
//  1. Can we map the Xbox address map (fixed low 32-bit addresses) in-process?
//  2. Can we allocate executable memory (needed by any JIT: FEX)?
//  3. What does the Vulkan driver (Mali) really support?
#include "diag.h"
#include "host/HostMemory.h"
#include <vulkan/vulkan.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstdio>
#include <cstdarg>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <vector>
#include <sstream>

static std::string Fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
static std::string Fmt(const char* f, ...) {
    char buf[512];
    va_list ap; va_start(ap, f);
    vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

static void Line(std::string& out, const char* name, bool ok, const std::string& extra = "") {
    out += Fmt("[%s] %s%s%s\n", ok ? "PASS" : "FAIL", name, extra.empty() ? "" : " - ", extra.c_str());
}

static void CpuSection(std::string& out) {
    out += "== CPU ==\n";
    std::ifstream f("/proc/cpuinfo");
    std::string l, features, part;
    int cores = 0;
    while (std::getline(f, l)) {
        if (l.rfind("processor", 0) == 0) cores++;
        if (features.empty() && l.rfind("Features", 0) == 0) features = l;
        if (l.rfind("CPU part", 0) == 0 && part.find(l) == std::string::npos) part += l + "; ";
    }
    out += Fmt("cores: %d\n%s\n", cores, part.c_str());
    // FEX wants atomics (LSE) and benefits from lrcpc/ilrcpc (cheap x86 TSO emulation).
    auto has = [&](const char* w) { return features.find(std::string(" ") + w) != std::string::npos; };
    out += Fmt("asimd=%d aes=%d crc32=%d atomics(LSE)=%d fphp=%d asimdhp=%d lrcpc=%d ilrcpc=%d\n",
               has("asimd"), has("aes"), has("crc32"), has("atomics"), has("fphp"), has("asimdhp"),
               has("lrcpc"), has("ilrcpc"));
    out += Fmt("page size: %ld\n", sysconf(_SC_PAGESIZE));
}

static void MemorySection(std::string& out) {
    out += "\n== Memory map (Xbox layout) ==\n";
    {
        std::ifstream f("/proc/sys/vm/mmap_min_addr");
        std::string v; std::getline(f, v);
        out += Fmt("mmap_min_addr: %s\n", v.empty() ? "unreadable" : v.c_str());
    }
    // Executable anonymous memory (JIT).
    void* x = mmap(nullptr, 1 << 16, PROT_READ | PROT_WRITE | PROT_EXEC,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    Line(out, "mmap RWX anonymous (JIT)", x != MAP_FAILED, x == MAP_FAILED ? strerror(errno) : "");
    if (x != MAP_FAILED) munmap(x, 1 << 16);

    // Separate RW and RX views of the same memfd (W^X-safe JIT).
    host::XboxMemoryMap m;
    bool ok = host::CreateXboxMemory(m, false);
    Line(out, "memfd + 64MiB RAM backing", ok);
    if (ok) {
        void* rx = mmap(nullptr, 1 << 16, PROT_READ | PROT_EXEC, MAP_SHARED, m.ramFd, 0);
        Line(out, "memfd mapped PROT_EXEC (dual-map JIT)", rx != MAP_FAILED, rx == MAP_FAILED ? strerror(errno) : "");
        if (rx != MAP_FAILED) munmap(rx, 1 << 16);
    }
    host::DestroyXboxMemory(m);

    host::XboxMemoryMap m2;
    ok = host::CreateXboxMemory(m2, true);
    Line(out, "fixed alias 0x80000000 + 0xF0000000", ok,
         Fmt("kseg0=%d wc=%d", m2.kseg0Mapped, m2.wcMapped));
    if (ok) {
        volatile uint8_t* a = (volatile uint8_t*)(uintptr_t)host::KSEG0_BASE;
        volatile uint8_t* b = (volatile uint8_t*)(uintptr_t)host::WRITE_COMBINED_BASE;
        a[0x40] = 0x5A;
        Line(out, "alias coherency", b[0x40] == 0x5A);
        bool user = host::ReserveUserRange(m2);
        Line(out, "reserve user range 0x10000-0x7FFFFFFF", user);
        if (user) Line(out, "commit XBE base 0x10000", host::CommitUser(host::XBE_IMAGE_BASE, 0x10000, true));
    }
    host::DestroyXboxMemory(m2);
}

static const char* VkFmtName(VkFormat f) {
    switch (f) {
        case VK_FORMAT_D24_UNORM_S8_UINT: return "D24S8";
        case VK_FORMAT_D32_SFLOAT_S8_UINT: return "D32S8";
        case VK_FORMAT_D16_UNORM: return "D16";
        case VK_FORMAT_R5G6B5_UNORM_PACK16: return "R5G6B5";
        case VK_FORMAT_A1R5G5B5_UNORM_PACK16: return "A1R5G5B5";
        case VK_FORMAT_B8G8R8A8_UNORM: return "B8G8R8A8";
        case VK_FORMAT_BC1_RGBA_UNORM_BLOCK: return "BC1(DXT1)";
        case VK_FORMAT_BC2_UNORM_BLOCK: return "BC2(DXT3)";
        case VK_FORMAT_BC3_UNORM_BLOCK: return "BC3(DXT5)";
        default: return "?";
    }
}

static void VulkanSection(std::string& out) {
    out += "\n== Vulkan ==\n";
    uint32_t inst = 0;
    auto enumVer = (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion");
    if (enumVer) enumVer(&inst); else inst = VK_API_VERSION_1_0;
    out += Fmt("instance version: %u.%u.%u\n", VK_VERSION_MAJOR(inst), VK_VERSION_MINOR(inst), VK_VERSION_PATCH(inst));

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "xboxdroid-diag";
    app.apiVersion = inst >= VK_API_VERSION_1_1 ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance vk = VK_NULL_HANDLE;
    VkResult r = vkCreateInstance(&ci, nullptr, &vk);
    Line(out, "vkCreateInstance", r == VK_SUCCESS, Fmt("result=%d", (int)r));
    if (r != VK_SUCCESS) return;

    uint32_t n = 0;
    vkEnumeratePhysicalDevices(vk, &n, nullptr);
    std::vector<VkPhysicalDevice> devs(n);
    vkEnumeratePhysicalDevices(vk, &n, devs.data());
    for (VkPhysicalDevice d : devs) {
        VkPhysicalDeviceProperties p; vkGetPhysicalDeviceProperties(d, &p);
        VkPhysicalDeviceFeatures f; vkGetPhysicalDeviceFeatures(d, &f);
        out += Fmt("device: %s\n  apiVersion %u.%u.%u driver 0x%x vendor 0x%x\n", p.deviceName,
                   VK_VERSION_MAJOR(p.apiVersion), VK_VERSION_MINOR(p.apiVersion), VK_VERSION_PATCH(p.apiVersion),
                   p.driverVersion, p.vendorID);
        out += Fmt("  geometryShader=%d tessellation=%d shaderInt64=%d fillModeNonSolid=%d wideLines=%d\n",
                   f.geometryShader, f.tessellationShader, f.shaderInt64, f.fillModeNonSolid, f.wideLines);
        out += Fmt("  logicOp=%d dualSrcBlend=%d depthClamp=%d samplerAniso=%d textureCompressionBC=%d\n",
                   f.logicOp, f.dualSrcBlend, f.depthClamp, f.samplerAnisotropy, f.textureCompressionBC);
        out += Fmt("  maxPushConstants=%u maxBoundDescSets=%u maxImageDim2D=%u maxUniformRange=%u\n",
                   p.limits.maxPushConstantsSize, p.limits.maxBoundDescriptorSets,
                   p.limits.maxImageDimension2D, p.limits.maxUniformBufferRange);
        out += Fmt("  maxColorAttachments=%u maxVertexInputAttribs=%u\n",
                   p.limits.maxColorAttachments, p.limits.maxVertexInputAttributes);
        const VkFormat fmts[] = {VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D16_UNORM,
                                 VK_FORMAT_R5G6B5_UNORM_PACK16, VK_FORMAT_A1R5G5B5_UNORM_PACK16,
                                 VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_BC1_RGBA_UNORM_BLOCK,
                                 VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK};
        out += "  formats:";
        for (VkFormat fm : fmts) {
            VkFormatProperties fp; vkGetPhysicalDeviceFormatProperties(d, fm, &fp);
            bool depth = fm == VK_FORMAT_D24_UNORM_S8_UINT || fm == VK_FORMAT_D32_SFLOAT_S8_UINT || fm == VK_FORMAT_D16_UNORM;
            bool ok = depth ? (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)
                            : (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT);
            out += Fmt(" %s=%s", VkFmtName(fm), ok ? "yes" : "NO");
        }
        out += "\n";
        uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, nullptr);
        out += Fmt("  queue families: %u\n", qn);
    }
    vkDestroyInstance(vk, nullptr);
}

std::string BuildDiagnosticsReport() {
    std::string out = "XboxDroid diagnostics v0.0.1\n\n";
    CpuSection(out);
    MemorySection(out);
    VulkanSection(out);
    out += "\nSend this whole report back to continue the port design.\n";
    return out;
}
