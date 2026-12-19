#include "arm_thumb_memory.h"
namespace cyber3ds {
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return ArmThumbExecuteStatus::kInvalidState;
    // Thumb-1 SP-relative word load/store (LDR/STR Rd, [SP, #imm8*4]).
    if ((instruction & 0xF000U) == 0x9000U) {
        const unsigned rd = (instruction >> 8U) & 7U;
        const std::uint32_t offset = (instruction & 0xFFU) * 4U;
        const std::uint32_t sp = state.registers[13];
        const std::uint32_t address = sp + offset;
        if (address < sp || (address & 3U) != 0U)
            return ArmThumbExecuteStatus::kUnsupported;
        if ((instruction & 0x0800U) != 0U) {
            std::uint32_t value = 0U;
            if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kUnsupported;
            state.registers[rd] = value;
        } else if (!memory.write32(address, state.registers[rd])) {
            return ArmThumbExecuteStatus::kUnsupported;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }
    if ((instruction & 0xF000U) == 0x7000U) {
        const unsigned rd = instruction & 7U;
        const unsigned rb = (instruction >> 3U) & 7U;
        const std::uint32_t offset = (instruction >> 6U) & 31U;
        const std::uint32_t address = state.registers[rb] + offset;
        if (address < state.registers[rb]) return ArmThumbExecuteStatus::kUnsupported;
        if ((instruction & 0x0800U) != 0U) {
            std::uint8_t value = 0U;
            if (!memory.read8(address, value)) return ArmThumbExecuteStatus::kUnsupported;
            state.registers[rd] = value;
        } else if (!memory.write8(address, static_cast<std::uint8_t>(state.registers[rd]))) {
            return ArmThumbExecuteStatus::kUnsupported;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }
    if ((instruction & 0xF000U) == 0x8000U) {
        const unsigned rd = instruction & 7U;
        const unsigned rb = (instruction >> 3U) & 7U;
        const std::uint32_t offset = ((instruction >> 6U) & 31U) * 2U;
        const std::uint32_t address = state.registers[rb] + offset;
        if (address < state.registers[rb] || (address & 1U) != 0U)
            return ArmThumbExecuteStatus::kUnsupported;
        if ((instruction & 0x0800U) != 0U) {
            std::uint16_t value = 0U;
            if (!memory.read16(address, value)) return ArmThumbExecuteStatus::kUnsupported;
            state.registers[rd] = value;
        } else if (!memory.write16(address, static_cast<std::uint16_t>(state.registers[rd]))) {
            return ArmThumbExecuteStatus::kUnsupported;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }
    if ((instruction & 0xF000U) != 0x6000U)
        return ArmThumbExecuteStatus::kUnsupported;
    const unsigned rd = instruction & 7U;
    const unsigned rb = (instruction >> 3U) & 7U;
    const std::uint32_t offset = ((instruction >> 6U) & 31U) * 4U;
    const std::uint32_t address = state.registers[rb] + offset;
    if (address < state.registers[rb] || (address & 3U) != 0U)
        return ArmThumbExecuteStatus::kUnsupported;
    if ((instruction & 0x0800U) != 0U) {
        std::uint32_t value = 0U;
        if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kUnsupported;
        state.registers[rd] = value;
    } else {
        if (!memory.write32(address, state.registers[rd]))
            return ArmThumbExecuteStatus::kUnsupported;
    }
    return ArmThumbExecuteStatus::kExecuted;
}
}
