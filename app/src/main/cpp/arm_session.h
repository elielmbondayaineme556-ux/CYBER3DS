#pragma once
#include "arm_raw_program_loader.h"
#include "arm_mixed_program_run.h"

namespace cyber3ds {

// Prepare a fresh test session. All buffers remain caller-owned and must
// outlive the bus. Code is mapped read-only; RAM is writable. On failure,
// the output bus, CPU state and code buffer are unchanged.
enum class ArmSessionStatus : std::uint8_t {
    kReady, kInvalidMemoryMap, kInvalidProgram
};

inline ArmSessionStatus prepareArmSession(
        const std::uint8_t* program, std::size_t length,
        std::uint8_t* code, std::size_t codeCapacity, std::uint32_t codeBase,
        std::uint32_t entry, ArmInstructionSetState instructionSet,
        std::uint8_t* ram, std::size_t ramSize, std::uint32_t ramBase,
        ArmMemoryBus& bus, ArmCpuState& state) noexcept {
    if (!ram || ramSize == 0U || ramSize - 1U > 0xFFFFFFFFU - ramBase)
        return ArmSessionStatus::kInvalidMemoryMap;
    // Only loaded bytes are mapped: unused capacity must not be executable.
    if (length == 0U || length > codeCapacity)
        return ArmSessionStatus::kInvalidProgram;
    // Distinct guest banks must not alias the same host storage: otherwise
    // writable RAM could modify the supposedly read-only code bank.
    if (!code) return ArmSessionStatus::kInvalidProgram;
    const auto codeStart = reinterpret_cast<std::uintptr_t>(code);
    const auto ramStart = reinterpret_cast<std::uintptr_t>(ram);
    if ((codeStart <= ramStart && ramStart - codeStart < length) ||
        (ramStart <= codeStart && codeStart - ramStart < ramSize))
        return ArmSessionStatus::kInvalidMemoryMap;
    ArmMemoryBus candidate(ram, ramSize, nullptr, 0U, ramBase);
    if (!candidate.mapBank(code, length, codeBase, false))
        return ArmSessionStatus::kInvalidMemoryMap;
    ArmCpuState initial{};
    if (loadArmRawProgram(program, length, code, codeCapacity, codeBase,
                          entry, instructionSet, initial) != ArmRawLoadStatus::kLoaded)
        return ArmSessionStatus::kInvalidProgram;
    bus = candidate;
    state = initial;
    return ArmSessionStatus::kReady;
}

// Run an already prepared session for a bounded number of instructions.
// The caller retains state for inspection or a subsequent run.
inline ArmMixedProgramRunResult runArmSession(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& bus,
        std::uint32_t maxSteps) noexcept {
    return runArmMixedProgram(target, state, bus, maxSteps);
}

} // namespace cyber3ds
