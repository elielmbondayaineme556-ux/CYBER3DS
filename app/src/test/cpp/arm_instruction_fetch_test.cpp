#include "arm_instruction_fetch.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    // Store one supported ADD instruction at address 8 (little-endian).
    assert(memory.write32(8U, 0xE0810002U));
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const auto fetched = executeArmA32FetchedStep(
            8U, CpuTarget::kArm11, state, memory);
    assert(fetched.fetchStatus == ArmInstructionFetchStatus::kReady);
    assert(fetched.instructionAddress == 8U);
    assert(fetched.instructionWord == 0xE0810002U);
    assert(fetched.step.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(fetched.step.executionStatus == ArmExecutionStatus::kExecuted);
    std::uint32_t result = 0U;
    assert(readArmRegister(state, 0U, result) && result == 12U);

    // A fetch failure must not modify CPU state.
    const ArmCpuState beforeUnaligned = state;
    const auto unaligned = executeArmA32FetchedStep(
            3U, CpuTarget::kArm11, state, memory);
    assert(unaligned.fetchStatus ==
            ArmInstructionFetchStatus::kUnalignedAddress);
    assert(state.registers == beforeUnaligned.registers);
    assert(state.cpsr == beforeUnaligned.cpsr);

    const ArmCpuState beforeOutOfRange = state;
    const auto outOfRange = executeArmA32FetchedStep(
            64U, CpuTarget::kArm11, state, memory);
    assert(outOfRange.fetchStatus ==
            ArmInstructionFetchStatus::kMemoryOutOfRange);
    assert(state.registers == beforeOutOfRange.registers);
    assert(state.cpsr == beforeOutOfRange.cpsr);

    // The final aligned word is valid: bytes 60..63 fit exactly.
    const auto finalWord = executeArmA32FetchedStep(
            60U, CpuTarget::kArm11, state, memory);
    assert(finalWord.fetchStatus == ArmInstructionFetchStatus::kReady);
    assert(finalWord.instructionAddress == 60U);
    assert(finalWord.instructionWord == 0U);

    // ARM9 must not execute from a read-only, non-executable region.
    memory.setArm9Protection({0U, 4096ULL, true}, {true, true, false});
    const ArmCpuState beforeDenied = state;
    const auto denied = executeArmA32FetchedStep(8U, CpuTarget::kArm9, state, memory);
    assert(denied.fetchStatus == ArmInstructionFetchStatus::kExecuteDenied);
    assert(state.registers == beforeDenied.registers && state.cpsr == beforeDenied.cpsr);
    const auto missing = executeArmA32FetchedStep(64U, CpuTarget::kArm9, state, memory);
    assert(missing.fetchStatus == ArmInstructionFetchStatus::kMemoryOutOfRange);
    assert(state.registers == beforeDenied.registers && state.cpsr == beforeDenied.cpsr);
    memory.setArm9Protection({0U, 4096ULL, true}, {true, false, true});
    const auto allowed = executeArmA32FetchedStep(8U, CpuTarget::kArm9, state, memory);
    assert(allowed.fetchStatus == ArmInstructionFetchStatus::kReady);
    // A region may cover an address that has no complete backing word.
    const ArmCpuState beforeMissing = state;
    const auto missingAfterAllow = executeArmA32FetchedStep(64U, CpuTarget::kArm9, state, memory);
    assert(missingAfterAllow.fetchStatus == ArmInstructionFetchStatus::kMemoryOutOfRange);
    assert(missingAfterAllow.instructionWord == 0U);
    assert(state.registers == beforeMissing.registers && state.cpsr == beforeMissing.cpsr);

    // The optional ARM9 policy must not deny ARM11 instruction fetch.
    memory.setArm9Protection({0U, 4096ULL, true}, {true, true, false});
    const auto arm11 = executeArmA32FetchedStep(8U, CpuTarget::kArm11, state, memory);
    assert(arm11.fetchStatus == ArmInstructionFetchStatus::kReady);
    memory.clearArm9Protection();

    std::cout << "ARM bounded instruction fetch tests passed\n";
    return 0;
}
