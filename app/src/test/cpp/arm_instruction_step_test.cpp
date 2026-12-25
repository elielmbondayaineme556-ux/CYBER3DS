#include "arm_instruction_step.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;

    ArmCpuState state{};
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));

    const ArmInstructionStepResult add =
            executeArmA32Instruction(0xE0810002U, CpuTarget::kArm11, state);
    assert(add.decode_status == ArmDecodeStatus::kDecoded);
    assert(add.execution_status == ArmExecutionStatus::kExecuted);
    assert(add.value == 12U);
    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 12U);

    const ArmInstructionStepResult compare =
            executeArmA32Instruction(0xE350000CU, CpuTarget::kArm11, state);
    assert(compare.decode_status == ArmDecodeStatus::kDecoded);
    assert(compare.execution_status == ArmExecutionStatus::kExecuted);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const std::uint32_t before = state.registers[4U];
    const ArmInstructionStepResult skipped =
            executeArmA32Instruction(0x03A04009U, CpuTarget::kArm11, state);
    assert(skipped.decode_status == ArmDecodeStatus::kDecoded);
    assert(skipped.execution_status == ArmExecutionStatus::kConditionFailed);
    assert(state.registers[4U] == before);

    const ArmInstructionStepResult unsupported =
            executeArmA32Instruction(0xE0810002U, CpuTarget::kUnknown, state);
    assert(unsupported.decode_status == ArmDecodeStatus::kUnsupportedTarget);
    assert(unsupported.execution_status == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers[0U] == 12U);

    // A failed condition or unsupported target must not mutate any register or CPSR.
    const ArmCpuState snapshot = state;
    const auto skippedAgain = executeArmA32Instruction(0x03A04009U, CpuTarget::kArm11, state);
    assert(skippedAgain.execution_status == ArmExecutionStatus::kConditionFailed);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);
    const auto rejected = executeArmA32Instruction(0xE0810002U, CpuTarget::kUnknown, state);
    assert(rejected.decode_status == ArmDecodeStatus::kUnsupportedTarget);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);

    // Invalid condition and unsupported instruction formats must be atomic too.
    const auto invalidCondition = executeArmA32Instruction(0xF0810002U, CpuTarget::kArm11, state);
    assert(invalidCondition.decode_status == ArmDecodeStatus::kInvalidCondition);
    assert(invalidCondition.execution_status == ArmExecutionStatus::kInvalidInstruction);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);
    const auto unsupportedFormat = executeArmA32Instruction(0xEA000000U, CpuTarget::kArm11, state);
    assert(unsupportedFormat.decode_status == ArmDecodeStatus::kUnsupportedEncoding);
    assert(unsupportedFormat.execution_status == ArmExecutionStatus::kInvalidInstruction);
    for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
    assert(state.cpsr == snapshot.cpsr);

    // Unsupported PC operands must not partially update architectural state.
    const std::uint32_t pcOperands[] = {
        0xE3A0F001U, // MOV pc, #1
        0xE28F0001U, // ADD r0, pc, #1
        0xE1A0000FU, // MOV r0, pc
        0xE1A00F12U  // MOV r0, r2, LSL pc
    };
    for (const auto word : pcOperands) {
        const auto result = executeArmA32Instruction(word, CpuTarget::kArm11, state);
        assert(result.decode_status == ArmDecodeStatus::kDecoded);
        assert(result.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
        for (unsigned i = 0; i < 16U; ++i) assert(state.registers[i] == snapshot.registers[i]);
        assert(state.cpsr == snapshot.cpsr);
    }

    // A32 arithmetic must propagate carry between consecutive instructions.
    ArmCpuState chain{};
    writeArmRegister(chain, 1U, 0xFFFFFFFFU);
    writeArmRegister(chain, 2U, 1U);
    auto first = executeArmA32Instruction(0xE0910002U, CpuTarget::kArm11, chain); // ADDS
    assert(first.execution_status == ArmExecutionStatus::kExecuted && first.value == 0U);
    assert(readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(chain, ArmStatusFlag::Zero));
    auto second = executeArmA32Instruction(0xE2B03000U, CpuTarget::kArm11, chain); // ADCS
    assert(second.execution_status == ArmExecutionStatus::kExecuted && second.value == 1U);
    assert(!readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(chain, ArmStatusFlag::Zero));
    auto third = executeArmA32Instruction(0xE2D34000U, CpuTarget::kArm11, chain); // SBCS
    assert(third.execution_status == ArmExecutionStatus::kExecuted && third.value == 0U);
    assert(readArmStatusFlag(chain, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(chain, ArmStatusFlag::Zero));

    // A32 instructions must not execute while CPSR selects Thumb.
    ArmCpuState thumb{};
    writeArmInstructionSetState(thumb, ArmInstructionSetState::kThumb);
    const ArmCpuState thumbSnapshot = thumb;
    const auto thumbRejected = executeArmA32Instruction(0xE3A00001U, CpuTarget::kArm11, thumb);
    assert(thumbRejected.decode_status == ArmDecodeStatus::kDecoded);
    assert(thumbRejected.execution_status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(thumb.registers == thumbSnapshot.registers && thumb.cpsr == thumbSnapshot.cpsr);
    writeArmInstructionSetState(thumb, ArmInstructionSetState::kA32);
    const auto resumed = executeArmA32Instruction(0xE3A00001U, CpuTarget::kArm11, thumb);
    assert(resumed.execution_status == ArmExecutionStatus::kExecuted && thumb.registers[0] == 1U);

    std::cout << "ARM A32 single-step pipeline tests passed\n";
    return 0;
}
