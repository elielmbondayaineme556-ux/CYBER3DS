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


    // CXI execute policy is enforced before instruction decode/CPU mutation.
    CxiProcessImagePlan plan{};
    plan.segments[0] = {0x1000U, 1U, 0x1000U, 0x1000U};
    plan.segments[1] = {0x2000U, 1U, 0x1000U, 0x1000U};
    plan.segments[2] = {0x3000U, 1U, 0x1000U, 0x1000U};
    plan.stackSizeBytes = 0x1000U;
    CxiProcessAccessPolicy policy{};
    assert(policy.initialize(plan, 0x4000U));
    std::array<std::uint8_t, 0x1000U> cxiBytes{};
    ArmMemoryBus cxiMemory(cxiBytes.data(), cxiBytes.size(), nullptr, 0U, 0x1000U);
    assert(cxiMemory.write32(0x1000U, 0xE0810002U));
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));
    const auto allowed = executeArmA32FetchedStep(
            0x1000U, CpuTarget::kArm11, state, cxiMemory, policy);
    assert(allowed.fetchStatus == ArmInstructionFetchStatus::kReady);
    const ArmCpuState beforeDenied = state;
    const auto denied = executeArmA32FetchedStep(
            0x2000U, CpuTarget::kArm11, state, cxiMemory, policy);
    assert(denied.fetchStatus == ArmInstructionFetchStatus::kAccessDenied);
    assert(state.registers == beforeDenied.registers);
    assert(state.cpsr == beforeDenied.cpsr);

    std::cout << "ARM bounded instruction fetch tests passed\\n";
    return 0;
}
