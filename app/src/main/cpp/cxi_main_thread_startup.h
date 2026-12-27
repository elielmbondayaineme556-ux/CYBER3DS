#pragma once

#include "cxi_guest_process_descriptor.h"

#include <cstdint>

namespace cyber3ds {

// Host-side representation of the StartupInfo passed to 3DS svcRun.
// This prepares parameters only; it does not create a kernel thread.
struct CxiMainThreadStartupInfo {
    std::int32_t priority{0};
    std::uint32_t stackSizeBytes{0U};
    std::int32_t argc{0};
    const std::uint16_t* argv{nullptr};
    const std::uint16_t* envp{nullptr};
};

enum class CxiMainThreadStartupStatus : std::uint8_t {
    kReady = 0,
    kInvalidPriority = 1,
    kInvalidStack = 2
};

// 3DS application thread priorities range from 0x18 through 0x3F.
// The priority is supplied from the ExHeader ACI local capabilities;
// stack size comes from the validated CXI process descriptor.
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
    // Retail svcRun does not use argc, argv or envp.
    out = candidate;
    return CxiMainThreadStartupStatus::kReady;
}

} // namespace cyber3ds
