// NV2A-facing GPU interface. The Vulkan backend consumes decoded PGRAPH state
// (what xemu/Cxbx NV2A code already produces) rather than D3D8 calls.
#pragma once
#include <cstdint>

namespace gpu {

// Conservative Vulkan floor so Mali (MediaTek Dimensity/Helio) drivers are OK:
//  - Vulkan 1.1, no geometry/tessellation shaders, no 64-bit ints in shaders
//  - mutable descriptor sets avoided; push constants <=128 bytes
//  - emulate Xbox features with no direct Vulkan equivalent in shaders:
//    point sprites, quad lists, z-compare with 24-bit depth (D24S8 fallback to D32S8)
struct VulkanLimitsWanted {
    bool needGeometryShader = false;
    bool needTessellation   = false;
    bool needShaderInt64    = false;
    uint32_t pushConstantBytes = 128;
};

struct Nv2aDrawState;  // vertex format, shader programs, combiners, textures, blend, depth...

class Backend {
public:
    virtual ~Backend() = default;
    virtual bool Init(void* nativeWindow /*ANativeWindow*/) = 0;
    virtual void UploadSurface(uint32_t vramOffset, const void* data, uint32_t pitch, uint32_t h) = 0;
    virtual void Draw(const Nv2aDrawState& st, const void* vtx, uint32_t vtxBytes,
                      const uint16_t* idx, uint32_t idxCount) = 0;
    virtual void Clear(uint32_t color, float depth, uint8_t stencil, uint32_t flags) = 0;
    virtual void Flip() = 0;                       // present framebuffer
    virtual void Shutdown() = 0;
};

Backend* CreateVulkanBackend();

} // namespace gpu
