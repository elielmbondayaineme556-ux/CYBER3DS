#pragma once

#include "cxi_guest_process_descriptor.h"
#include "exheader_inspector.h"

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
    kInvalidStack = 2,
    kInvalidAccessControlInfo = 3,
    kReadFailure = 4
};

// ACI begins at ExHeader offset 0x200. Within ACI, ARM11 local system
// capabilities begin at 0x00 and the main-thread priority byte is at 0x0F.
inline CxiMainThreadStartupStatus readCxiMainThreadPriority(
        const ExHeaderViews& exHeader,
        std::int32_t& outPriority) noexcept {
    constexpr std::uint64_t kPriorityOffset = 0x0FU;
    if (!exHeader.accessControlInfo.valid() ||
        exHeader.accessControlInfo.sizeBytes() <= kPriorityOffset)
        return CxiMainThreadStartupStatus::kInvalidAccessControlInfo;

    std::uint8_t priority = 0U;
    if (!exHeader.accessControlInfo.read(kPriorityOffset, &priority, 1U))
        return CxiMainThreadStartupStatus::kReadFailure;
    if (priority < 0x18U || priority > 0x3FU)
        return CxiMainThreadStartupStatus::kInvalidPriority;

    outPriority = static_cast<std::int32_t>(priority);
    return CxiMainThreadStartupStatus::kReady;
}

// Retail svcRun does not use argc, argv or envp; their guest addresses stay 0.
inline CxiMainThreadStartupStatus makeCxiMainThreadStartupInfo(
        const CxiGuestProcessDescriptor& process,
        std::int32_t priority,
        CxiMainThreadStartupInfo& out) noexcept {
    if (priority < 0x18 || priority > 0x3F)
        return CxiMainThreadStartupStatus::kInvalidPriority;
    if (process.stackBytes == 0U || (process.stackBytes & 0x0FU) != 0U)
        return CxiMainThreadStartupStatus::kInvalidStack;

    CxiMainThreadStartupInfo candidate{};
    candidate.priority = priority;
    candidate.stackSizeBytes = process.stackBytes;
    out = candidate;
    return CxiMainThreadStartupStatus::kReady;
}

// Full metadata path: extract priority from ACI, then validate the startup
// parameters against the process descriptor. Outputs remain unchanged on error.
inline CxiMainThreadStartupStatus makeCxiMainThreadStartupInfo(
        const CxiGuestProcessDescriptor& process,
        const ExHeaderViews& exHeader,
        CxiMainThreadStartupInfo& out) noexcept {
    std::int32_t priority = 0;
    const CxiMainThreadStartupStatus readStatus =
        readCxiMainThreadPriority(exHeader, priority);
    if (readStatus != CxiMainThreadStartupStatus::kReady)
        return readStatus;
    return makeCxiMainThreadStartupInfo(process, priority, out);
}

} // namespace cyber3ds
