#include "arm_thumb_step.h"
#include "arm_thumb_memory.h"
#include "arm_condition.h"

namespace cyber3ds {

namespace {
template<class ExecuteMemory>
ArmThumbStepResult executeFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        const ArmThumbFetchedInstruction& fetched,
        ExecuteMemory executeMemory) noexcept {
    if (fetched.status != ArmThumbFetchStatus::kReady) {
        return {fetched.status, ArmThumbExecuteStatus::kInvalidState,
                instructionAddress, 0U};
    }

    ArmThumbExecuteStatus execution = ArmThumbExecuteStatus::kUnsupported;
    bool branchTaken = false;
    // ARMv5T Thumb BLX register: capture the target before writing LR
    // (the source may itself be LR). PC as source is unpredictable.
    if ((fetched.instructionHalfword & 0xFF87U) == 0x4780U) {
        const unsigned rm = (fetched.instructionHalfword >> 3U) & 15U;
        if (rm != 15U) {
            const std::uint32_t target = state.registers[rm];
            state.registers[14] = (instructionAddress + 2U) | 1U;
            const bool thumb = (target & 1U) != 0U;
            state.registers[15] = thumb ? (target & ~1U) : (target & ~3U);
            writeArmInstructionSetState(state, thumb
                    ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
            branchTaken = true;
            execution = ArmThumbExecuteStatus::kExecuted;
        }
    }
    // Thumb-1 BX: branch to Rm and select ARM/Thumb state from target bit 0.
    if ((fetched.instructionHalfword & 0xFF87U) == 0x4700U) {
        const unsigned rm = (fetched.instructionHalfword >> 3U) & 0x0FU;
        if (rm == kArmProgramCounter && instructionAddress > 0xFFFFFFFBU) {
            execution = ArmThumbExecuteStatus::kUnsupported;
        } else {
            const std::uint32_t target = rm == kArmProgramCounter
                    ? instructionAddress + 4U : state.registers[rm];
            const bool targetThumb = (target & 1U) != 0U;
            state.registers[kArmProgramCounter] = targetThumb
                    ? (target & ~1U) : (target & ~3U);
            writeArmInstructionSetState(state, targetThumb
                    ? ArmInstructionSetState::kThumb : ArmInstructionSetState::kA32);
            branchTaken = true;
            execution = ArmThumbExecuteStatus::kExecuted;
        }
    }
    // Thumb-1 long branch with link (two halfwords). The first half
    // writes the signed high displacement to LR; the second completes it.
    if ((fetched.instructionHalfword & 0xF800U) == 0xF000U) {
        const std::uint32_t imm = fetched.instructionHalfword & 0x07FFU;
        const std::uint32_t high = (imm & 0x0400U) != 0U
                ? (imm | 0xFFFFF800U) : imm;
        state.registers[14] = instructionAddress + 4U + (high << 12U);
        execution = ArmThumbExecuteStatus::kExecuted;
    } else if ((fetched.instructionHalfword & 0xF800U) == 0xF800U) {
        const std::uint32_t target = state.registers[14]
                + ((fetched.instructionHalfword & 0x07FFU) << 1U);
        state.registers[14] = (instructionAddress + 2U) | 1U;
        state.registers[kArmProgramCounter] = target & ~1U;
        branchTaken = true;
        execution = ArmThumbExecuteStatus::kExecuted;
    } else if ((fetched.instructionHalfword & 0xF800U) == 0xE800U &&
               (fetched.instructionHalfword & 1U) == 0U) {
        // ARMv5T Thumb BLX suffix: switch to ARM and word-align the target.
        const std::uint32_t target = state.registers[14]
                + ((fetched.instructionHalfword & 0x07FFU) << 1U);
        state.registers[14] = (instructionAddress + 2U) | 1U;
        state.registers[kArmProgramCounter] = target & ~3U;
        writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
        branchTaken = true;
        execution = ArmThumbExecuteStatus::kExecuted;
    }
    // Thumb high-register CMP: subtract for NZCV only, without writing Rd.
    if (execution == ArmThumbExecuteStatus::kUnsupported &&
        (fetched.instructionHalfword & 0xFF00U) == 0x4500U &&
        instructionAddress <= 0xFFFFFFFBU) {
        const unsigned rn = (fetched.instructionHalfword & 7U)
                | ((fetched.instructionHalfword >> 4U) & 8U);
        const unsigned rm = (fetched.instructionHalfword >> 3U) & 15U;
        const std::uint32_t lhs = rn == 15U ? instructionAddress + 4U : state.registers[rn];
        const std::uint32_t rhs = rm == 15U ? instructionAddress + 4U : state.registers[rm];
        const std::uint32_t result = lhs - rhs;
        writeArmStatusFlag(state, ArmStatusFlag::Negative, (result & 0x80000000U) != 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Zero, result == 0U);
        writeArmStatusFlag(state, ArmStatusFlag::Carry, lhs >= rhs);
        writeArmStatusFlag(state, ArmStatusFlag::Overflow,
                ((lhs ^ rhs) & (lhs ^ result) & 0x80000000U) != 0U);
        execution = ArmThumbExecuteStatus::kExecuted;
    }
    // Thumb high-register ADD/MOV. These operations do not update NZCV.
    // PC reads use the architectural Thumb pipeline value; writes stay Thumb.
    if (execution == ArmThumbExecuteStatus::kUnsupported &&
        (fetched.instructionHalfword & 0xFC00U) == 0x4400U) {
        const unsigned op = (fetched.instructionHalfword >> 8U) & 3U;
        const unsigned rd = (fetched.instructionHalfword & 7U)
                | ((fetched.instructionHalfword >> 4U) & 8U);
        const unsigned rs = (fetched.instructionHalfword >> 3U) & 15U;
        if ((op == 0U || op == 2U) &&
            ((rd != 15U && rs != 15U) || instructionAddress <= 0xFFFFFFFBU)) {
            const std::uint32_t pc = instructionAddress + 4U;
            const std::uint32_t rhs = rs == 15U ? pc : state.registers[rs];
            const std::uint32_t lhs = rd == 15U ? pc : state.registers[rd];
            const std::uint32_t value = op == 0U ? lhs + rhs : rhs;
            if (rd == 15U) {
                state.registers[15] = value & ~1U;
                branchTaken = true;
            } else {
                state.registers[rd] = value;
            }
            execution = ArmThumbExecuteStatus::kExecuted;
        }
    }
    // Thumb-1 unconditional branch (B): sign-extend imm11, then scale by two.
    if (execution == ArmThumbExecuteStatus::kExecuted) {
        // BX above already selected the destination and instruction-set state.
    } else if ((fetched.instructionHalfword & 0xF800U) == 0xE000U) {
        const std::uint32_t rawOffset = fetched.instructionHalfword & 0x07FFU;
        const std::int32_t signedOffset = (rawOffset & 0x0400U) != 0U
                ? static_cast<std::int32_t>(rawOffset) - 0x0800
                : static_cast<std::int32_t>(rawOffset);
        const std::int64_t target = static_cast<std::int64_t>(instructionAddress)
                + 4LL + static_cast<std::int64_t>(signedOffset) * 2LL;
        if (target >= 0LL && target <= 0xFFFFFFFFLL && (target & 1LL) == 0LL) {
            state.registers[kArmProgramCounter] = static_cast<std::uint32_t>(target);
            branchTaken = true;
            execution = ArmThumbExecuteStatus::kExecuted;
        }
    }
    // Thumb-1 conditional branch (B<cond>), using CPSR N/Z/C/V flags.
    else if ((fetched.instructionHalfword & 0xF000U) == 0xD000U) {
        const std::uint8_t condition = static_cast<std::uint8_t>(
                (fetched.instructionHalfword >> 8U) & 0x0FU);
        if (condition == 0x0EU || condition == 0x0FU ||
            instructionAddress > 0xFFFFFFFBU) {
            execution = ArmThumbExecuteStatus::kUnsupported;
        } else {
            const ArmConditionFlags flags{
                readArmStatusFlag(state, ArmStatusFlag::Negative),
                readArmStatusFlag(state, ArmStatusFlag::Zero),
                readArmStatusFlag(state, ArmStatusFlag::Carry),
                readArmStatusFlag(state, ArmStatusFlag::Overflow)};
            const bool pass = evaluateArmCondition(condition, flags);
            const std::int32_t displacement =
                    static_cast<std::int32_t>(static_cast<std::int8_t>(
                        fetched.instructionHalfword & 0x00FFU)) * 2;
            const std::int64_t target = static_cast<std::int64_t>(instructionAddress)
                    + 4LL + (pass ? displacement : 0LL);
            if (target < 0LL || target > 0xFFFFFFFFLL || (target & 1LL) != 0LL) {
                execution = ArmThumbExecuteStatus::kUnsupported;
            } else {
                state.registers[kArmProgramCounter] = pass
                        ? static_cast<std::uint32_t>(target)
                        : instructionAddress + 2U;
                branchTaken = pass;
                execution = ArmThumbExecuteStatus::kExecuted;
            }
        }
    }
    // Thumb-1 ADR / ADD Rd, SP, #imm8*4. The PC base is aligned
    // to a word after applying the Thumb pipeline offset.
    else if ((fetched.instructionHalfword & 0xF000U) == 0xA000U) {
        const unsigned rd = (fetched.instructionHalfword >> 8U) & 7U;
        const std::uint32_t offset = (fetched.instructionHalfword & 0xFFU) * 4U;
        const bool useSp = (fetched.instructionHalfword & 0x0800U) != 0U;
        if (useSp || instructionAddress <= 0xFFFFFFFBU) {
            const std::uint32_t base = useSp ? state.registers[13]
                    : ((instructionAddress + 4U) & ~3U);
            const std::uint32_t value = base + offset;
            if (value >= base) {
                state.registers[rd] = value;
                execution = ArmThumbExecuteStatus::kExecuted;
            }
        }
    } else {
        execution = executeArmThumbInstruction(state, fetched.instructionHalfword);
    }
    if (execution == ArmThumbExecuteStatus::kUnsupported) {
        // Literal loads use the address of the fetched instruction, not a stale PC.
        if ((fetched.instructionHalfword & 0xF800U) == 0x4800U) {
            ArmCpuState next = state;
            next.registers[kArmProgramCounter] = instructionAddress;
            execution = executeMemory(next, fetched.instructionHalfword);
            if (execution == ArmThumbExecuteStatus::kExecuted) state = next;
        } else {
            execution = executeMemory(state, fetched.instructionHalfword);
        }
    }
    if (execution == ArmThumbExecuteStatus::kExecuted && !branchTaken) {
        const bool popLoadsPc = (fetched.instructionHalfword & 0xFE00U) == 0xBC00U
                && (fetched.instructionHalfword & 0x0100U) != 0U;
        if (!popLoadsPc) state.registers[kArmProgramCounter] = instructionAddress + 2U;
    }

    return {ArmThumbFetchStatus::kReady, execution,
            instructionAddress, fetched.instructionHalfword};
}

}  // namespace

ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t address, ArmCpuState& state, ArmMemoryBus& memory) noexcept {
    const auto fetched = fetchArmThumbInstruction(address, state, memory);
    return executeFetchedStep(address, state, fetched,
        [&memory](ArmCpuState& cpu, std::uint16_t instruction) noexcept {
            return executeArmThumbMemory(cpu, instruction, memory);
        });
}

ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t address, ArmCpuState& state, ArmMemoryBus& memory,
        const CxiProcessAccessPolicy& policy) noexcept {
    const auto fetched = fetchArmThumbInstruction(address, state, memory, policy);
    return executeFetchedStep(address, state, fetched,
        [&memory, &policy](ArmCpuState& cpu, std::uint16_t instruction) noexcept {
            return executeArmThumbMemory(cpu, instruction, memory, policy);
        });
}

ArmThumbStepResult executeArmThumbTcmFetchedStep(
        std::uint32_t address, ArmCpuState& state,
        ArmTcmBusReadView& reads, ArmTcmBusWriteView& writes) noexcept {
    const auto fetched = fetchArmThumbTcmInstruction(address, state, reads);
    return executeFetchedStep(address, state, fetched,
        [&reads, &writes](ArmCpuState& cpu, std::uint16_t instruction) noexcept {
            return executeArmThumbTcmMemory(cpu, instruction, reads, writes);
        });
}

}  // namespace cyber3ds
