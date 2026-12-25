#include "three_dsx_arm_entry.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace cyber3ds;
    ThreeDsxInfo info{};
    info.codeSize = 0x100U;
    ArmCpuState state{};
    state.registers[0] = 0xDEADBEEFU;
    state.cpsr = 0xF0000000U;

    assert(initializeThreeDsxArmEntry(
            info, 0x00100000U, 0x20U, ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kReady);
    assert(state.registers[kArmProgramCounter] == 0x00100020U);
    assert(state.registers[0] == 0U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);
    assert(state.cpsr == 0U);

    assert(initializeThreeDsxArmEntry(
            info, 0x00100000U, 0x22U, ArmInstructionSetState::kThumb, state) ==
            ThreeDsxArmEntryStatus::kReady);
    assert(state.registers[kArmProgramCounter] == 0x00100022U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    const auto saved = state;
    assert(initializeThreeDsxArmEntry(
            info, 0x00100000U, 0x101U, ArmInstructionSetState::kThumb, state) ==
            ThreeDsxArmEntryStatus::kEntryOutsideCode);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);

    assert(initializeThreeDsxArmEntry(
            info, 0x00100000U, 0x21U, ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kMisalignedEntry);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);

    assert(initializeThreeDsxArmEntry(
            info, 0xFFFFFFF0U, 0x20U, ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kCodeAddressOverflow);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);

    // Reject incomplete instructions without changing the CPU state.
    info.codeSize = 0x23U;
    assert(initializeThreeDsxArmEntry(info, 0x00100000U, 0x20U,
            ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kTruncatedInstruction);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    info.codeSize = 0x21U;
    assert(initializeThreeDsxArmEntry(info, 0x00100000U, 0x20U,
            ArmInstructionSetState::kThumb, state) ==
            ThreeDsxArmEntryStatus::kTruncatedInstruction);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    assert(initializeThreeDsxArmEntry(info, 0x00100000U, 0U,
            static_cast<ArmInstructionSetState>(255U), state) ==
            ThreeDsxArmEntryStatus::kInvalidInstructionSet);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    // Even an in-range entry cannot rescue a segment that wraps the address space.
    info.codeSize = 0x100U;
    assert(initializeThreeDsxArmEntry(info, 0xFFFFFFF0U, 0U,
            ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kCodeAddressOverflow);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    // A segment may end at 2^32, but its final partial instruction must fail.
    info.codeSize = 0x0FU;
    assert(initializeThreeDsxArmEntry(info, 0xFFFFFFF0U, 0xCU,
            ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kTruncatedInstruction);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    info.codeSize = 0x10U;
    assert(initializeThreeDsxArmEntry(info, 0xFFFFFFF0U, 0x10U,
            ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kEntryOutsideCode);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    // A segment ending exactly at the address-space boundary is valid.
    info.codeSize = 0x10U;
    assert(initializeThreeDsxArmEntry(info, 0xFFFFFFF0U, 0xCU,
            ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kReady);
    state = saved;
    info.codeSize = 0U;
    assert(initializeThreeDsxArmEntry(
            info, 0x00100000U, 0U, ArmInstructionSetState::kA32, state) ==
            ThreeDsxArmEntryStatus::kInvalidCodeSegment);
    assert(state.registers == saved.registers && state.cpsr == saved.cpsr);
    return 0;
}
