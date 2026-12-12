#pragma once
#include "arm_cpu_state.h"
#include "arm_memory_bus.h"
#include "cpu_module.h"
#include <cstdint>
namespace cyber3ds {
enum class ArmMemoryTransferStatus : std::uint8_t {
    kExecuted = 0, kConditionFailed = 1, kUnsupportedTarget = 2,
    kUnsupportedEncoding = 3, kInvalidRegister = 4, kAddressOverflow = 5,
    kUnalignedAddress = 6, kMemoryOutOfRange = 7
};
struct ArmMemoryTransferResult {
    ArmMemoryTransferStatus status;
    std::uint32_t address;
    std::uint32_t value;
    bool load;
};
// Executes one limited A32 immediate, pre-indexed, word LDR/STR.
// No writeback, byte transfers, register offsets, PC access, or full MMU.
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;
}  // namespace cyber3ds
