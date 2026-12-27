#include "arm_program_step.h"
#include "arm_condition_state.h"

namespace cyber3ds {
namespace {

ArmFetchedStepResult emptyFetch(std::uint32_t address) noexcept {
    return {ArmInstructionFetchStatus::kMemoryOutOfRange, address, 0U,
            {ArmUnifiedStepKind::kUnsupportedClass,
             ArmDecodeStatus::kUnsupportedEncoding,
             ArmExecutionStatus::kInvalidInstruction,
             ArmMemoryTransferStatus::kUnsupportedEncoding, 0U, 0U}};
}

bool instructionCompleted(const ArmFetchedStepResult& fetched,
                          bool& conditionFailed) noexcept {
    conditionFailed = false;
    if (fetched.step.kind == ArmUnifiedStepKind::kDataProcessing ||
        fetched.step.kind == ArmUnifiedStepKind::kCoprocessorTransfer ||
        fetched.step.kind == ArmUnifiedStepKind::kBranch) {
        if (fetched.step.executionStatus == ArmExecutionStatus::kExecuted)
            return true;
        if (fetched.step.executionStatus == ArmExecutionStatus::kConditionFailed) {
            conditionFailed = true;
            return true;
        }
        return false;
    }
    if (fetched.step.kind == ArmUnifiedStepKind::kMemoryTransfer) {
        if (fetched.step.memoryStatus == ArmMemoryTransferStatus::kExecuted)
            return true;
        if (fetched.step.memoryStatus == ArmMemoryTransferStatus::kConditionFailed) {
            conditionFailed = true;
            return true;
        }
    }
    return false;
}

}  // namespace

static ArmProgramStepResult executeArmA32ProgramStepImpl(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy* policy) noexcept {
    std::uint32_t pc = 0U;
    if (!readArmRegister(state, kArmProgramCounter, pc)) {
        const auto fetched = emptyFetch(0U);
        return {ArmProgramStepStatus::kUnsupportedInstruction, 0U, 0U, fetched};
    }

    if ((pc & 0x03U) != 0U) {
        const auto fetched = emptyFetch(pc);
        return {ArmProgramStepStatus::kFetchUnaligned, pc, pc, fetched};
    }

    if (pc > 0xFFFFFFFBU) {
        const auto fetched = emptyFetch(pc);
        return {ArmProgramStepStatus::kProgramCounterOverflow, pc, pc, fetched};
    }

    const ArmFetchedStepResult fetched = policy
            ? executeArmA32FetchedStep(pc, target, state, memory, *policy)
            : executeArmA32FetchedStep(pc, target, state, memory);
    if (fetched.fetchStatus == ArmInstructionFetchStatus::kUnalignedAddress)
        return {ArmProgramStepStatus::kFetchUnaligned, pc, pc, fetched};
    if (fetched.fetchStatus == ArmInstructionFetchStatus::kMemoryOutOfRange ||
        fetched.fetchStatus == ArmInstructionFetchStatus::kAccessDenied)
        return {ArmProgramStepStatus::kFetchOutOfRange, pc, pc, fetched};

    if (fetched.step.kind == ArmUnifiedStepKind::kMemoryTransfer &&
        (fetched.step.memoryStatus == ArmMemoryTransferStatus::kMemoryOutOfRange ||
         fetched.step.memoryStatus == ArmMemoryTransferStatus::kAccessDenied))
        return {ArmProgramStepStatus::kDataAbort, pc, pc, fetched};

    bool conditionFailed = false;
    if (!instructionCompleted(fetched, conditionFailed))
        return {ArmProgramStepStatus::kUnsupportedInstruction, pc, pc, fetched};

    const std::uint32_t nextPc =
            fetched.step.kind == ArmUnifiedStepKind::kBranch && !conditionFailed
            ? fetched.step.value : pc + 4U;
    if (!writeArmRegister(state, kArmProgramCounter, nextPc))
        return {ArmProgramStepStatus::kUnsupportedInstruction, pc, pc, fetched};

    return {conditionFailed ? ArmProgramStepStatus::kConditionFailed
                            : ArmProgramStepStatus::kExecuted,
            pc, nextPc, fetched};
}


ArmProgramStepResult executeArmA32ProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory) noexcept {
    return executeArmA32ProgramStepImpl(target, state, memory, nullptr);
}

ArmProgramStepResult executeArmA32ProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept {
    return executeArmA32ProgramStepImpl(target, state, memory, &policy);
}


