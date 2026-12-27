#pragma once
#include "arm_interrupt_dispatch.h"
#include "arm_exception_return.h"
#include "arm_condition_state.h"
#include "arm_mixed_program_run.h"

namespace cyber3ds {
enum class ArmInterruptStepStatus { kInterruptTaken, kSoftwareInterruptTaken, kUndefinedInstructionTaken, kPrefetchAbortTaken, kDataAbortTaken, kInstructionExecuted, kStopped };
struct ArmInterruptStepResult {
    ArmInterruptStepStatus status;
    ArmMixedProgramRunResult instruction;
    // Immediate is meaningful only for a software interrupt.
    std::uint32_t softwareInterruptImmediate = 0U;
};
// Caller supplies the return address appropriate to the interrupt boundary.
// An accepted interrupt consumes a boundary, not an instruction.
inline ArmInterruptStepResult stepArmWithInterrupts(CpuTarget target,
        ArmCpuState& cpu, ArmMemoryBus& memory, ArmExceptionContext& context,
        const ArmInterruptLines& lines, std::uint32_t vectorBase,
        std::uint32_t returnAddress,
        const CxiProcessAccessPolicy* policy = nullptr) noexcept {
    const bool interruptEligible =
            (lines.fiq && !(cpu.cpsr & 0x40U)) ||
            (lines.irq && !(cpu.cpsr & 0x80U));
    if (dispatchArmInterrupt(cpu, context, lines, vectorBase, returnAddress))
        return {ArmInterruptStepStatus::kInterruptTaken, {}};
    // An eligible interrupt that cannot enter its exception mode is an
    // invalid CPU state, not a masked interrupt. Do not execute an opcode.
    if (interruptEligible) {
        ArmMixedProgramRunResult stopped{};
        stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
        stopped.requestedSteps = 1U;
        stopped.pcBefore = stopped.pcAfter = cpu.registers[kArmProgramCounter];
        return {ArmInterruptStepStatus::kStopped, stopped};
    }
    // SWI is synchronous: only recognize it after interrupt sampling and
    // a successful aligned fetch. A failed A32 condition is not an exception.
    const auto pc = cpu.registers[kArmProgramCounter];
    if (policy != nullptr) {
        const bool thumb = readArmInstructionSetState(cpu) == ArmInstructionSetState::kThumb;
        const std::uint32_t width = thumb ? 2U : 4U;
        if (!policy->allows(pc, width, CxiGuestAccess::kExecute)) {
            ArmMixedProgramRunResult denied{};
            denied.status = ArmMixedProgramRunStatus::kStoppedOnError;
            denied.requestedSteps = 1U;
            denied.hasLastStep = true;
            denied.lastInstructionSet = thumb ? ArmInstructionSetState::kThumb
                                              : ArmInstructionSetState::kA32;
            denied.pcBefore = denied.pcAfter = pc;
            return {ArmInterruptStepStatus::kStopped, denied};
        }
    }
    if (target == CpuTarget::kArm9 || target == CpuTarget::kArm11) {
        // A failed aligned instruction fetch is a prefetch abort, not an
        // unsupported opcode. Keep unaligned PCs as explicit stop errors.
        const bool thumb = readArmInstructionSetState(cpu) == ArmInstructionSetState::kThumb;
        const unsigned width = thumb ? 2U : 4U;
        if ((pc & (width - 1U)) == 0U) {
            std::uint16_t half = 0U;
            std::uint32_t word = 0U;
            const bool readable = thumb ? memory.read16(pc, half) : memory.read32(pc, word);
            if (!readable) {
                // Do not wrap the architectural Prefetch Abort return address.
                std::uint32_t prefetchReturn = 0U;
                if (!checkedArmExceptionReturnAddress(pc, 4U, prefetchReturn)) {
                    ArmMixedProgramRunResult stopped{};
                    stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
                    stopped.requestedSteps = 1U;
                    stopped.hasLastStep = true;
                    stopped.lastInstructionSet = readArmInstructionSetState(cpu);
                    stopped.pcBefore = stopped.pcAfter = pc;
                    return {ArmInterruptStepStatus::kStopped, stopped};
                }
                if (enterArmException(cpu, context,
                        planArmException(ArmExceptionKind::kPrefetchAbort, vectorBase,
                                         cpu.cpsr, prefetchReturn)))
                    return {ArmInterruptStepStatus::kPrefetchAbortTaken, {}};
                // A failed exception entry must not fall through to execution.
                ArmMixedProgramRunResult stopped{};
                stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
                stopped.requestedSteps = 1U;
                stopped.hasLastStep = true;
                stopped.lastInstructionSet = readArmInstructionSetState(cpu);
                stopped.pcBefore = stopped.pcAfter = pc;
                return {ArmInterruptStepStatus::kStopped, stopped};
            }
        }
        bool swi = false;
        bool undefined = false;
        std::uint32_t advance = 0U;
        std::uint32_t immediate = 0U;
        if (readArmInstructionSetState(cpu) == ArmInstructionSetState::kA32) {
            std::uint32_t op = 0U;
            if ((pc & 3U) == 0U && pc <= 0xFFFFFFFBU && memory.read32(pc, op)) {
                const auto cond = static_cast<std::uint8_t>(op >> 28U);
                const bool isSwi = (op & 0x0F000000U) == 0x0F000000U && cond < 15U;
                // Explicit UDF encoding, not every unsupported instruction.
                const bool isUdf = (op & 0x0FF000F0U) == 0x07F000F0U && cond < 15U;
                if ((isSwi || isUdf) && !evaluateArmConditionForState(cond, cpu)) {
                    cpu.registers[kArmProgramCounter] = pc + 4U;
                    ArmMixedProgramRunResult skipped{};
                    skipped.status = ArmMixedProgramRunStatus::kStepLimitReached;
                    skipped.requestedSteps = 1U;
                    skipped.completedSteps = 1U;
                    skipped.hasLastStep = true;
                    skipped.lastInstructionSet = ArmInstructionSetState::kA32;
                    skipped.pcBefore = pc;
                    skipped.pcAfter = pc + 4U;
                    skipped.a32Status = ArmProgramStepStatus::kConditionFailed;
                    return {ArmInterruptStepStatus::kInstructionExecuted, skipped};
                }
                // MOVS PC, LR and SUBS PC, LR, #imm are common exception
                // returns. Restore SPSR and banked registers atomically.
                const bool movReturn = (op & 0x0FFFFFFFU) == 0x01B0F00EU;
                const bool subReturn = (op & 0x0FFFFF00U) == 0x025EF000U;
                if ((movReturn || subReturn) && cond < 15U &&
                    !evaluateArmConditionForState(cond, cpu)) {
                    cpu.registers[kArmProgramCounter] = pc + 4U;
                    ArmMixedProgramRunResult skipped{};
                    skipped.status = ArmMixedProgramRunStatus::kStepLimitReached;
                    skipped.requestedSteps = skipped.completedSteps = 1U;
                    skipped.hasLastStep = true;
                    skipped.lastInstructionSet = ArmInstructionSetState::kA32;
                    skipped.pcBefore = pc;
                    skipped.pcAfter = pc + 4U;
                    skipped.a32Status = ArmProgramStepStatus::kConditionFailed;
                    return {ArmInterruptStepStatus::kInstructionExecuted, skipped};
                }
                if ((movReturn || subReturn) && cond < 15U &&
                    evaluateArmConditionForState(cond, cpu)) {
                    const unsigned rotate = ((op >> 8U) & 15U) * 2U;
                    const std::uint32_t imm = op & 255U;
                    const std::uint32_t value = rotate == 0U ? imm :
                            ((imm >> rotate) | (imm << (32U - rotate)));
                    const auto dest = movReturn ? cpu.registers[14] : cpu.registers[14] - value;
                    if (returnFromArmException(cpu, context, dest)) {
                        ArmMixedProgramRunResult done{};
                        done.status = ArmMixedProgramRunStatus::kStepLimitReached;
                        done.requestedSteps = done.completedSteps = 1U;
                        done.hasLastStep = true;
                        done.lastInstructionSet = ArmInstructionSetState::kA32;
                        done.pcBefore = pc;
                        done.pcAfter = cpu.registers[kArmProgramCounter];
                        done.a32Status = ArmProgramStepStatus::kExecuted;
                        return {ArmInterruptStepStatus::kInstructionExecuted, done};
                    }
                    // A malformed SPSR cannot be restored. Do not execute the
                    // opcode through the ordinary decoder or change CPU state.
                    ArmMixedProgramRunResult stopped{};
                    stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
                    stopped.requestedSteps = 1U;
                    stopped.hasLastStep = true;
                    stopped.lastInstructionSet = ArmInstructionSetState::kA32;
                    stopped.pcBefore = stopped.pcAfter = pc;
                    return {ArmInterruptStepStatus::kStopped, stopped};
                }
                immediate = op & 0x00FFFFFFU;
                swi = isSwi;
                undefined = isUdf;
                advance = 4U;
            }
        } else {
            std::uint16_t op = 0U;
            if ((pc & 1U) == 0U && pc <= 0xFFFFFFFDU && memory.read16(pc, op)) {
                immediate = op & 0xFFU;
                swi = (op & 0xFF00U) == 0xDF00U;
                undefined = (op & 0xFF00U) == 0xDE00U;
                advance = 2U;
            }
        }
        if (swi || undefined) {
            // Reject an unrepresentable return address before changing CPU state.
            std::uint32_t exceptionReturn = 0U;
            if (!checkedArmExceptionReturnAddress(pc, advance, exceptionReturn)) {
                ArmMixedProgramRunResult stopped{};
                stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
                stopped.requestedSteps = 1U;
                stopped.hasLastStep = true;
                stopped.lastInstructionSet = readArmInstructionSetState(cpu);
                stopped.pcBefore = stopped.pcAfter = pc;
                return {ArmInterruptStepStatus::kStopped, stopped};
            }
            if (enterArmException(cpu, context,
                    planArmException(undefined ? ArmExceptionKind::kUndefined : ArmExceptionKind::kSoftwareInterrupt,
                                     vectorBase, cpu.cpsr, exceptionReturn)))
                return {undefined ? ArmInterruptStepStatus::kUndefinedInstructionTaken : ArmInterruptStepStatus::kSoftwareInterruptTaken, {}, swi ? immediate : 0U};
            // Invalid processor mode: do not execute a synchronous exception as an ordinary instruction.
            ArmMixedProgramRunResult stopped{};
            stopped.status = ArmMixedProgramRunStatus::kStoppedOnError;
            stopped.requestedSteps = 1U;
            stopped.hasLastStep = true;
            stopped.lastInstructionSet = readArmInstructionSetState(cpu);
            stopped.pcBefore = stopped.pcAfter = pc;
            return {ArmInterruptStepStatus::kStopped, stopped};
        }
    }
    auto result = policy
            ? runArmMixedProgram(target, cpu, memory, 1U, *policy)
            : runArmMixedProgram(target, cpu, memory, 1U);
    // A supported data transfer that faults must not be reported as an
    // unsupported opcode. ARM data abort LR is the faulting instruction + 8.
    const bool dataAbort = result.status == ArmMixedProgramRunStatus::kStoppedOnError &&
            ((result.lastInstructionSet == ArmInstructionSetState::kA32 &&
              result.a32Status == ArmProgramStepStatus::kDataAbort) ||
             (result.lastInstructionSet == ArmInstructionSetState::kThumb &&
              result.thumbExecuteStatus == ArmThumbExecuteStatus::kDataAbort));
    if (dataAbort) {
        // Data Abort LR is the faulting instruction + 8. Never wrap this
        // architectural return address at the top of the 32-bit address space.
        // Both bounded executors leave CPU state untouched on a failed transfer.
        std::uint32_t dataAbortReturn = 0U;
        if (!checkedArmExceptionReturnAddress(pc, 8U, dataAbortReturn))
            return {ArmInterruptStepStatus::kStopped, result};
        if (enterArmException(cpu, context, planArmException(
                ArmExceptionKind::kDataAbort, vectorBase, cpu.cpsr, dataAbortReturn)))
            return {ArmInterruptStepStatus::kDataAbortTaken, result};
    }
    return {result.status == ArmMixedProgramRunStatus::kStepLimitReached
            ? ArmInterruptStepStatus::kInstructionExecuted
            : ArmInterruptStepStatus::kStopped, result};
}
} // namespace cyber3ds
