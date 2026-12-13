#include "arm_program_step.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    // ADD R0, R1, R2 at the initial PC.
    assert(memory.write32(8U, 0xE0810002U));
    assert(writeArmRegister(state, kArmProgramCounter, 8U));
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const auto executed = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(executed.status == ArmProgramStepStatus::kExecuted);
    assert(executed.pcBefore == 8U && executed.pcAfter == 12U);
    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 12U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 12U);

    // ADD EQ is skipped when Z is clear, but the sequential PC still advances.
    assert(memory.write32(12U, 0x00810002U));
    const auto skipped = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(skipped.status == ArmProgramStepStatus::kConditionFailed);
    assert(skipped.pcBefore == 12U && skipped.pcAfter == 16U);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    // Unsupported instruction classes leave PC unchanged.
    assert(memory.write32(16U, 0xE8000000U));
    const auto unsupported = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(unsupported.status == ArmProgramStepStatus::kUnsupportedInstruction);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 16U);

    // Fetch outside the bounded buffer leaves PC unchanged.
    assert(writeArmRegister(state, kArmProgramCounter, 64U));
    const auto outOfRange = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(outOfRange.status == ArmProgramStepStatus::kFetchOutOfRange);
    assert(readArmRegister(state, kArmProgramCounter, value) && value == 64U);

    // A sequential increment past the 32-bit address space is rejected.
    assert(writeArmRegister(state, kArmProgramCounter, 0xFFFFFFFCU));
    const auto overflow = executeArmA32ProgramStep(
            CpuTarget::kArm11, state, memory);
    assert(overflow.status == ArmProgramStepStatus::kProgramCounterOverflow);
    assert(readArmRegister(state, kArmProgramCounter, value) &&
           value == 0xFFFFFFFCU);

    std::cout << "ARM PC-controlled program step tests passed\n";
    return 0;
}
