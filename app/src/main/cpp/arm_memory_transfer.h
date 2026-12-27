#pragma once
#include "arm_cpu_state.h"
#include "arm_memory_bus.h"
#include "arm_tcm_bus_view.h"
#include "cpu_module.h"
#include "cxi_process_access_policy.h"
#include <cstdint>
namespace cyber3ds {
enum class ArmMemoryTransferStatus : std::uint8_t {
    kExecuted = 0, kConditionFailed = 1, kUnsupportedTarget = 2,
    kUnsupportedEncoding = 3, kInvalidRegister = 4, kAddressOverflow = 5,
    kUnalignedAddress = 6, kMemoryOutOfRange = 7, kAccessDenied = 8
};
struct ArmMemoryTransferResult {
    ArmMemoryTransferStatus status;
    std::uint32_t address;
    std::uint32_t value;
    bool load;
};
// Executes bounded A32 memory-transfer subsets:
// - LDR/STR word and byte transfers, with immediate/register offsets and
//   immediate shifts (LSL, LSR, ASR, ROR, RRX).
// - LDRH/STRH, LDRSB and LDRSH extra transfers, with immediate/register
//   offsets and pre/post-index addressing.
// - LDM/STM multiple transfers (bounded register-list subset).
// Unprivileged forms, PC operands, register-specified shifts, unsupported
// encodings, and full MMU translation are intentionally not implemented.
// Address checks are bounded to the mapped memory bus; this is not yet a
// complete ARM9/ARM11 memory system or hardware-accurate bus model.
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory) noexcept;
// CXI policy-checked A32 data path. Callers must opt in with a process policy.
ArmMemoryTransferResult executeArmA32MemoryTransfer(
        std::uint32_t instructionWord, CpuTarget target,
        ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;
// Experimental TCM-aware data path; caller supplies enabled TCM views.
ArmMemoryTransferResult executeArmA32TcmMemoryTransfer(
        std::uint32_t instructionWord, CpuTarget target, ArmCpuState& state,
        ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept;
}  // namespace cyber3ds