ArmProgramStepStatus executeArmThumbProgramStep(
        CpuTarget target, ArmCpuState& state, ArmMemoryBus& memory) noexcept {
    if ((target != CpuTarget::kArm9 && target != CpuTarget::kArm11) ||
        readArmInstructionSetState(state) != ArmInstructionSetState::kThumb)
        return ArmProgramStepStatus::kUnsupportedInstruction;
    const std::uint32_t pc = state.registers[kArmProgramCounter];
    if (pc & 1U) return ArmProgramStepStatus::kFetchUnaligned;
    if (pc > 0xFFFFFFFDU) return ArmProgramStepStatus::kProgramCounterOverflow;
    std::uint16_t op = 0U;
    // Instruction fetch must enforce execute permission; read16 alone would
    // allow execution from writable DATA or stack mappings.
    if (!memory.fetch16(pc, op)) return ArmProgramStepStatus::kFetchOutOfRange;
    std::uint32_t next = pc + 2U;
    bool conditionFailed = false;
    if ((op & 0xF800U) == 0xF000U) {
        // Thumb-1 BL prefix: sign-extended high displacement in LR.
        const std::uint32_t imm = op & 0x07FFU;
        const std::uint32_t high = (imm & 0x0400U) ? (imm | 0xFFFFF800U) : imm;
        state.registers[14] = pc + 4U + (high << 12U);
    } else if ((op & 0xF800U) == 0xF800U) {
        // Thumb-1 BL suffix: branch through the saved high displacement.
        next = (state.registers[14] + ((op & 0x07FFU) << 1U)) & ~1U;
        state.registers[14] = (pc + 2U) | 1U;
    } else if ((op & 0xF800U) == 0xE000U) {
        const std::int32_t imm = (op & 0x400U) ?
                static_cast<std::int32_t>(op & 0x7FFU) - 2048 :
                static_cast<std::int32_t>(op & 0x7FFU);
        const std::int64_t dest = static_cast<std::int64_t>(pc) + 4 + imm * 2;
        if (dest < 0 || dest > 0xFFFFFFFFLL)
            return ArmProgramStepStatus::kProgramCounterOverflow;
        next = static_cast<std::uint32_t>(dest);
    } else if ((op & 0xF000U) == 0xD000U && ((op >> 8U) & 15U) < 14U) {
        const auto cond = static_cast<std::uint8_t>((op >> 8U) & 15U);
        conditionFailed = !evaluateArmConditionForState(cond, state);
        if (!conditionFailed) {
            const std::int32_t imm = (op & 0x80U) ?
                    static_cast<std::int32_t>(op & 255U) - 256 :
                    static_cast<std::int32_t>(op & 255U);
            const std::int64_t dest = static_cast<std::int64_t>(pc) + 4 + imm * 2;
            if (dest < 0 || dest > 0xFFFFFFFFLL)
                return ArmProgramStepStatus::kProgramCounterOverflow;
            next = static_cast<std::uint32_t>(dest);
        }
    } else if ((op & 0xE000U) == 0U && ((op >> 11U) & 3U) < 3U) {
        // Thumb format 1: immediate LSL, LSR and ASR.
        const unsigned kind = (op >> 11U) & 3U;
        const unsigned amount = (op >> 6U) & 31U;
        const unsigned rd = op & 7U;
        const std::uint32_t value = state.registers[(op >> 3U) & 7U];
        std::uint32_t result = value;
        bool carry = readArmStatusFlag(state, ArmStatusFlag::Carry);
        if (kind == 0U && amount != 0U) {
            carry = ((value >> (32U - amount)) & 1U) != 0U;
            result = value << amount;
        } else if (kind == 1U) {
            carry = ((value >> (amount == 0U ? 31U : amount - 1U)) & 1U) != 0U;
            result = amount == 0U ? 0U : value >> amount;
        } else if (kind == 2U) {
            const bool sign = (value & 0x80000000U) != 0U;
            carry = ((value >> (amount == 0U ? 31U : amount - 1U)) & 1U) != 0U;
            result = amount == 0U ? (sign ? 0xFFFFFFFFU : 0U) :
                    ((value >> amount) | (sign ? (0xFFFFFFFFU << (32U - amount)) : 0U));
        }
        state.registers[rd] = result;
        writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
    } else if ((op & 0xF800U) == 0x1800U) {
        // Thumb format 2: ADD/SUB register or 3-bit immediate.
        const unsigned rd = op & 7U;
        const unsigned rn = (op >> 3U) & 7U;
        const unsigned operand = (op >> 6U) & 7U;
        const bool immediate = (op & 0x0400U) != 0U;
        const bool sub = (op & 0x0200U) != 0U;
        const std::uint32_t lhs = state.registers[rn];
        const std::uint32_t rhs = immediate ? operand : state.registers[operand];
        const std::uint32_t result = sub ? lhs - rhs : lhs + rhs;
        const bool carry = sub ? lhs >= rhs : result < lhs;
        const bool overflow = sub ? ((lhs ^ rhs) & (lhs ^ result) & 0x80000000U) != 0U
                                  : (~(lhs ^ rhs) & (lhs ^ result) & 0x80000000U) != 0U;
        state.registers[rd] = result;
        writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
        writeArmStatusFlag(state, ArmStatusFlag::Overflow, overflow);
    } else if ((op & 0xFC00U) == 0x4000U) {
        // Thumb format 4: low-register logical operations.
        const unsigned kind = (op >> 6U) & 15U;
        if (kind == 2U || kind == 3U || kind == 4U || kind == 7U) {
            const unsigned rd = op & 7U;
            const std::uint32_t value = state.registers[rd];
            const unsigned amount = state.registers[(op >> 3U) & 7U] & 255U;
            std::uint32_t result = value;
            bool carry = readArmStatusFlag(state, ArmStatusFlag::Carry);
            if (amount != 0U) {
                if (kind == 2U) {
                    carry = amount <= 32U && ((value >> (32U - amount)) & 1U);
                    result = amount < 32U ? value << amount : 0U;
                } else if (kind == 3U) {
                    carry = amount <= 32U && ((value >> (amount - 1U)) & 1U);
                    result = amount < 32U ? value >> amount : 0U;
                } else if (kind == 4U) {
                    const bool sign = (value & 0x80000000U) != 0U;
                    carry = amount >= 32U ? sign : ((value >> (amount - 1U)) & 1U);
                    result = amount >= 32U ? (sign ? 0xFFFFFFFFU : 0U) :
                            ((value >> amount) | (sign ? (0xFFFFFFFFU << (32U - amount)) : 0U));
                } else {
                    const unsigned rot = amount & 31U;
                    result = rot == 0U ? value : ((value >> rot) | (value << (32U - rot)));
                    carry = (result >> 31U) != 0U;
                }
            }
            state.registers[rd] = result;
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
        } else {
        if (kind == 5U || kind == 6U || kind == 9U || kind == 10U || kind == 11U || kind == 13U) {
            const unsigned rd = op & 7U;
            const std::uint32_t lhs = state.registers[rd];
            const std::uint32_t rhs = state.registers[(op >> 3U) & 7U];
            const bool carryIn = readArmStatusFlag(state, ArmStatusFlag::Carry);
            std::uint32_t result = 0U;
            if (kind == 13U) {
                result = lhs * rhs;
            } else {
                const bool sub = kind == 6U || kind == 9U || kind == 10U;
                const std::uint32_t a = kind == 9U ? 0U : lhs;
                const std::uint32_t extra = kind == 5U ? (carryIn ? 1U : 0U) :
                                            kind == 6U ? (carryIn ? 0U : 1U) : 0U;
                const std::uint64_t wide = sub ? static_cast<std::uint64_t>(a) - rhs - extra :
                        static_cast<std::uint64_t>(a) + rhs + extra;
                result = static_cast<std::uint32_t>(wide);
                const bool carry = sub ? static_cast<std::uint64_t>(a) >= static_cast<std::uint64_t>(rhs) + extra :
                        (wide >> 32U) != 0U;
                const bool overflow = sub ? ((a ^ rhs) & (a ^ result) & 0x80000000U) != 0U :
                        (~(a ^ rhs) & (a ^ result) & 0x80000000U) != 0U;
                writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
                writeArmStatusFlag(state, ArmStatusFlag::Overflow, overflow);
            }
            if (kind != 10U && kind != 11U) state.registers[rd] = result;
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        } else {
        if (kind != 0U && kind != 1U && kind != 8U &&
            kind != 12U && kind != 14U && kind != 15U)
            return ArmProgramStepStatus::kUnsupportedInstruction;
        const unsigned rd = op & 7U;
        const std::uint32_t lhs = state.registers[rd];
        const std::uint32_t rhs = state.registers[(op >> 3U) & 7U];
        std::uint32_t result = 0U;
        switch (kind) {
            case 0U: case 8U: result = lhs & rhs; break;
            case 1U: result = lhs ^ rhs; break;
            case 12U: result = lhs | rhs; break;
            case 14U: result = lhs & ~rhs; break;
            case 15U: result = ~rhs; break;
        }
        if (kind != 8U) state.registers[rd] = result;
        writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        }
        }
    } else if ((op & 0xFC00U) == 0x4400U) {
        // Thumb high-register ADD, CMP, MOV and BX.
        const unsigned kind = (op >> 8U) & 3U;
        const unsigned rd = (op & 7U) | ((op >> 4U) & 8U);
        const unsigned rs = (op >> 3U) & 15U;
        if (kind == 3U && (op & 0x0007U) != 0U)
            return ArmProgramStepStatus::kUnsupportedInstruction;
        const std::uint32_t lhs = rd == 15U ? pc + 4U : state.registers[rd];
        const std::uint32_t rhs = rs == 15U ? pc + 4U : state.registers[rs];
        if (kind == 3U) {
            // BLX register saves the Thumb return address before interworking.
            if (op & 0x0080U) state.registers[14] = (pc + 2U) | 1U;
            next = rhs & ~1U;
            writeArmInstructionSetState(state, (rhs & 1U) ?
                    ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
            if ((rhs & 1U) == 0U) next &= ~3U;
        } else if (kind == 1U) {
            const std::uint32_t result = lhs - rhs;
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Carry, lhs >= rhs);
            writeArmStatusFlag(state, ArmStatusFlag::Overflow,
                    ((lhs ^ rhs) & (lhs ^ result) & 0x80000000U) != 0U);
        } else {
            const std::uint32_t result = kind == 0U ? lhs + rhs : rhs;
            if (rd == 15U) next = result & ~1U;
            else state.registers[rd] = result;
        }
    } else if ((op & 0xF000U) == 0xA000U) {
        // Thumb address generation: ADD Rd, PC/SP, #imm.
        const unsigned rd = (op >> 8U) & 7U;
        const std::uint32_t base = (op & 0x0800U) ? state.registers[13] : ((pc + 4U) & ~3U);
        state.registers[rd] = base + ((op & 255U) << 2U);
    } else if ((op & 0xF600U) == 0xB400U) {
        // Thumb PUSH/POP: validate the whole bounded transfer before committing.
        const bool pop = (op & 0x0800U) != 0U;
        const bool extra = (op & 0x0100U) != 0U;
        const unsigned mask = op & 255U;
        unsigned count = extra ? 1U : 0U;
        for (unsigned i = 0; i < 8U; ++i) if (mask & (1U << i)) ++count;
        if (count == 0U) return ArmProgramStepStatus::kUnsupportedInstruction;
        const std::uint32_t sp = state.registers[13];
        const std::uint32_t bytes = count * 4U;
        if ((sp & 3U) || (!pop && sp < bytes) || (pop && sp > 0xFFFFFFFFU - bytes))
            return ArmProgramStepStatus::kUnsupportedInstruction;
        const std::uint32_t start = pop ? sp : sp - bytes;
        std::uint32_t values[9]{};
        unsigned n = 0U;
        for (unsigned i = 0; i < count; ++i) {
            const std::uint32_t addr = start + i * 4U;
            if (pop ? !memory.read32(addr, values[i]) : !memory.canWrite32(addr))
                return ArmProgramStepStatus::kDataAbort;
        }
        for (unsigned i = 0; i < 8U; ++i) {
            if (!(mask & (1U << i))) continue;
            if (pop) state.registers[i] = values[n];
            else memory.write32(start + n * 4U, state.registers[i]);
            ++n;
        }
        if (extra) {
            if (pop) {
                const auto dest = values[n];
                next = dest & ~1U;
                writeArmInstructionSetState(state, (dest & 1U) ?
                        ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
                if (!(dest & 1U)) next &= ~3U;
            } else memory.write32(start + n * 4U, state.registers[14]);
        }
        state.registers[13] = pop ? sp + bytes : start;
    } else if ((op & 0xFF00U) == 0xB000U) {
        // Thumb stack pointer adjustment.
        const std::uint32_t offset = (op & 127U) << 2U;
        state.registers[13] = (op & 0x0080U) ? state.registers[13] - offset :
                                             state.registers[13] + offset;
    } else if ((op & 0xF000U) == 0x5000U) {
        // Thumb register-offset loads and stores.
        const unsigned kind = (op >> 9U) & 7U;
        const unsigned rd = op & 7U;
        const std::uint64_t wide = static_cast<std::uint64_t>(state.registers[(op >> 3U) & 7U]) +
                state.registers[(op >> 6U) & 7U];
        if (wide > 0xFFFFFFFFULL) return ArmProgramStepStatus::kUnsupportedInstruction;
        const auto address = static_cast<std::uint32_t>(wide);
        const unsigned width = (kind == 0U || kind == 4U) ? 4U :
                (kind == 1U || kind == 5U || kind == 7U) ? 2U : 1U;
        if ((address & (width - 1U)) != 0U) return ArmProgramStepStatus::kUnsupportedInstruction;
        bool ok = false;
        if (kind < 3U) {
            const auto value = state.registers[rd];
            if (width == 1U) ok = memory.write8(address, static_cast<std::uint8_t>(value));
            else if (width == 2U) ok = memory.write16(address, static_cast<std::uint16_t>(value));
            else ok = memory.write32(address, value);
        } else {
            std::uint32_t value = 0U;
            if (width == 1U) {
                std::uint8_t v = 0U; ok = memory.read8(address, v); value = v;
                if (kind == 3U && (v & 0x80U)) value |= 0xFFFFFF00U;
            } else if (width == 2U) {
                std::uint16_t v = 0U; ok = memory.read16(address, v); value = v;
                if (kind == 7U && (v & 0x8000U)) value |= 0xFFFF0000U;
            } else ok = memory.read32(address, value);
            if (ok) state.registers[rd] = value;
        }
        if (!ok) return ArmProgramStepStatus::kDataAbort;
    } else if ((op & 0xE000U) == 0x6000U ||
               (op & 0xF000U) == 0x8000U ||
               (op & 0xF000U) == 0x9000U ||
               (op & 0xF800U) == 0x4800U) {
        // Thumb immediate memory transfers in the bounded test bus.
        const bool literal = (op & 0xF800U) == 0x4800U;
        const bool spRelative = (op & 0xF000U) == 0x9000U;
        const bool half = (op & 0xF000U) == 0x8000U;
        const bool byte = (op & 0xF000U) == 0x7000U;
        const bool load = literal || (op & 0x0800U) != 0U;
        const unsigned rd = (literal || spRelative) ? ((op >> 8U) & 7U) : (op & 7U);
        const unsigned width = half ? 2U : byte ? 1U : 4U;
        const std::uint32_t base = literal ? ((pc + 4U) & ~3U) :
                spRelative ? state.registers[13] : state.registers[(op >> 3U) & 7U];
        const std::uint32_t imm = (literal || spRelative) ? ((op & 255U) * 4U) :
                (((op >> 6U) & 31U) * width);
        const std::uint64_t wide = static_cast<std::uint64_t>(base) + imm;
        if (wide > 0xFFFFFFFFULL) return ArmProgramStepStatus::kUnsupportedInstruction;
        const auto address = static_cast<std::uint32_t>(wide);
        if ((address & (width - 1U)) != 0U)
            return ArmProgramStepStatus::kUnsupportedInstruction;
        bool ok = false;
        if (load) {
            std::uint32_t value = 0U;
            if (width == 1U) { std::uint8_t v = 0U; ok = memory.read8(address, v); value = v; }
            else if (width == 2U) { std::uint16_t v = 0U; ok = memory.read16(address, v); value = v; }
            else ok = memory.read32(address, value);
            if (ok) state.registers[rd] = value;
        } else {
            const auto value = state.registers[rd];
            if (width == 1U) ok = memory.write8(address, static_cast<std::uint8_t>(value));
            else if (width == 2U) ok = memory.write16(address, static_cast<std::uint16_t>(value));
            else ok = memory.write32(address, value);
        }
        if (!ok) return ArmProgramStepStatus::kDataAbort;
    } else if ((op & 0xE000U) == 0x2000U) {
        const unsigned kind = (op >> 11U) & 3U;
        const unsigned rd = (op >> 8U) & 7U;
        const std::uint32_t imm = op & 255U;
        const std::uint32_t old = state.registers[rd];
        std::uint32_t result = imm;
        if (kind == 0U) {
            state.registers[rd] = result;
            writeArmStatusFlag(state, ArmStatusFlag::Negative, false);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        } else {
            const bool sub = kind == 1U || kind == 3U;
            result = sub ? old - imm : old + imm;
            const bool carry = sub ? old >= imm : result < old;
            const bool overflow = sub ? ((old ^ imm) & (old ^ result) & 0x80000000U) != 0U
                                      : (~(old ^ imm) & (old ^ result) & 0x80000000U) != 0U;
            if (kind != 1U) state.registers[rd] = result;
            writeArmStatusFlag(state, ArmStatusFlag::Negative, (result >> 31U) != 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
            writeArmStatusFlag(state, ArmStatusFlag::Carry, carry);
            writeArmStatusFlag(state, ArmStatusFlag::Overflow, overflow);
        }
    } else return ArmProgramStepStatus::kUnsupportedInstruction;
    state.registers[kArmProgramCounter] = next;
    return conditionFailed ? ArmProgramStepStatus::kConditionFailed : ArmProgramStepStatus::kExecuted;
}

}  // namespace cyber3ds
