#include "arm_memory_transfer.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};
    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x12345678U));
    const auto store = executeArmA32MemoryTransfer(0xE5812004U, CpuTarget::kArm11, state, memory);
    assert(store.status == ArmMemoryTransferStatus::kExecuted);
    assert(store.address == 20U && store.value == 0x12345678U && !store.load);
    const auto load = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kArm11, state, memory);
    std::uint32_t value = 0U;
    assert(load.status == ArmMemoryTransferStatus::kExecuted);
    assert(load.address == 20U && load.value == 0x12345678U && load.load);
    assert(readArmRegister(state, 3U, value) && value == 0x12345678U);
    assert(writeArmRegister(state, 3U, 0xCAFEBABEU));
    const auto skipped = executeArmA32MemoryTransfer(0x05913004U, CpuTarget::kArm11, state, memory);
    assert(skipped.status == ArmMemoryTransferStatus::kConditionFailed);
    assert(readArmRegister(state, 3U, value) && value == 0xCAFEBABEU);
    const auto unaligned = executeArmA32MemoryTransfer(0xE5913001U, CpuTarget::kArm11, state, memory);
    assert(unaligned.status == ArmMemoryTransferStatus::kUnalignedAddress);
    assert(writeArmRegister(state, 1U, 60U));
    const auto outOfRange = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kArm11, state, memory);
    assert(outOfRange.status == ArmMemoryTransferStatus::kMemoryOutOfRange);
    assert(writeArmRegister(state, 1U, 0xFFFFFFFCU));
    const auto overflow = executeArmA32MemoryTransfer(0xE5913008U, CpuTarget::kArm11, state, memory);
    assert(overflow.status == ArmMemoryTransferStatus::kAddressOverflow);
    assert(writeArmRegister(state, 1U, 0U));
    const auto underflow = executeArmA32MemoryTransfer(0xE5113004U, CpuTarget::kArm11, state, memory);
    assert(underflow.status == ArmMemoryTransferStatus::kAddressOverflow);
    const auto badTarget = executeArmA32MemoryTransfer(0xE5913004U, CpuTarget::kUnknown, state, memory);
    assert(badTarget.status == ArmMemoryTransferStatus::kUnsupportedTarget);
    const auto unsupported = executeArmA32MemoryTransfer(0xE7D13004U, CpuTarget::kArm11, state, memory);
    assert(unsupported.status == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto pcAccess = executeArmA32MemoryTransfer(0xE591F004U, CpuTarget::kArm11, state, memory);
    assert(pcAccess.status == ArmMemoryTransferStatus::kInvalidRegister);
    std::cout << "ARM bounded memory transfer tests passed\n";
    return 0;
}
