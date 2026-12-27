#include "cxi_arm_entry.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 8> bytes{};
    CxiLoadedProcessImage image{};
    image.segments[0] = {0x100000, 8, 0};
    image.segments[1].imageOffsetBytes = 8;
    image.segments[2].imageOffsetBytes = 8;
    image.codeBytes = 8;
    image.bssOffsetBytes = 8;
    CxiArmMemoryView view(image, bytes.data(), bytes.size());
    assert(view.valid());
    ArmCpuState state{};
    assert(initializeCxiArmEntry(image, view, 0x100000, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kReady);
    assert(state.registers[kArmProgramCounter] == 0x100000);
    assert(state.cpsr == 0x10);
    assert(initializeCxiArmEntry(image, view, 0x100006, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kReady);
    assert(state.cpsr == 0x30 && state.registers[kArmProgramCounter] == 0x100006);
    assert(initializeCxiArmEntry(image, view, 0x100006, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x100008, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x0FFFFC, ArmInstructionSetState::kA32, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(initializeCxiArmEntry(image, view, 0x100001, ArmInstructionSetState::kThumb, state) == CxiArmEntryStatus::kInvalidEntry);
    assert(state.cpsr == 0x30 && state.registers[kArmProgramCounter] == 0x100006);
    assert(initializeCxiArmEntry(image, view, 0x100000, static_cast<ArmInstructionSetState>(9), state) == CxiArmEntryStatus::kInvalidSet);
    return 0;
}
