#include "arm_branch.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    ArmCpuState state{};

    // B from address 0x100: PC pipeline base 0x108, imm24=2 => 0x110.
    auto branch = executeArmA32Branch(
            0x100U, 0xEA000002U, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kExecuted);
    assert(branch.targetAddress == 0x110U);

    // BL stores the sequential return address in LR.
    branch = executeArmA32Branch(
            0x100U, 0xEB000002U, CpuTarget::kArm11, state);
    std::uint32_t value = 0U;
    assert(branch.status == ArmBranchStatus::kExecuted);
    assert(branch.targetAddress == 0x110U);
    assert(readArmRegister(state, 14U, value) && value == 0x104U);

    // Negative displacement is sign-extended.
    branch = executeArmA32Branch(
            0x100U, 0xEAFFFFFEU, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kExecuted);
    assert(branch.targetAddress == 0x100U);

    // EQ branch is skipped when Z is clear.
    branch = executeArmA32Branch(
            0x100U, 0x0A000002U, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kConditionFailed);

    branch = executeArmA32Branch(
            0x100U, 0xFA000000U, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kInvalidCondition);

    branch = executeArmA32Branch(
            0x100U, 0xE8000000U, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kInvalidEncoding);

    branch = executeArmA32Branch(
            0x100U, 0xEA000000U, static_cast<CpuTarget>(99), state);
    assert(branch.status == ArmBranchStatus::kUnsupportedTarget);

    // A negative branch beyond address zero is rejected.
    branch = executeArmA32Branch(
            0U, 0xEA800000U, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kAddressOutOfRange);

    // Link overflow is rejected without changing LR.
    assert(writeArmRegister(state, 14U, 0x55U));
    branch = executeArmA32Branch(
            0xFFFFFFFCU, 0xEBFFFFFEU, CpuTarget::kArm11, state);
    assert(branch.status == ArmBranchStatus::kLinkAddressOutOfRange);
    assert(readArmRegister(state, 14U, value) && value == 0x55U);

    // BLX Rm (ARMv5T+) enters Thumb and stores a Thumb return address.
    state.registers[4] = 0x00000121U;
    auto blx = executeArmA32BranchLinkExchange(
            0x200U, 0xF12FFF34U, CpuTarget::kArm11, state);
    assert(blx.status == ArmBranchStatus::kExecuted);
    assert(blx.targetAddress == 0x120U);
    assert(state.registers[kArmProgramCounter] == 0x120U);
    assert(state.registers[14] == 0x205U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // BLX Rm can also enter ARM state; the return address remains Thumb-tagged.
    state.registers[4] = 0x00000144U;
    blx = executeArmA32BranchLinkExchange(
            0x300U, 0xF12FFF34U, CpuTarget::kArm9, state);
    assert(blx.status == ArmBranchStatus::kExecuted);
    assert(blx.targetAddress == 0x144U);
    assert(state.registers[14] == 0x305U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // R15 is unpredictable as BLX Rm; reject it atomically.
    state.registers[kArmProgramCounter] = 0x400U;
    const auto beforeBlxRegisters = state.registers;
    const auto beforeBlxCpsr = state.cpsr;
    blx = executeArmA32BranchLinkExchange(
            0x400U, 0xF12FFF3FU, CpuTarget::kArm11, state);
    assert(blx.status == ArmBranchStatus::kInvalidEncoding);
    assert(state.registers == beforeBlxRegisters);
    assert(state.cpsr == beforeBlxCpsr);

    std::cout << "ARM bounded branch tests passed\n";
    return 0;
}
