#pragma once

#include "cxi_guest_process_descriptor.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// 32-bit guest ABI layout for the StartupInfo consumed by 3DS svcRun.
// Pointer fields are guest virtual addresses, never host pointers. This
// structure models input data only; it does not create a kernel thread.
struct CxiMainThreadStartupInfo {
    std::int32_t priority{0};
    std::uint32_t stackSizeBytes{0U};
    std::int32_t argc{0};
    std::uint32_t argvAddress{0U};
    std::uint32_t envpAddress{0U};
};

static_assert(sizeof(CxiMainThreadStartupInfo) == 0x14U,
              "3DS StartupInfo must retain its 20-byte guest ABI layout");
static_assert(offsetof(CxiMainThreadStartupInfo, priority) == 0x00U);
static_assert(offsetof(CxiMainThreadStartupInfo, stackSizeBytes) == 0x04U);
static_assert(offsetof(CxiMainThreadStartupInfo, argc) == 0x08U);
static_assert(offsetof(CxiMainThreadStartupInfo, argvAddress) == 0x0CU);
static_assert(offsetof(CxiMainThreadStartupInfo, envpAddress) == 0x10U);

enum class CxiMainThreadStartupStatus : std::uint8_t {
    kReady = 0,
    kInvalidPriority = 1,
    kInvalidStack = 2
};

// For a normal application, libctru documents priorities [0x18, 0x3F].
// The priority must ultimately come from validated process metadata.
// Retail svcRun does not use argc, argv or envp; keep their guest addresses 0.
inline CxiMainThreadStartupStatus makeCxiMainThreadStartupInfo(
        const CxiGuestProcessDescriptor& process,
        std::int32_t priority,
        CxiMainThreadStartupInfo& out) noexcept {
    if (priority < 0x18 || priority > 0x3F)
        return CxiMainThreadStartupStatus::kInvalidPriority;
    if (process.stackBytes == 0U)
        return CxiMainThreadStartupStatus::kInvalidStack;

    CxiMainThreadStartupInfo candidate{};
    candidate.priority = priority;
    candidate.stackSizeBytes = process.stackBytes;
    out = candidate;
    return CxiMainThreadStartupStatus::kReady;
}

} // namespace cyber3ds
