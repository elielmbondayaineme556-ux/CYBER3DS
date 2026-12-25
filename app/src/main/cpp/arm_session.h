#pragma once
#include "arm_raw_program_loader.h"
#include "arm_interrupt_program_run.h"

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

// Prepare a session that also owns the architectural exception-bank context.
// The legacy preparation API remains unchanged; this overload resets exception
// state only after the program and memory map have been validated successfully.
inline ArmSessionStatus prepareArmInterruptSession(
        const std::uint8_t* program, std::size_t length,
        std::uint8_t* code, std::size_t codeCapacity, std::uint32_t codeBase,
        std::uint32_t entry, ArmInstructionSetState instructionSet,
        std::uint8_t* ram, std::size_t ramSize, std::uint32_t ramBase,
        ArmMemoryBus& bus, ArmCpuState& state,
        ArmExceptionContext& exceptions) noexcept {
    ArmMemoryBus candidateBus(nullptr, 0U);
    ArmCpuState candidateState{};
    const auto status = prepareArmSession(program, length, code, codeCapacity,
            codeBase, entry, instructionSet, ram, ramSize, ramBase,
            candidateBus, candidateState);
    if (status != ArmSessionStatus::kReady) return status;
    // A fresh interrupt-aware execution context must begin in a valid
    // privileged mode so IRQ/FIQ entry has a defined architectural source
    // mode and can later restore it through the target mode's SPSR.
    candidateState.cpsr = (candidateState.cpsr & ~0x1FU) | 0x1FU;
    bus = candidateBus;
    state = candidateState;
    exceptions = ArmExceptionContext{};
    return ArmSessionStatus::kReady;
}

// Execute a prepared session with one interrupt-line sample per cycle.
// Exception entry/return and instruction execution share the same CPU state
// and bank context for the lifetime of the session.
inline ArmInterruptRunResult runArmInterruptSession(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& bus,
        ArmExceptionContext& exceptions, const ArmInterruptLines* lineSamples,
        std::size_t lineSampleCount, std::uint32_t maxCycles,
        std::uint32_t vectorBase, bool stopOnSoftwareInterrupt = false) noexcept {
    return runArmWithInterrupts(target, state, bus, exceptions, lineSamples,
            lineSampleCount, maxCycles, vectorBase, stopOnSoftwareInterrupt);
}

// Run an already prepared session for a bounded number of instructions.
// The caller retains state for inspection or a subsequent run.
inline ArmMixedProgramRunResult runArmSession(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& bus,
        std::uint32_t maxSteps) noexcept {
    return runArmMixedProgram(target, state, bus, maxSteps);
}

} // namespace cyber3ds
