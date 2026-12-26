#pragma once
#include "cxi_segment_mapping.h"
#include "arm_stack_init.h"
#include "arm_interrupt_program_run.h"

namespace cyber3ds {

// Prepare an already populated image for ARM execution. All backing remains
// caller-owned. This does not implement the 3DS startup ABI or launch a game.
enum class CxiSessionStatus : std::uint8_t {
    kReady, kInvalidEntry, kInvalidMapping, kInvalidStack
};

inline CxiSessionStatus prepareCxiSession(
        const CxiProcessImagePlan& plan,
        const std::array<CxiSegmentBacking, 3U>& backing,
        CxiSegmentBacking stack, std::uint32_t stackBase,
        std::uint32_t entry, ArmInstructionSetState instructionSet,
        ArmMemoryBus& bus, ArmCpuState& state,
        ArmExceptionContext& exceptions) noexcept {
    const bool thumb = instructionSet == ArmInstructionSetState::kThumb;
    if (!thumb && instructionSet != ArmInstructionSetState::kA32)
        return CxiSessionStatus::kInvalidEntry;
    const auto& code = plan.segments[0U];
    const std::uint32_t width = thumb ? 2U : 4U;
    if ((entry & (width - 1U)) != 0U || entry < code.virtualAddress ||
        static_cast<std::uint64_t>(entry - code.virtualAddress) + width > code.byteSize)
        return CxiSessionStatus::kInvalidEntry;

    ArmMemoryBus candidate(nullptr, 0U);
    if (!mapCxiSegmentsWithStack(plan, backing, stack, stackBase, candidate))
        return CxiSessionStatus::kInvalidMapping;
    const auto top = static_cast<std::uint64_t>(stackBase) + stack.size;
    if (top > UINT32_MAX) return CxiSessionStatus::kInvalidStack;
    ArmCpuState initial{};
    initial.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSystem);
    writeArmInstructionSetState(initial, instructionSet);
    initial.registers[kArmProgramCounter] = entry;
    if (initializeArmStack(initial, candidate, static_cast<std::uint32_t>(top)) !=
        ArmStackInitStatus::kReady) return CxiSessionStatus::kInvalidStack;
    bus = candidate;
    state = initial;
    exceptions = ArmExceptionContext{};
    return CxiSessionStatus::kReady;
}

} // namespace cyber3ds
