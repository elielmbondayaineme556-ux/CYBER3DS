#pragma once

#include "arm_cpu_state.h"
#include "three_dsx_inspector.h"

#include <cstdint>
#include <limits>

namespace cyber3ds {

// Initializes only the bounded CPU entry state for an already loaded 3DSX
// image. entryOffset is supplied by the caller; the 3DSX container header
// does not provide a universal process entry point or startup ABI.
enum class ThreeDsxArmEntryStatus : std::uint8_t {
    kReady,
    kInvalidCodeSegment,
    kEntryOutsideCode,
    kMisalignedEntry,
    kInvalidInstructionSet,
    kTruncatedInstruction,
    kCodeAddressOverflow
};

inline ThreeDsxArmEntryStatus initializeThreeDsxArmEntry(
        const ThreeDsxInfo& info, std::uint32_t codeBase,
        std::uint32_t entryOffset, ArmInstructionSetState instructionSet,
        ArmCpuState& state) noexcept {
    if (info.codeSize == 0U) return ThreeDsxArmEntryStatus::kInvalidCodeSegment;
    // The entire code segment must fit in the 32-bit guest address space.
    if (static_cast<std::uint64_t>(codeBase) + info.codeSize > (1ULL << 32U))
        return ThreeDsxArmEntryStatus::kCodeAddressOverflow;
    if (entryOffset >= info.codeSize ||
        codeBase > std::numeric_limits<std::uint32_t>::max() - entryOffset)
        return ThreeDsxArmEntryStatus::kEntryOutsideCode;
    if (instructionSet != ArmInstructionSetState::kA32 &&
        instructionSet != ArmInstructionSetState::kThumb)
        return ThreeDsxArmEntryStatus::kInvalidInstructionSet;
    const std::uint32_t alignment =
            instructionSet == ArmInstructionSetState::kA32 ? 4U : 2U;
    const std::uint32_t entryAddress = codeBase + entryOffset;
    if ((entryAddress & (alignment - 1U)) != 0U)
        return ThreeDsxArmEntryStatus::kMisalignedEntry;

    // The first instruction must fit entirely inside the code segment.
    if (info.codeSize - entryOffset < alignment)
        return ThreeDsxArmEntryStatus::kTruncatedInstruction;

    ArmCpuState initial{};
    initial.registers[kArmProgramCounter] = entryAddress;
    writeArmInstructionSetState(initial, instructionSet);
    state = initial;
    return ThreeDsxArmEntryStatus::kReady;
}

} // namespace cyber3ds
