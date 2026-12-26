#pragma once
#include "arm_cpu_state.h"
#include "cxi_arm_memory_view.h"

namespace cyber3ds {
enum class CxiArmEntryStatus { kReady, kInvalidImage, kInvalidEntry, kInvalidSet };

/* Initialize only a bounded CPU state. Entry and instruction set are supplied
   explicitly by the caller; stack, ABI and kernel setup are not implemented. */
inline CxiArmEntryStatus initializeCxiArmEntry(
        const CxiLoadedProcessImage& image, CxiArmMemoryView& memory,
        std::uint32_t entry, ArmInstructionSetState set, ArmCpuState& out) noexcept {
    if (!memory.valid() || image.segments[0].byteSize == 0U)
        return CxiArmEntryStatus::kInvalidImage;
    if (set != ArmInstructionSetState::kA32 && set != ArmInstructionSetState::kThumb)
        return CxiArmEntryStatus::kInvalidSet;
    const std::uint32_t width = set == ArmInstructionSetState::kA32 ? 4U : 2U;
    const auto& code = image.segments[0];
    if ((entry & (width - 1U)) || entry < code.virtualAddress ||
        static_cast<std::uint64_t>(entry) + width >
            static_cast<std::uint64_t>(code.virtualAddress) + code.byteSize)
        return CxiArmEntryStatus::kInvalidEntry;
    ArmCpuState initial{};
    initial.registers[kArmProgramCounter] = entry;
    initial.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kUser);
    if (set == ArmInstructionSetState::kThumb) initial.cpsr |= kArmCpsrThumbStateMask;
    out = initial;
    return CxiArmEntryStatus::kReady;
}
} // namespace cyber3ds
