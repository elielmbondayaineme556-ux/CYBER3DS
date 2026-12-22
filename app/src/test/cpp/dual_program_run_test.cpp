#include "dual_program_run.h"
#include <cassert>
#include <cstdio>
using namespace cyber3ds;
int main() {
    std::uint32_t value = 0U;
    std::uint8_t a[16]{}, b[16]{};
    ArmMemoryBus mem9(a, sizeof a), mem11(b, sizeof b);
    assert(mem9.write32(0U, 0xE3A00001U)); // MOV r0,#1
    assert(mem11.write32(0U, 0xE3A00002U)); // MOV r0,#2
    DualCpuState state{};
    DualCpuRunner runner(1U);
    auto result = runDualPrograms(runner, state, mem9, mem11, 2U);
    assert(!result.scheduler.stopped && result.scheduler.slicesCompleted == 2U);
    assert(result.hasProgramResult);
    assert(state.arm9.registers[0] == 1U && state.arm11.registers[0] == 2U);
    assert(state.arm9.registers[15] == 4U && state.arm11.registers[15] == 4U);
    auto empty = runDualPrograms(runner, state, mem9, mem11, 0U);
    assert(!empty.hasProgramResult && empty.scheduler.slicesCompleted == 0U);
    // Unsupported instruction must stop the scheduler without running the other CPU.
    runner.reset();
    state = DualCpuState{};
    assert(mem9.write32(0U, 0xFFFFFFFFU));
    auto failed = runDualPrograms(runner, state, mem9, mem11, 2U);
    assert(failed.scheduler.stopped && failed.scheduler.slicesCompleted == 0U);
    assert(failed.hasProgramResult);
    assert(failed.lastProgram.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(state.arm11.registers[15] == 0U);
    // A zero quantum is normalized to one instruction per slice.
    runner.reset();
    state = DualCpuState{};
    assert(mem9.write32(0U, 0xE3A00001U));
    assert(mem9.write32(4U, 0xE3A01003U));
    DualCpuRunner single(0U);
    auto first = runDualPrograms(single, state, mem9, mem11, 1U);
    assert(!first.scheduler.stopped && state.arm9.registers[15] == 4U);
    auto second = runDualPrograms(single, state, mem9, mem11, 1U);
    assert(!second.scheduler.stopped && second.scheduler.lastCpu == CpuId::Arm11);
    auto third = runDualPrograms(single, state, mem9, mem11, 1U);
    assert(!third.scheduler.stopped && state.arm9.registers[1] == 3U);
    assert(state.arm9.registers[15] == 8U && state.arm11.registers[15] == 4U);
    // ARM9 may switch from A32 to Thumb without changing ARM11's
    // independent instruction-set state; the scheduler then resumes ARM9
    // in Thumb on its next slice.
    std::uint8_t mixed9[32]{}, mixed11[64]{};
    ArmMemoryBus mixedMem9(mixed9, sizeof mixed9);
    ArmMemoryBus mixedMem11(mixed11, sizeof mixed11);
    assert(mixedMem9.write32(0U, 0xE12FFF13U)); // BX R3 -> Thumb address 8.
    assert(mixedMem9.write16(8U, 0x200BU)); // MOVS R0, #11.
    assert(mixedMem11.write16(0U, 0x2007U)); // MOVS R0, #7.
    DualCpuState mixedState{};
    assert(writeArmRegister(mixedState.arm9, kArmProgramCounter, 0U));
    assert(writeArmRegister(mixedState.arm9, 3U, 9U));
    assert(writeArmRegister(mixedState.arm11, kArmProgramCounter, 0U));
    writeArmInstructionSetState(
            mixedState.arm11, ArmInstructionSetState::kThumb);
    DualCpuRunner mixedRunner(1U);
    const auto mixed = runDualPrograms(
            mixedRunner, mixedState, mixedMem9, mixedMem11, 3U);
    assert(!mixed.scheduler.stopped && mixed.scheduler.slicesCompleted == 3U);
    assert(mixed.scheduler.lastCpu == CpuId::Arm9);
    assert(readArmRegister(mixedState.arm9, 0U, value) && value == 11U);
    assert(readArmRegister(mixedState.arm9, kArmProgramCounter, value) &&
            value == 10U);
    assert(readArmInstructionSetState(mixedState.arm9) ==
            ArmInstructionSetState::kThumb);
    assert(readArmRegister(mixedState.arm11, 0U, value) && value == 7U);
    assert(readArmRegister(mixedState.arm11, kArmProgramCounter, value) &&
            value == 2U);
    assert(readArmInstructionSetState(mixedState.arm11) ==
            ArmInstructionSetState::kThumb);
    // A failure on ARM11 must preserve the completed ARM9 slice.
    single.reset();
    state = DualCpuState{};
    assert(mem11.write32(0U, 0xFFFFFFFFU));
    auto partial = runDualPrograms(single, state, mem9, mem11, 3U);
    assert(partial.scheduler.stopped && partial.scheduler.slicesCompleted == 1U);
    assert(partial.scheduler.lastCpu == CpuId::Arm11);
    assert(partial.lastProgram.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(state.arm9.registers[15] == 4U && state.arm11.registers[15] == 0U);
    // Interrupt delivery must affect only the selected CPU.
    state = DualCpuState{};
    state.arm9.cpsr = 0x10U;
    state.arm11.cpsr = 0x10U;
    assert(deliverDualInterrupt(state, CpuId::Arm11, ArmExceptionKind::kIrq, 0U, 0x104U)
            == ArmInterruptDelivery::kDelivered);
    assert(state.arm9.cpsr == 0x10U && state.arm9.registers[15] == 0U);
    assert(state.arm11.registers[15] == 24U && state.arm11.registers[14] == 0x104U);
    assert(exceptionBank(state.arm11Exceptions.banks, 0x12U)->spsr == 0x10U);
    assert(deliverDualInterrupt(state, CpuId::Arm11, ArmExceptionKind::kIrq, 0U, 0U)
            == ArmInterruptDelivery::kMasked);

    // ARM11 returns from its IRQ using its own banked SPSR/LR; ARM9 stays intact.
    state = DualCpuState{};
    state.arm9.cpsr = 0x1FU;
    state.arm9.registers[15] = 0x80U;
    state.arm9.registers[0] = 0xA9U;
    state.arm11.cpsr = 0x10U;
    state.arm11.registers[15] = 0x100U;
    state.arm11.registers[0] = 0x11U;
    assert(mixedMem11.write32(24U, 0xE1B0F00EU)); // MOVS PC, LR: IRQ return.
    assert(deliverDualInterrupt(state, CpuId::Arm11, ArmExceptionKind::kIrq,
                                0U, 0x104U) == ArmInterruptDelivery::kDelivered);
    assert(state.arm11.registers[15] == 24U);
    assert(state.arm9.registers[15] == 0x80U && state.arm9.registers[0] == 0xA9U);
    const auto irqReturn = stepArmWithInterrupts(
            CpuTarget::kArm11, state.arm11, mixedMem11,
            state.arm11Exceptions, {}, 0U, 0U);
    assert(irqReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm11.cpsr == 0x10U && state.arm11.registers[15] == 0x104U);
    assert(state.arm11.registers[0] == 0x11U);
    assert(state.arm9.cpsr == 0x1FU && state.arm9.registers[15] == 0x80U);

    // Pending IRQs are isolated per CPU and survive masking until accepted.
    state = DualCpuState{};
    state.arm9.cpsr = 0x90U; // IRQ masked on ARM9.
    state.arm11.cpsr = 0x10U;
    requestDualInterrupt(state, CpuId::Arm9, ArmExceptionKind::kIrq);
    requestDualInterrupt(state, CpuId::Arm11, ArmExceptionKind::kIrq);
    assert(deliverPendingDualInterrupt(state, CpuId::Arm9, 0U, 0x204U)
            == ArmInterruptDelivery::kMasked);
    assert(state.arm9Pending.irq && state.arm11Pending.irq);
    assert(deliverPendingDualInterrupt(state, CpuId::Arm11, 0U, 0x304U)
            == ArmInterruptDelivery::kDelivered);
    assert(!state.arm11Pending.irq && state.arm9Pending.irq);
    state.arm9.cpsr &= ~0x80U;
    assert(deliverPendingDualInterrupt(state, CpuId::Arm9, 0U, 0x204U)
            == ArmInterruptDelivery::kDelivered);
    assert(!state.arm9Pending.irq && state.arm9.registers[15] == 24U);
    assert(state.arm11.registers[14] == 0x304U);

    // FIQ has priority over IRQ on the same CPU; IRQ remains queued.
    state = DualCpuState{};
    state.arm9.cpsr = 0x10U;
    requestDualInterrupt(state, CpuId::Arm9, ArmExceptionKind::kIrq);
    requestDualInterrupt(state, CpuId::Arm9, ArmExceptionKind::kFiq);
    assert(deliverPendingDualInterrupt(state, CpuId::Arm9, 0U, 0x404U)
            == ArmInterruptDelivery::kDelivered);
    assert(state.arm9.registers[15] == 28U);
    assert(!state.arm9Pending.fiq && state.arm9Pending.irq);
    assert(exceptionBank(state.arm9Exceptions.banks, 0x11U)->spsr == 0x10U);
    // FIQ entry masks IRQ. The queued IRQ is not discarded.
    assert(deliverPendingDualInterrupt(state, CpuId::Arm9, 0U, 0x408U)
            == ArmInterruptDelivery::kMasked);
    assert(state.arm9Pending.irq);
    state.arm9.cpsr = 0x10U; // Model return from FIQ with IRQ unmasked.
    assert(deliverPendingDualInterrupt(state, CpuId::Arm9, 0U, 0x408U)
            == ArmInterruptDelivery::kDelivered);
    assert(!state.arm9Pending.irq && state.arm9.registers[15] == 24U);

    std::uint8_t irqMemory9[64]{}, irqMemory11[64]{};
    ArmMemoryBus irqMem9(irqMemory9, sizeof irqMemory9);
    ArmMemoryBus irqMem11(irqMemory11, sizeof irqMemory11);

    // Delivering an interrupt consumes a scheduler tick but is not an
    // executed program instruction, so no instruction result is reported.
    DualCpuState deliveryOnlyState{};
    deliveryOnlyState.arm9.cpsr = 0x10U;
    requestDualInterrupt(deliveryOnlyState, CpuId::Arm9, ArmExceptionKind::kIrq);
    DualCpuRunner deliveryOnlyRunner(1U);
    const auto deliveryOnly = runDualProgramsWithInterrupts(
            deliveryOnlyRunner, deliveryOnlyState, irqMem9, irqMem11, 1U, 0U);
    assert(!deliveryOnly.scheduler.stopped);
    assert(deliveryOnlyState.arm9.registers[15] == 24U);
    assert(!deliveryOnly.hasProgramResult);

    // A PC+4 return address must not wrap around uint32 and vector an
    // interrupt to a fabricated low address.
    DualCpuState overflowPcState{};
    overflowPcState.arm9.cpsr = 0x10U;
    overflowPcState.arm9.registers[15] = 0xFFFFFFFCU;
    requestDualInterrupt(overflowPcState, CpuId::Arm9, ArmExceptionKind::kIrq);
    std::uint8_t overflowPcMemory[4]{};
    ArmMemoryBus overflowPcBus(overflowPcMemory, sizeof overflowPcMemory);
    const auto overflowPcStep = stepDualCpuWithPendingInterrupt(
            overflowPcState, CpuId::Arm9, overflowPcBus, 0U);
    assert(overflowPcStep.status == DualCpuStepStatus::kStopped);
    assert(overflowPcStep.interrupt == ArmInterruptDelivery::kInvalidState);
    assert(overflowPcState.arm9.registers[15] == 0xFFFFFFFCU);
    assert(overflowPcState.arm9Pending.irq);
    assert(overflowPcState.arm9.cpsr == 0x10U);

    // The interrupt-aware scheduler samples ARM9's queued IRQ at an
    // instruction boundary, vectors first, then executes the handler.
    assert(irqMem9.write32(0U, 0xE3A01003U)); // Interrupted MOV r1,#3.
    assert(irqMem9.write32(24U, 0xE3A00009U)); // IRQ vector: MOV r0,#9.
    DualCpuState irqState{};
    irqState.arm9.cpsr = 0x10U;
    irqState.arm11.cpsr = 0x10U;
    requestDualInterrupt(irqState, CpuId::Arm9, ArmExceptionKind::kIrq);
    DualCpuRunner irqRunner(2U);
    const auto irqRun = runDualProgramsWithInterrupts(
            irqRunner, irqState, irqMem9, irqMem11, 1U, 0U);
    assert(!irqRun.scheduler.stopped && irqRun.scheduler.slicesCompleted == 1U);
    assert(irqState.arm9.registers[15] == 28U);
    assert(irqState.arm9.registers[0] == 9U);
    assert(irqState.arm9.registers[1] == 0U); // Interrupted opcode was not run.
    assert(!irqState.arm9Pending.irq);
    assert(irqState.arm11.registers[15] == 0U);
    assert(!irqState.arm11Pending.irq && !irqState.arm11Pending.fiq);

    // The scheduler must execute the IRQ handler's exception return, then
    // resume the interrupted ARM9 instruction on the next abstract tick.
    assert(irqMem9.write32(4U, 0xE3A02005U)); // Resumed MOV r2,#5.
    assert(irqMem9.write32(24U, 0xE1B0F00EU)); // Handler: MOVS PC,LR.
    DualCpuState resumeState{};
    resumeState.arm9.cpsr = 0x10U;
    resumeState.arm11.cpsr = 0x10U;
    requestDualInterrupt(resumeState, CpuId::Arm9, ArmExceptionKind::kIrq);
    DualCpuRunner resumeRunner(3U);
    const auto resumed = runDualProgramsWithInterrupts(
            resumeRunner, resumeState, irqMem9, irqMem11, 1U, 0U);
    assert(!resumed.scheduler.stopped && resumed.scheduler.slicesCompleted == 1U);
    assert(resumeState.arm9.cpsr == 0x10U);
    assert(resumeState.arm9.registers[15] == 8U);
    assert(resumeState.arm9.registers[2] == 5U);
    assert(resumeState.arm9.registers[1] == 0U);
    assert(!resumeState.arm9Pending.irq);
    assert(resumeState.arm11.registers[15] == 0U);

    // FIQ uses its private R8-R12 bank and restores the shared bank on return.
    std::uint8_t fiqMemory9[64]{}, fiqMemory11[16]{};
    ArmMemoryBus fiqMem9(fiqMemory9, sizeof fiqMemory9);
    ArmMemoryBus fiqMem11(fiqMemory11, sizeof fiqMemory11);
    assert(fiqMem9.write32(4U, 0xE3A03007U));  // Resumed MOV r3,#7.
    assert(fiqMem9.write32(28U, 0xE3A08063U)); // FIQ handler: MOV r8,#99.
    assert(fiqMem9.write32(32U, 0xE1B0F00EU)); // Return from FIQ.
    DualCpuState fiqState{};
    fiqState.arm9.cpsr = 0x10U;
    fiqState.arm11.cpsr = 0x10U;
    fiqState.arm9.registers[8] = 0xA8U;
    fiqState.arm9.registers[9] = 0xA9U;
    requestDualInterrupt(fiqState, CpuId::Arm9, ArmExceptionKind::kFiq);
    DualCpuRunner fiqRunner(4U);
    const auto fiqRun = runDualProgramsWithInterrupts(
            fiqRunner, fiqState, fiqMem9, fiqMem11, 1U, 0U);
    assert(!fiqRun.scheduler.stopped && fiqRun.scheduler.slicesCompleted == 1U);
    assert(fiqState.arm9.cpsr == 0x10U);
    assert(fiqState.arm9.registers[15] == 8U);
    assert(fiqState.arm9.registers[3] == 7U);
    assert(fiqState.arm9.registers[8] == 0xA8U);
    assert(fiqState.arm9.registers[9] == 0xA9U);
    assert(fiqState.arm9Exceptions.fiqR8R12[0] == 99U);
    assert(fiqState.arm9Exceptions.fiqR8R12[1] == 0U);
    assert(fiqState.arm11.registers[15] == 0U);
    assert(!fiqState.arm9Pending.fiq);

    // When both lines are pending, FIQ is accepted first. Its return restores
    // the unmasked state, allowing the queued IRQ to be accepted afterwards.
    std::uint8_t priorityMemory9[64]{}, priorityMemory11[16]{};
    ArmMemoryBus priorityMem9(priorityMemory9, sizeof priorityMemory9);
    ArmMemoryBus priorityMem11(priorityMemory11, sizeof priorityMemory11);
    assert(priorityMem9.write32(24U, 0xE3A04004U)); // IRQ handler: MOV r4,#4.
    assert(priorityMem9.write32(28U, 0xE1B0F00EU)); // FIQ handler: return.
    DualCpuState priorityState{};
    priorityState.arm9.cpsr = 0x10U;
    priorityState.arm11.cpsr = 0x10U;
    requestDualInterrupt(priorityState, CpuId::Arm9, ArmExceptionKind::kIrq);
    requestDualInterrupt(priorityState, CpuId::Arm9, ArmExceptionKind::kFiq);
    DualCpuRunner priorityRunner(4U);
    const auto priorityRun = runDualProgramsWithInterrupts(
            priorityRunner, priorityState, priorityMem9, priorityMem11, 1U, 0U);
    assert(!priorityRun.scheduler.stopped && priorityRun.scheduler.slicesCompleted == 1U);
    std::fprintf(stderr, "priority debug: cpsr=%08x pc=%08x r4=%08x fiq=%d irq=%d slices=%u stopped=%d\\n", priorityState.arm9.cpsr, priorityState.arm9.registers[15], priorityState.arm9.registers[4], priorityState.arm9Pending.fiq, priorityState.arm9Pending.irq, priorityRun.scheduler.slicesCompleted, priorityRun.scheduler.stopped);\n    assert(priorityState.arm9.cpsr == 0x12U);
    assert(priorityState.arm9.registers[15] == 28U);
    assert(priorityState.arm9.registers[4] == 4U);
    assert(!priorityState.arm9Pending.fiq && !priorityState.arm9Pending.irq);
    assert(priorityState.arm11.registers[15] == 0U);

    // Nested mode transition: FIQ entry from IRQ mode must preserve the IRQ
    // banked stack/link registers, then restore them when returning to IRQ.
    DualCpuState nestedState{};
    nestedState.arm9.cpsr = 0x12U; // IRQ mode, IRQ unmasked.
    nestedState.arm9.registers[13] = 0x1300U;
    nestedState.arm9.registers[14] = 0x1400U;
    nestedState.arm9.registers[8] = 0x8800U;
    assert(deliverDualInterrupt(nestedState, CpuId::Arm9,
            ArmExceptionKind::kFiq, 0U, 0x1500U)
            == ArmInterruptDelivery::kDelivered);
    assert(nestedState.arm9.cpsr == 0xD1U);
    assert(nestedState.arm9.registers[15] == 28U);
    assert(nestedState.arm9.registers[13] != 0x1300U);
    assert(nestedState.arm9.registers[8] == 0U);
    assert(exceptionBank(nestedState.arm9Exceptions.banks, 0x12U)->sp == 0x1300U);
    assert(exceptionBank(nestedState.arm9Exceptions.banks, 0x12U)->lr == 0x1400U);
    nestedState.arm9.registers[8] = 0xF800U;
    assert(returnFromArmException(nestedState.arm9,
            nestedState.arm9Exceptions, 0x1500U));
    assert(nestedState.arm9.cpsr == 0x12U);
    assert(nestedState.arm9.registers[13] == 0x1300U);
    assert(nestedState.arm9.registers[14] == 0x1400U);
    assert(nestedState.arm9.registers[8] == 0x8800U);
    assert(nestedState.arm9Exceptions.fiqR8R12[0] == 0xF800U);

    // User and System modes share the unbanked SP/LR storage on exception
    // entry and must recover their own values after exception return.
    const std::uint32_t sourceModes[] = {0x10U, 0x1FU};
    for (const std::uint32_t sourceMode : sourceModes) {
        ArmCpuState modeCpu{};
        ArmExceptionContext modeContext{};
        modeCpu.cpsr = sourceMode;
        modeCpu.registers[13] = 0xA000U + sourceMode;
        modeCpu.registers[14] = 0xB000U + sourceMode;
        modeCpu.registers[8] = 0xC000U + sourceMode;
        const auto modePlan = planArmException(
                ArmExceptionKind::kIrq, 0U, modeCpu.cpsr, 0xD000U);
        assert(enterArmException(modeCpu, modeContext, modePlan));
        assert(modeCpu.cpsr == ((sourceMode & ~0x3FU) | 0x92U));
        assert(modeCpu.registers[15] == 24U);
        assert(modeContext.userSystem.sp == 0xA000U + sourceMode);
        assert(modeContext.userSystem.lr == 0xB000U + sourceMode);
        assert(modeCpu.registers[8] == 0xC000U + sourceMode);
        modeCpu.registers[13] = 0xE000U;
        modeCpu.registers[14] = 0xF000U;
        assert(returnFromArmException(modeCpu, modeContext, 0xD000U));
        assert(modeCpu.cpsr == sourceMode);
        assert(modeCpu.registers[13] == 0xA000U + sourceMode);
        assert(modeCpu.registers[14] == 0xB000U + sourceMode);
        assert(modeCpu.registers[15] == 0xD000U);
        assert(modeCpu.registers[8] == 0xC000U + sourceMode);
        assert(exceptionBank(modeContext.banks, 0x12U)->sp == 0xE000U);
        assert(exceptionBank(modeContext.banks, 0x12U)->lr == 0xF000U);
    }

    // Supervisor, Abort and Undefined each require independent SP/LR/SPSR
    // banks and must restore the interrupted User state on exception return.
    struct ExceptionCase {
        ArmExceptionKind kind;
        std::uint32_t mode;
        std::uint32_t vector;
    };
    const ExceptionCase exceptionCases[] = {
        {ArmExceptionKind::kSoftwareInterrupt, 0x13U, 8U},
        {ArmExceptionKind::kPrefetchAbort, 0x17U, 12U},
        {ArmExceptionKind::kDataAbort, 0x17U, 16U},
        {ArmExceptionKind::kUndefined, 0x1BU, 4U}
    };
    for (const auto& testCase : exceptionCases) {
        ArmCpuState exceptionCpu{};
        ArmExceptionContext exceptionContext{};
        exceptionCpu.cpsr = 0x10U;
        exceptionCpu.registers[13] = 0x11110000U;
        exceptionCpu.registers[14] = 0x22220000U;
        const auto plan = planArmException(
                testCase.kind, 0U, exceptionCpu.cpsr, 0x33330000U);
        assert((plan.newCpsr & 0x1FU) == testCase.mode);
        assert(plan.vector == testCase.vector);
        assert(enterArmException(exceptionCpu, exceptionContext, plan));
        assert(exceptionCpu.cpsr == plan.newCpsr);
        assert(exceptionCpu.registers[15] == testCase.vector);
        assert(exceptionBank(exceptionContext.banks, testCase.mode)->spsr
                == 0x10U);
        exceptionCpu.registers[13] = 0x44440000U + testCase.mode;
        exceptionCpu.registers[14] = 0x55550000U + testCase.mode;
        assert(returnFromArmException(exceptionCpu, exceptionContext, 0x33330000U));
        assert(exceptionCpu.cpsr == 0x10U);
        assert(exceptionCpu.registers[13] == 0x11110000U);
        assert(exceptionCpu.registers[14] == 0x22220000U);
        assert(exceptionCpu.registers[15] == 0x33330000U);
        assert(exceptionBank(exceptionContext.banks, testCase.mode)->sp
                == 0x44440000U + testCase.mode);
        assert(exceptionBank(exceptionContext.banks, testCase.mode)->lr
                == 0x55550000U + testCase.mode);
    }

    // Invalid exception targets must be rejected without partially changing
    // the active CPU or any banked register state.
    ArmCpuState invalidEntryCpu{};
    ArmExceptionContext invalidEntryContext{};
    invalidEntryCpu.cpsr = 0x10U;
    invalidEntryCpu.registers[8] = 0x8888U;
    invalidEntryCpu.registers[13] = 0x1313U;
    invalidEntryCpu.registers[14] = 0x1414U;
    invalidEntryCpu.registers[15] = 0x1515U;
    const auto invalidEntryPlan = ArmExceptionPlan{
            0x28U, 0x10U, 0x16U, 0x2020U};
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext,
            invalidEntryPlan));
    assert(invalidEntryCpu.cpsr == 0x10U);
    assert(invalidEntryCpu.registers[8] == 0x8888U);
    assert(invalidEntryCpu.registers[13] == 0x1313U);
    assert(invalidEntryCpu.registers[14] == 0x1414U);
    assert(invalidEntryCpu.registers[15] == 0x1515U);
    assert(invalidEntryContext.userSystem.sp == 0U);
    assert(invalidEntryContext.userSystem.lr == 0U);

    // Exception vectors must be word-aligned and entered in ARM state with
    // IRQ masked. Malformed plans are rejected before touching CPU state.
    auto malformedPlan = planArmException(
            ArmExceptionKind::kIrq, 0U, invalidEntryCpu.cpsr, 0x2020U);
    malformedPlan.newCpsr |= 0x20U; // Thumb state is not valid on exception entry.
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext, malformedPlan));
    malformedPlan = planArmException(
            ArmExceptionKind::kIrq, 0U, invalidEntryCpu.cpsr, 0x2020U);
    malformedPlan.newCpsr &= ~0x80U; // IRQ mask must be set.
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext, malformedPlan));
    malformedPlan = planArmException(
            ArmExceptionKind::kIrq, 0U, invalidEntryCpu.cpsr, 0x2020U);
    malformedPlan.vector |= 0x1U;
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext, malformedPlan));
    malformedPlan = planArmException(
            ArmExceptionKind::kFiq, 0U, invalidEntryCpu.cpsr, 0x2020U);
    malformedPlan.newCpsr &= ~0x40U; // FIQ entry must mask further FIQs.
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext, malformedPlan));
    assert(invalidEntryCpu.cpsr == 0x10U);
    assert(invalidEntryCpu.registers[13] == 0x1313U);
    assert(invalidEntryCpu.registers[14] == 0x1414U);
    assert(invalidEntryCpu.registers[15] == 0x1515U);

    // A vector-base addition that would wrap uint32 must be rejected.
    const auto overflowingVectorPlan = planArmException(
            ArmExceptionKind::kIrq, 0xFFFFFFF0U, invalidEntryCpu.cpsr, 0x2020U);
    assert(!overflowingVectorPlan.valid);
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext,
            overflowingVectorPlan));
    assert(invalidEntryCpu.cpsr == 0x10U);
    assert(invalidEntryCpu.registers[13] == 0x1313U);
    assert(invalidEntryCpu.registers[14] == 0x1414U);
    assert(invalidEntryCpu.registers[15] == 0x1515U);
    assert(invalidEntryContext.userSystem.sp == 0U);
    assert(invalidEntryContext.userSystem.lr == 0U);

    // Unknown exception enum values must produce an invalid plan and be
    // rejected without changing CPU or bank state.
    const auto unknownKind = static_cast<ArmExceptionKind>(0xFFU);
    const auto unknownPlan = planArmException(
            unknownKind, 0U, invalidEntryCpu.cpsr, 0x2020U);
    assert(!unknownPlan.valid);
    assert(!enterArmException(invalidEntryCpu, invalidEntryContext, unknownPlan));
    assert(invalidEntryCpu.cpsr == 0x10U);
    assert(invalidEntryCpu.registers[13] == 0x1313U);
    assert(invalidEntryCpu.registers[14] == 0x1414U);
    assert(invalidEntryCpu.registers[15] == 0x1515U);

    // An invalid saved mode on exception return must likewise leave the
    // current exception state and its bank untouched.
    ArmCpuState invalidReturnCpu{};
    ArmExceptionContext invalidReturnContext{};
    invalidReturnCpu.cpsr = 0x12U;
    invalidReturnCpu.registers[8] = 0x8888U;
    invalidReturnCpu.registers[13] = 0x1313U;
    invalidReturnCpu.registers[14] = 0x1414U;
    invalidReturnCpu.registers[15] = 0x1515U;
    auto* invalidReturnBank = exceptionBank(invalidReturnContext.banks, 0x12U);
    assert(invalidReturnBank != nullptr);
    invalidReturnBank->sp = 0x1212U;
    invalidReturnBank->lr = 0x1222U;
    invalidReturnBank->spsr = 0x16U;
    assert(!returnFromArmException(invalidReturnCpu, invalidReturnContext,
            0x3030U));
    assert(invalidReturnCpu.cpsr == 0x12U);
    assert(invalidReturnCpu.registers[8] == 0x8888U);
    assert(invalidReturnCpu.registers[13] == 0x1313U);
    assert(invalidReturnCpu.registers[14] == 0x1414U);
    assert(invalidReturnCpu.registers[15] == 0x1515U);
    assert(invalidReturnBank->sp == 0x1212U);
    assert(invalidReturnBank->lr == 0x1222U);
    assert(invalidReturnBank->spsr == 0x16U);

    // A mismatched saved CPSR must be rejected before changing CPU or banks.
    ArmCpuState mismatchCpu{};
    ArmExceptionContext mismatchContext{};
    mismatchCpu.cpsr = 0x10U;
    mismatchCpu.registers[8] = 0x8888U;
    mismatchCpu.registers[13] = 0x1313U;
    mismatchCpu.registers[14] = 0x1414U;
    mismatchCpu.registers[15] = 0x1515U;
    auto mismatchPlan = planArmException(
            ArmExceptionKind::kIrq, 0U, 0x1FU, 0x2020U);
    assert(!enterArmException(mismatchCpu, mismatchContext, mismatchPlan));
    assert(mismatchCpu.cpsr == 0x10U);
    assert(mismatchCpu.registers[8] == 0x8888U);
    assert(mismatchCpu.registers[13] == 0x1313U);
    assert(mismatchCpu.registers[14] == 0x1414U);
    assert(mismatchCpu.registers[15] == 0x1515U);
    assert(mismatchContext.userSystem.sp == 0U);
    assert(mismatchContext.userSystem.lr == 0U);

    // An unsupported source CPU mode must also fail atomically.
    ArmCpuState invalidSourceCpu{};
    ArmExceptionContext invalidSourceContext{};
    invalidSourceCpu.cpsr = 0x16U;
    invalidSourceCpu.registers[8] = 0x8888U;
    invalidSourceCpu.registers[13] = 0x1313U;
    invalidSourceCpu.registers[14] = 0x1414U;
    invalidSourceCpu.registers[15] = 0x1515U;
    const auto invalidSourcePlan = planArmException(
            ArmExceptionKind::kIrq, 0U, invalidSourceCpu.cpsr, 0x2020U);
    assert(!enterArmException(invalidSourceCpu, invalidSourceContext,
            invalidSourcePlan));
    assert(invalidSourceCpu.cpsr == 0x16U);
    assert(invalidSourceCpu.registers[8] == 0x8888U);
    assert(invalidSourceCpu.registers[13] == 0x1313U);
    assert(invalidSourceCpu.registers[14] == 0x1414U);
    assert(invalidSourceCpu.registers[15] == 0x1515U);
    assert(invalidSourceContext.userSystem.sp == 0U);
    assert(invalidSourceContext.userSystem.lr == 0U);

    // Exception-mode banks must remain independent when several exception
    // classes are entered sequentially on the same CPU context.
    ArmCpuState bankIsolationCpu{};
    ArmExceptionContext bankIsolationContext{};
    bankIsolationCpu.cpsr = 0x10U;
    bankIsolationCpu.registers[13] = 0x1000U;
    bankIsolationCpu.registers[14] = 0x1100U;
    const auto svcPlan = planArmException(
            ArmExceptionKind::kSoftwareInterrupt, 0U,
            bankIsolationCpu.cpsr, 0x1200U);
    assert(enterArmException(bankIsolationCpu, bankIsolationContext, svcPlan));
    bankIsolationCpu.registers[13] = 0x1300U;
    bankIsolationCpu.registers[14] = 0x1400U;
    assert(returnFromArmException(bankIsolationCpu, bankIsolationContext, 0x1200U));
    bankIsolationCpu.cpsr = 0x10U;
    bankIsolationCpu.registers[13] = 0x2000U;
    bankIsolationCpu.registers[14] = 0x2100U;
    const auto abortPlan = planArmException(
            ArmExceptionKind::kDataAbort, 0U,
            bankIsolationCpu.cpsr, 0x2200U);
    assert(enterArmException(bankIsolationCpu, bankIsolationContext, abortPlan));
    bankIsolationCpu.registers[13] = 0x2300U;
    bankIsolationCpu.registers[14] = 0x2400U;
    assert(returnFromArmException(bankIsolationCpu, bankIsolationContext, 0x2200U));
    const auto* svcBank = exceptionBank(bankIsolationContext.banks, 0x13U);
    const auto* abortBank = exceptionBank(bankIsolationContext.banks, 0x17U);
    assert(svcBank != nullptr && abortBank != nullptr);
    assert(svcBank->sp == 0x1300U && svcBank->lr == 0x1400U);
    assert(svcBank->spsr == 0x10U);
    assert(abortBank->sp == 0x2300U && abortBank->lr == 0x2400U);
    assert(abortBank->spsr == 0x10U);

    // A normal User-mode CPU has no SPSR bank and cannot perform an
    // exception return; rejection must leave all active registers intact.
    ArmCpuState userReturnCpu{};
    ArmExceptionContext userReturnContext{};
    userReturnCpu.cpsr = 0x10U;
    userReturnCpu.registers[8] = 0x8888U;
    userReturnCpu.registers[13] = 0x1313U;
    userReturnCpu.registers[14] = 0x1414U;
    userReturnCpu.registers[15] = 0x1515U;
    assert(!returnFromArmException(userReturnCpu, userReturnContext, 0x3030U));
    assert(userReturnCpu.cpsr == 0x10U);
    assert(userReturnCpu.registers[8] == 0x8888U);
    assert(userReturnCpu.registers[13] == 0x1313U);
    assert(userReturnCpu.registers[14] == 0x1414U);
    assert(userReturnCpu.registers[15] == 0x1515U);

    // Exception return aligns the restored PC according to the saved T bit.
    ArmCpuState thumbReturnCpu{};
    ArmExceptionContext thumbReturnContext{};
    thumbReturnCpu.cpsr = 0x12U;
    auto* thumbIrqBank = exceptionBank(thumbReturnContext.banks, 0x12U);
    assert(thumbIrqBank != nullptr);
    thumbIrqBank->spsr = 0x30U; // System mode, Thumb state.
    assert(returnFromArmException(thumbReturnCpu, thumbReturnContext, 0x3457U));
    assert(thumbReturnCpu.cpsr == 0x30U);
    assert(thumbReturnCpu.registers[15] == 0x3456U);

    ArmCpuState armReturnCpu{};
    ArmExceptionContext armReturnContext{};
    armReturnCpu.cpsr = 0x12U;
    auto* armIrqBank = exceptionBank(armReturnContext.banks, 0x12U);
    assert(armIrqBank != nullptr);
    armIrqBank->spsr = 0x1FU; // System mode, ARM state.
    assert(returnFromArmException(armReturnCpu, armReturnContext, 0x3457U));
    assert(armReturnCpu.cpsr == 0x1FU);
    assert(armReturnCpu.registers[15] == 0x3454U);

    // Exception return restores the complete saved status word, including
    // the condition flags and Q flag, not only the processor mode and T bit.
    ArmCpuState flagReturnCpu{};
    ArmExceptionContext flagReturnContext{};
    flagReturnCpu.cpsr = 0x12U;
    auto* flagIrqBank = exceptionBank(flagReturnContext.banks, 0x12U);
    assert(flagIrqBank != nullptr);
    constexpr std::uint32_t kSavedStatusWithFlags = 0xF800001FU;
    flagIrqBank->spsr = kSavedStatusWithFlags;
    assert(returnFromArmException(flagReturnCpu, flagReturnContext, 0x4567U));
    assert(flagReturnCpu.cpsr == kSavedStatusWithFlags);
    assert(flagReturnCpu.registers[15] == 0x4564U);

    // An unsupported saved mode must be rejected without changing CPU state
    // or the outgoing exception bank.
    ArmCpuState invalidSavedModeCpu{};
    ArmExceptionContext invalidSavedModeContext{};
    invalidSavedModeCpu.cpsr = 0x12U;
    invalidSavedModeCpu.registers[8] = 0x8888U;
    invalidSavedModeCpu.registers[13] = 0x1313U;
    invalidSavedModeCpu.registers[14] = 0x1414U;
    invalidSavedModeCpu.registers[15] = 0x1515U;
    auto* invalidSavedModeBank =
            exceptionBank(invalidSavedModeContext.banks, 0x12U);
    assert(invalidSavedModeBank != nullptr);
    invalidSavedModeBank->sp = 0x1212U;
    invalidSavedModeBank->lr = 0x1222U;
    invalidSavedModeBank->spsr = 0x16U;
    assert(!returnFromArmException(invalidSavedModeCpu,
            invalidSavedModeContext, 0x3030U));
    assert(invalidSavedModeCpu.cpsr == 0x12U);
    assert(invalidSavedModeCpu.registers[8] == 0x8888U);
    assert(invalidSavedModeCpu.registers[13] == 0x1313U);
    assert(invalidSavedModeCpu.registers[14] == 0x1414U);
    assert(invalidSavedModeCpu.registers[15] == 0x1515U);
    assert(invalidSavedModeBank->sp == 0x1212U);
    assert(invalidSavedModeBank->lr == 0x1222U);
    assert(invalidSavedModeBank->spsr == 0x16U);

    // A misaligned vector base must not mutate CPU state or exception banks.
    ArmCpuState badVectorCpu{};
    ArmExceptionContext badVectorContext{};
    badVectorCpu.cpsr = 0x10U;
    badVectorCpu.registers[13] = 0x1313U;
    badVectorCpu.registers[14] = 0x1414U;
    badVectorCpu.registers[15] = 0x1515U;
    const auto badVectorPlan = planArmException(
            ArmExceptionKind::kIrq, 0x101U, badVectorCpu.cpsr, 0x2020U);
    assert(!enterArmException(badVectorCpu, badVectorContext, badVectorPlan));
    assert(badVectorCpu.cpsr == 0x10U);
    assert(badVectorCpu.registers[13] == 0x1313U);
    assert(badVectorCpu.registers[14] == 0x1414U);
    assert(badVectorCpu.registers[15] == 0x1515U);
    assert(badVectorContext.userSystem.sp == 0U);
    assert(badVectorContext.userSystem.lr == 0U);
}
