#include "arm_unified_step.h"
#include "input_port.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    InputState buttons;
    TouchInput touch;
    buttons.setButtons(0x25U);
    assert(touch.update(123U, 45U, true));
    const InputSnapshot snapshot = captureInputSnapshot(buttons, touch);
    const InputPort port(snapshot);

    ArmMemoryBus memory(nullptr, 0U, &port, 0x1000U);
    ArmCpuState state{};
    assert(writeArmRegister(state, 1U, 0x1000U));

    // ARM11 reads the private prototype input window through A32 LDR.
    const auto buttonsLoad = executeArmA32UnifiedStep(
            0xE5910000U, CpuTarget::kArm11, state, memory);
    std::uint32_t value = 0U;
    assert(buttonsLoad.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(buttonsLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(buttonsLoad.address == 0x1000U);
    assert(readArmRegister(state, 0U, value) && value == 0x25U);

    const auto touchLoad = executeArmA32UnifiedStep(
            0xE5912004U, CpuTarget::kArm11, state, memory);
    assert(touchLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 2U, value));
    assert(value == (123U | (45U << 16U)));

    const auto statusLoad = executeArmA32UnifiedStep(
            0xE5913008U, CpuTarget::kArm11, state, memory);
    assert(statusLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 1U);

    // ARM9 follows the same bounded test mapping in this prototype.
    ArmCpuState arm9State{};
    assert(writeArmRegister(arm9State, 1U, 0x1000U));
    const auto arm9Load = executeArmA32UnifiedStep(
            0xE5916000U, CpuTarget::kArm9, arm9State, memory);
    assert(arm9Load.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(arm9State, 6U, value) && value == 0x25U);

    // An unaligned LDR must be rejected without changing its destination.
    assert(writeArmRegister(state, 5U, 0xAABBCCDDU));
    const auto unalignedLoad = executeArmA32UnifiedStep(
            0xE5915001U, CpuTarget::kArm11, state, memory);
    assert(unalignedLoad.memoryStatus == ArmMemoryTransferStatus::kUnalignedAddress);
    assert(readArmRegister(state, 5U, value) && value == 0xAABBCCDDU);

    // The input window is read-only.
    assert(writeArmRegister(state, 4U, 0xFFFFFFFFU));
    const auto rejectedStore = executeArmA32UnifiedStep(
            0xE5814000U, CpuTarget::kArm11, state, memory);
    assert(rejectedStore.memoryStatus == ArmMemoryTransferStatus::kMemoryOutOfRange);

    std::cout << "ARM input-port transfer integration tests passed\n";
    return 0;
}
