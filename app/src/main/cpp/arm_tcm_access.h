#pragma once

#include "arm_tcm_memory.h"

namespace cyber3ds {

// Address selection helper only. The caller owns both TCM views and must
// update them when CP15 configuration changes. This does not implement
// CP15 enable/load-mode semantics or replace the normal memory bus.
enum class ArmTcmAccessKind { kInstruction, kData };

inline const Arm946TcmMemory* selectArmTcmRead(
        ArmTcmAccessKind access, bool instructionEnabled, bool dataEnabled,
        const Arm946TcmMemory* instruction, const Arm946TcmMemory* data,
        std::uint32_t address, std::size_t width) noexcept {
    if (access == ArmTcmAccessKind::kInstruction) {
        if (instructionEnabled && instruction != nullptr && instruction->valid() &&
            instruction->kind() == Arm946TcmKind::kInstruction &&
            instruction->contains(address, width)) return instruction;
    } else if (access == ArmTcmAccessKind::kData) {
        if (dataEnabled && data != nullptr && data->valid() &&
            data->kind() == Arm946TcmKind::kData &&
            data->contains(address, width)) return data;
    }
    return nullptr;
}

} // namespace cyber3ds
