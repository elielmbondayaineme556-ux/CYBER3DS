#pragma once
#include "arm_cpu_state.h"
#include "arm_memory_bus.h"
#include "arm_tcm_bus_view.h"
#include "arm_thumb_executor.h"
#include "cxi_process_access_policy.h"
namespace cyber3ds {
// Thumb-1 immediate word, byte, halfword and SP-relative LDR/STR. Rejects unaligned words and halfwords and out-of-range accesses.
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory) noexcept;
// CXI policy-checked Thumb data path. Callers must opt in with a process policy.
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept;
// Experimental TCM data routing; instruction execution remains caller-controlled.
ArmThumbExecuteStatus executeArmThumbTcmMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept;
}
