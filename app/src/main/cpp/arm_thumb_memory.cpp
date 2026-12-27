#include "arm_thumb_memory.h"
namespace cyber3ds {
namespace {
struct ThumbPolicyMemory {
    ArmMemoryBus& memory;
    const CxiProcessAccessPolicy& policy;
    bool read8(std::uint32_t a, std::uint8_t& v) noexcept {
        return policy.allows(a, 1U, CxiGuestAccess::kRead) && memory.read8(a, v);
    }
    bool read16(std::uint32_t a, std::uint16_t& v) noexcept {
        return policy.allows(a, 2U, CxiGuestAccess::kRead) && memory.read16(a, v);
    }
    bool read32(std::uint32_t a, std::uint32_t& v) noexcept {
        return policy.allows(a, 4U, CxiGuestAccess::kRead) && memory.read32(a, v);
    }
    bool canWrite32(std::uint32_t a) noexcept {
        return policy.allows(a, 4U, CxiGuestAccess::kWrite) && memory.canWrite32(a);
    }
    bool write8(std::uint32_t a, std::uint8_t v) noexcept {
        return policy.allows(a, 1U, CxiGuestAccess::kWrite) && memory.write8(a, v);
    }
    bool write16(std::uint32_t a, std::uint16_t v) noexcept {
        return policy.allows(a, 2U, CxiGuestAccess::kWrite) && memory.write16(a, v);
    }
    bool write32(std::uint32_t a, std::uint32_t v) noexcept {
        return policy.allows(a, 4U, CxiGuestAccess::kWrite) && memory.write32(a, v);
    }
};
struct ThumbTcmDataView {
    ArmTcmBusReadView& reads;
    ArmTcmBusWriteView& writes;
    bool read8(std::uint32_t a, std::uint8_t& v) noexcept { return reads.read8(ArmTcmAccessKind::kData, a, v); }
    bool read16(std::uint32_t a, std::uint16_t& v) noexcept { return reads.read16(ArmTcmAccessKind::kData, a, v); }
    bool read32(std::uint32_t a, std::uint32_t& v) noexcept { return reads.read32(ArmTcmAccessKind::kData, a, v); }
    bool canWrite32(std::uint32_t a) noexcept { return writes.canWrite32(a); }
    bool write8(std::uint32_t a, std::uint8_t v) noexcept { return writes.write8(a, v); }
    bool write16(std::uint32_t a, std::uint16_t v) noexcept { return writes.write16(a, v); }
    bool write32(std::uint32_t a, std::uint32_t v) noexcept { return writes.write32(a, v); }
};
template<class Memory>
ArmThumbExecuteStatus executeThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, Memory& memory) noexcept {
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
        if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kDataAbort;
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
            case 0U: if (!memory.write32(address, state.registers[rd])) return ArmThumbExecuteStatus::kDataAbort; break;
            case 1U: if (!memory.write16(address, static_cast<std::uint16_t>(state.registers[rd]))) return ArmThumbExecuteStatus::kDataAbort; break;
            case 2U: if (!memory.write8(address, static_cast<std::uint8_t>(state.registers[rd]))) return ArmThumbExecuteStatus::kDataAbort; break;
            case 3U:
                if (!memory.read8(address, byte)) return ArmThumbExecuteStatus::kDataAbort;
                state.registers[rd] = (byte & 0x80U) ? (0xFFFFFF00U | byte) : byte; break;
            case 4U:
                if (!memory.read32(address, word)) return ArmThumbExecuteStatus::kDataAbort;
                state.registers[rd] = word; break;
            case 5U:
                if (!memory.read16(address, half)) return ArmThumbExecuteStatus::kDataAbort;
                state.registers[rd] = half; break;
            case 6U:
                if (!memory.read8(address, byte)) return ArmThumbExecuteStatus::kDataAbort;
                state.registers[rd] = byte; break;
            case 7U:
                if (!memory.read16(address, half)) return ArmThumbExecuteStatus::kDataAbort;
                state.registers[rd] = (half & 0x8000U) ? (0xFFFF0000U | half) : half; break;
        }
        return ArmThumbExecuteStatus::kExecuted;
    }
    // Thumb-1 LDMIA/STMIA: transfer a non-empty low-register list.
    if ((instruction & 0xF000U) == 0xC000U) {
        const bool load = (instruction & 0x0800U) != 0U;
        const unsigned rb = (instruction >> 8U) & 7U;
        const std::uint8_t list = static_cast<std::uint8_t>(instruction & 0x00FFU);
        const unsigned count = static_cast<unsigned>(__builtin_popcount(
                static_cast<unsigned>(list)));
        const std::uint32_t base = state.registers[rb];
        if (count == 0U || (base & 3U) != 0U ||
            (list & (1U << rb)) != 0U)
            return ArmThumbExecuteStatus::kUnsupported;
        const std::uint32_t bytes = count * 4U;
        if (base > 0xFFFFFFFFU - bytes)
            return ArmThumbExecuteStatus::kDataAbort;
        // Validate/read the complete transfer before committing CPU or memory changes.
        if (load) {
            std::uint32_t values[8]{};
            std::uint32_t cursor = base;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.read32(cursor, values[reg]))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) != 0U)
                    state.registers[reg] = values[reg];
            }
        } else {
            std::uint32_t cursor = base;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.canWrite32(cursor))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
            cursor = base;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.write32(cursor, state.registers[reg]))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
        }
        state.registers[rb] = base + bytes;
        return ArmThumbExecuteStatus::kExecuted;
    }
    // Thumb-1 PUSH/POP register lists, including LR/PC.
    if ((instruction & 0xFE00U) == 0xB400U ||
        (instruction & 0xFE00U) == 0xBC00U) {
        const bool pop = (instruction & 0x0800U) != 0U;
        const bool extra = (instruction & 0x0100U) != 0U;
        const std::uint8_t list = static_cast<std::uint8_t>(instruction & 0x00FFU);
        const unsigned count = static_cast<unsigned>(__builtin_popcount(
                static_cast<unsigned>(list))) + (extra ? 1U : 0U);
        if (count == 0U) return ArmThumbExecuteStatus::kUnsupported;
        const std::uint32_t sp = state.registers[13];
        const std::uint32_t bytes = count * 4U;
        if ((sp & 3U) != 0U) return ArmThumbExecuteStatus::kUnsupported;
        if (pop) {
            if (sp > 0xFFFFFFFFU - bytes)
                return ArmThumbExecuteStatus::kUnsupported;
            // Read the entire stack frame before changing any architectural state.
            std::uint32_t values[9]{};
            std::uint32_t cursor = sp;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.read32(cursor, values[reg]))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
            if (extra && !memory.read32(cursor, values[8]))
                return ArmThumbExecuteStatus::kDataAbort;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) != 0U)
                    state.registers[reg] = values[reg];
            }
            if (extra) {
                const std::uint32_t value = values[8];
                const bool thumb = (value & 1U) != 0U;
                state.registers[15] = thumb ? (value & ~1U) : (value & ~3U);
                writeArmInstructionSetState(state, thumb
                        ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
            }
            state.registers[13] = sp + bytes;
        } else {
            if (sp < bytes) return ArmThumbExecuteStatus::kUnsupported;
            const std::uint32_t address = sp - bytes;
            // Validate every destination before the first stack write.
            std::uint32_t cursor = address;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.canWrite32(cursor))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
            if (extra && !memory.canWrite32(cursor))
                return ArmThumbExecuteStatus::kDataAbort;
            cursor = address;
            for (unsigned reg = 0U; reg < 8U; ++reg) {
                if ((list & (1U << reg)) == 0U) continue;
                if (!memory.write32(cursor, state.registers[reg]))
                    return ArmThumbExecuteStatus::kDataAbort;
                cursor += 4U;
            }
            if (extra && !memory.write32(cursor, state.registers[14]))
                return ArmThumbExecuteStatus::kDataAbort;
            state.registers[13] = address;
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
            if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kDataAbort;
            state.registers[rd] = value;
        } else if (!memory.write32(address, state.registers[rd])) {
            return ArmThumbExecuteStatus::kDataAbort;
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
            if (!memory.read8(address, value)) return ArmThumbExecuteStatus::kDataAbort;
            state.registers[rd] = value;
        } else if (!memory.write8(address, static_cast<std::uint8_t>(state.registers[rd]))) {
            return ArmThumbExecuteStatus::kDataAbort;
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
            if (!memory.read16(address, value)) return ArmThumbExecuteStatus::kDataAbort;
            state.registers[rd] = value;
        } else if (!memory.write16(address, static_cast<std::uint16_t>(state.registers[rd]))) {
            return ArmThumbExecuteStatus::kDataAbort;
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
        if (!memory.read32(address, value)) return ArmThumbExecuteStatus::kDataAbort;
        state.registers[rd] = value;
    } else {
        if (!memory.write32(address, state.registers[rd]))
            return ArmThumbExecuteStatus::kDataAbort;
    }
    return ArmThumbExecuteStatus::kExecuted;
}
} // namespace
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory) noexcept {
    return executeThumbMemory(state, instruction, memory);
}
ArmThumbExecuteStatus executeArmThumbMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept {
    ThumbPolicyMemory guarded{memory, policy};
    return executeThumbMemory(state, instruction, guarded);
}
ArmThumbExecuteStatus executeArmThumbTcmMemory(ArmCpuState& state,
        std::uint16_t instruction, ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept {
    ThumbTcmDataView memory{reads, writes};
    return executeThumbMemory(state, instruction, memory);
}
} // namespace cyber3ds
