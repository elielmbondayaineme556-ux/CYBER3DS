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

    // A32 LDR r0, [r1] reads the CYBER3DS-private input-port window.
    const auto buttonsLoad = executeArmA32UnifiedStep(
            0xE5910000U, CpuTarget::kArm11, state, memory);
    std::uint32_t value = 0U;
    assert(buttonsLoad.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(buttonsLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(buttonsLoad.address == 0x1000U);
    assert(readArmRegister(state, 0U, value) && value == 0x25U);

    // A32 LDR r2, [r1, #4] reads packed touch coordinates.
    const auto touchLoad = executeArmA32UnifiedStep(
            0xE5912004U, CpuTarget::kArm11, state, memory);
    assert(touchLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 2U, value));
    assert(value == (123U | (45U << 16U)));

    // A32 LDR r3, [r1, #8] reads the touch-pressed flag.
    const auto statusLoad = executeArmA32UnifiedStep(
            0xE5913008U, CpuTarget::kArm11, state, memory);
    assert(statusLoad.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 1U);

    // Writes to the read-only input port are rejected by the bus.
    assert(writeArmRegister(state, 4U, 0xFFFFFFFFU));
    const auto rejectedStore = executeArmA32UnifiedStep(
            0xE5814000U, CpuTarget::kArm11, state, memory);
    assert(rejectedStore.memoryStatus == ArmMemoryTransferStatus::kMemoryOutOfRange);

    std::cout << "ARM LDR input-port integration tests passed\n";
    return 0;
}
