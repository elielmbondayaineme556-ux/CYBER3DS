#include "arm_thumb_memory.h"
namespace cyber3ds {
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory) noexcept {
    if (readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return ArmThumbExecuteStatus::kInvalidState;
    // Thumb-1 PC-relative literal load: align (instruction address + 4) to 4.
    if ((instruction & 0xF800U) == 0x4800U) {
        const unsigned rd = (instruction >> 8U) & 7U;
        const std::uint32_t pc = state.registers[15];
        if (pc > 0xFFFFFFFBU) return ArmThumbExecuteStatus::kUnsupported;
        const std::uint32_t base = (pc + 4U) & ~3U;
        const std::uint32_t address = base + ((instruction & 0xFFU) * 4U);
        if (address < base) return ArmThumbExecuteStatus::kUnsupported;
        std::uint32_t value = 0U;
        if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kUnsupported;
        state.registers[rd] = value;
        return ArmThumbExecuteStatus::kExecuted;
    }
    // Thumb-1 register-offset load/store, including signed byte/halfword loads.
    if ((instruction & 0xF000U) == 0x5000U) {
        const unsigned rd = instruction & 7U;
        const unsigned rb = (instruction >> 3U) & 7U;
        const unsigned ro = (instruction >> 6U) & 7U;
        const unsigned op = (instruction >> 9U) & 7U;
        const std::uint32_t base = state.registers[rb];
        const std::uint32_t address = base + state.registers[ro];
        if (address < base) return ArmThumbExecuteStatus::kUnsupported;
        if ((op == 0U || op == 4U) && (address & 3U) != 0U)
            return ArmThumbExecuteStatus::kUnsupported;
        if ((op == 1U || op == 5U || op == 7U) && (address & 1U) != 0U)
            return ArmThumbExecuteStatus::kUnsupported;
        std::uint8_t byte = 0U;
        std::uint16_t half = 0U;
        std::uint32_t word = 0U;
        switch (op) {
            case 0U: if (!memory.write32(address, state.registers[rd])) return ArmThumbExecuteStatus::kUnsupported; break;
            case 1U: if (!memory.write16(address, static_cast<std::uint16_t>(state.registers[rd]))) return ArmThumbExecuteStatus::kUnsupported; break;
            case 2U: if (!memory.write8(address, static_cast<std::uint8_t>(state.registers[rd]))) return ArmThumbExecuteStatus::kUnsupported; break;
            case 3U:
                if (!memory.read8(address, byte)) return ArmThumbExecuteStatus::kUnsupported;
                state.registers[rd] = (byte & 0x80U) ? (0xFFFFFF00U | byte) : byte; break;
            case 4U:
                if (!memory.read32(address, word)) return ArmThumbExecuteStatus::kUnsupported;
                state.registers[rd] = word; break;
            case 5U:
                if (!memory.read16(address, half)) return ArmThumbExecuteStatus::kUnsupported;
                state.registers[rd] = half; break;
            case 6U:
                if (!memory.read8(address, byte)) return ArmThumbExecuteStatus::kUnsupported;
                state.registers[rd] = byte; break;
            case 7U:
                if (!memory.read16(address, half)) return ArmThumbExecuteStatus::kUnsupported;
                state.registers[rd] = (half & 0x8000U) ? (0xFFFF0000U | half) : half; break;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }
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
