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
// Executes a bounded A32 LDR/STR subset: word or byte transfers, pre-indexed
// or post-indexed addressing, immediate/register offsets, and immediate shifts
// (LSL, LSR, ASR, ROR and RRX). Supports pre-indexed writeback; rejects
// unprivileged transfers, base/destination overlap when updating the base,
// register-specified shifts, PC access, and full MMU.
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;
}  // namespace cyber3ds
