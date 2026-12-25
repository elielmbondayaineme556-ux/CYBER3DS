#include "arm_interrupt_step.h"
#include "arm_exception_return.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 48U;
    ArmExceptionContext context{};
    assert(memory.write32(48U, 0xE0810002U));
    cpu.registers[1] = 4U;
    cpu.registers[2] = 5U;
    auto a = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {true,false}, 0U, 52U);
    assert(a.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(cpu.registers[15] == 24U && cpu.registers[14] == 52U);
    auto b = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(b.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 28U);
    assert(returnFromArmException(cpu, context, 48U));
    auto c = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(c.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[0] == 9U && cpu.registers[15] == 52U);
    assert(memory.write32(52U, 0xEF000001U));
    auto d = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(d.status == ArmInterruptStepStatus::kSoftwareInterruptTaken);
    assert((cpu.cpsr & 0x1FU) == 0x13U && cpu.registers[15] == 8U);
    assert(cpu.registers[14] == 56U);
    assert(returnFromArmException(cpu, context, 56U));
    cpu.cpsr &= ~(1U << 30U);
    assert(memory.write32(56U, 0x0F000000U));
    auto e = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(e.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 60U);
    cpu.cpsr |= 0x20U;
    assert(memory.write16(60U, 0xDF01U));
    auto f = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(f.status == ArmInterruptStepStatus::kSoftwareInterruptTaken);
    assert(cpu.registers[14] == 62U && cpu.registers[15] == 8U);
    assert((cpu.cpsr & 0x20U) == 0U);
    assert(returnFromArmException(cpu, context, 62U));
    assert((cpu.cpsr & 0x20U) != 0U && cpu.registers[15] == 62U);
    // A pending IRQ is masked in the handler; FIQ still has priority.
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 64U;
    auto g = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {true,true}, 0U, 68U);
    assert(g.status == ArmInterruptStepStatus::kInterruptTaken);
    assert((cpu.cpsr & 0x1FU) == 0x11U && cpu.registers[15] == 28U);
    assert(cpu.registers[14] == 68U);
    assert(returnFromArmException(cpu, context, 64U));
    assert((cpu.cpsr & 0x1FU) == 0x1FU && cpu.registers[15] == 64U);
    // Masked IRQ must not preempt an ordinary instruction.
    cpu.cpsr |= 0x80U;
    assert(memory.write32(64U, 0xE0810002U));
    auto h = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {true,false}, 0U, 68U);
    assert(h.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 68U);
    // Execute a real SUBS PC, LR, #4 after IRQ entry.
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 80U;
    auto irq = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {true,false}, 0U, 84U);
    assert(irq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(memory.write32(24U, 0xE25EF004U));
    auto ret = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(ret.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 80U && (cpu.cpsr & 0x1FU) == 0x1FU);
    // MOVS PC, LR returns to Thumb when SPSR.T was set.
    cpu.cpsr |= 0x20U;
    cpu.cpsr |= 0x20U;
    cpu.registers[15] = 80U;
    assert(memory.write16(80U, 0xDF00U));
    auto tswi = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(tswi.status == ArmInterruptStepStatus::kSoftwareInterruptTaken);
    assert(memory.write32(8U, 0xE1B0F00EU));
    auto tret = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(tret.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 82U && (cpu.cpsr & 0x20U));
    // A condition-failed exception return must not restore SPSR.
    cpu.cpsr = 0x13U; // SVC, Z clear
    cpu.registers[15] = 8U;
    cpu.registers[14] = 100U;
    assert(memory.write32(8U, 0x01B0F00EU)); // MOVEQS PC, LR
    auto failed = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(failed.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 12U && (cpu.cpsr & 0x1FU) == 0x13U);
    // An invalid saved mode must leave the CPU unchanged.
    context.banks.banks[2].spsr = 0U;
    auto before = cpu;
    assert(!returnFromArmException(cpu, context, 100U));
    assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
    // FIQ must preserve the non-FIQ high registers and user stack/link.
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 96U;
    cpu.registers[13] = 0x1234U;
    cpu.registers[14] = 0x5678U;
    for (unsigned n = 8; n <= 12; ++n) cpu.registers[n] = 100U + n;
    auto fiq = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                    {false,true}, 0U, 100U);
    assert(fiq.status == ArmInterruptStepStatus::kInterruptTaken);
    for (unsigned n = 8; n <= 12; ++n) cpu.registers[n] = 200U + n;
    assert(returnFromArmException(cpu, context, 96U));
    assert(cpu.registers[13] == 0x1234U && cpu.registers[14] == 0x5678U);
    for (unsigned n = 8; n <= 12; ++n) assert(cpu.registers[n] == 100U + n);
    assert(context.fiqR8R12[0] == 208U);
    // A nested IRQ in the same mode must save the new return address.
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 64U;
    auto first = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                      {true,false}, 0U, 68U);
    assert(first.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(memory.write32(24U, 0xE1A00000U)); // MOV R0, R0 in IRQ handler
    auto masked = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                       {true,false}, 0U, 72U);
    assert(masked.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[14] == 68U);
    assert(returnFromArmException(cpu, context, 64U));
    assert((cpu.cpsr & 0x1FU) == 0x1FU && cpu.registers[15] == 64U);
    // FIQ can preempt IRQ; returning must restore the IRQ bank.
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 64U;
    cpu.registers[13] = 0x1110U;
    cpu.registers[14] = 0x2220U;
    auto irqNested = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                          {true,false}, 0U, 68U);
    assert(irqNested.status == ArmInterruptStepStatus::kInterruptTaken);
    cpu.registers[13] = 0x3330U;
    auto fiqNested = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                          {true,true}, 0U, 28U);
    assert(fiqNested.status == ArmInterruptStepStatus::kInterruptTaken);
    assert((cpu.cpsr & 0x1FU) == 0x11U);
    assert(returnFromArmException(cpu, context, 24U));
    assert((cpu.cpsr & 0x1FU) == 0x12U && cpu.registers[13] == 0x3330U);
    assert(returnFromArmException(cpu, context, 64U));
    assert((cpu.cpsr & 0x1FU) == 0x1FU && cpu.registers[13] == 0x1110U);
    assert(cpu.registers[14] == 0x2220U);
    // A masked FIQ must not prevent an unmasked IRQ from being accepted.
    cpu.cpsr = 0x5FU; // system mode, FIQ masked, IRQ enabled
    cpu.registers[15] = 128U;
    auto fallback = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                         {true,true}, 0U, 132U);
    assert(fallback.status == ArmInterruptStepStatus::kInterruptTaken);
    assert((cpu.cpsr & 0x1FU) == 0x12U && cpu.registers[15] == 24U);
    assert(returnFromArmException(cpu, context, 128U));
    assert((cpu.cpsr & 0xFFU) == 0x5FU);
    // Both masked lines must leave an ordinary instruction executable.
    cpu.cpsr = 0xDFU;
    cpu.registers[15] = 128U;
    assert(memory.write32(128U, 0xE1A00000U)); // MOV R0, R0
    auto bothMasked = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
                                            {true,true}, 0U, 132U);
    assert(bothMasked.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 132U && (cpu.cpsr & 0xFFU) == 0xDFU);
    // Invalid current mode must not enter an interrupt or modify registers.
    cpu.cpsr = 0U;
    cpu.registers[15] = 128U;
    const auto invalidBefore = cpu;
    auto invalidPlan = planArmException(ArmExceptionKind::kIrq, 0U, cpu.cpsr, 132U);
    assert(!enterArmException(cpu, context, invalidPlan));
    assert(cpu.cpsr == invalidBefore.cpsr && cpu.registers == invalidBefore.registers);
    // IRQ is sampled before a pending SWI; the SWI remains at the return PC.
    {
        ArmCpuState state{};
        ArmExceptionContext exceptions{};
        state.cpsr = 0x1FU;
        state.registers[15] = 96U;
        assert(memory.write32(96U, 0xEF000001U));
        auto pending = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                              exceptions, {true,false}, 0U, 100U);
        assert(pending.status == ArmInterruptStepStatus::kInterruptTaken);
        assert(state.registers[15] == 24U && state.registers[14] == 100U);
        assert(returnFromArmException(state, exceptions, 96U));
        auto swi = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                          exceptions, {}, 0U, 0U);
        assert(swi.status == ArmInterruptStepStatus::kSoftwareInterruptTaken);
        assert(state.registers[15] == 8U && state.registers[14] == 100U);
        assert(returnFromArmException(state, exceptions, 100U));
        assert(state.registers[15] == 100U && (state.cpsr & 0x1FU) == 0x1FU);
    }
    // A masked IRQ does not prevent a synchronous SWI.
    {
        ArmCpuState state{};
        ArmExceptionContext exceptions{};
        state.cpsr = 0x9FU;
        state.registers[15] = 96U;
        assert(memory.write32(96U, 0xEF000001U));
        auto swi = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                          exceptions, {true,false}, 0U, 100U);
        assert(swi.status == ArmInterruptStepStatus::kSoftwareInterruptTaken);
        assert(state.registers[15] == 8U);
        assert(returnFromArmException(state, exceptions, 100U));
        assert((state.cpsr & 0xFFU) == 0x9FU);
    }

    // Explicit undefined instructions enter UND, preserving the return state.
    {
        ArmCpuState state{};
        ArmExceptionContext exceptions{};
        state.cpsr = 0x1FU;
        state.registers[15] = 96U;
        assert(memory.write32(96U, 0xE7F000F0U));
        auto udf = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                         exceptions, {}, 0U, 0U);
        assert(udf.status == ArmInterruptStepStatus::kUndefinedInstructionTaken);
        assert((state.cpsr & 0x1FU) == 0x1BU);
        assert(state.registers[15] == 4U && state.registers[14] == 100U);
        assert(returnFromArmException(state, exceptions, 100U));
        assert(state.cpsr == 0x1FU);
        state.cpsr = 0x3FU;
        state.registers[15] = 96U;
        assert(memory.write16(96U, 0xDE00U));
        auto thumb = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                           exceptions, {}, 0U, 0U);
        assert(thumb.status == ArmInterruptStepStatus::kUndefinedInstructionTaken);
        assert(state.registers[14] == 98U && !(state.cpsr & 0x20U));
        assert(returnFromArmException(state, exceptions, 98U));
        assert(state.cpsr == 0x3FU && state.registers[15] == 98U);
        state.cpsr = 0x1FU; // EQ fails when Z is clear.
        state.registers[15] = 96U;
        assert(memory.write32(96U, 0x07F000F0U));
        auto skipped = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                             exceptions, {}, 0U, 0U);
        assert(skipped.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[15] == 100U && state.cpsr == 0x1FU);
    }

    // Instruction fetch outside the bounded bus enters prefetch abort.
    for (bool thumb : {false, true}) {
        ArmCpuState fault{};
        fault.cpsr = 0x1FU | (thumb ? 0x20U : 0U);
        fault.registers[15] = 256U;
        fault.registers[13] = 0x1234U;
        ArmExceptionContext banks{};
        const auto saved = fault.cpsr;
        auto abort = stepArmWithInterrupts(CpuTarget::kArm11, fault, memory,
                                            banks, {}, 0U, 0U);
        assert(abort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
        assert((fault.cpsr & 0x1FU) == 0x17U);
        assert((fault.cpsr & 0x20U) == 0U);
        assert(fault.registers[15] == 12U && fault.registers[14] == 260U);
        assert(returnFromArmException(fault, banks, 256U));
        assert(fault.cpsr == saved && fault.registers[13] == 0x1234U);
    }
    // A Prefetch Abort return address must not wrap at the uint32 boundary.
    {
        ArmCpuState overflow{};
        ArmExceptionContext overflowContext{};
        overflow.cpsr = 0x1FU;
        overflow.registers[15] = 0xFFFFFFFCU;
        const auto before = overflow;
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, overflow,
                memory, overflowContext, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(overflow.cpsr == before.cpsr);
        assert(overflow.registers == before.registers);
        assert(overflowContext.userSystem.sp == 0U);
        assert(overflowContext.userSystem.lr == 0U);
    }

    // An unaligned PC remains a stopped step, not a memory abort.
    {
        ArmCpuState fault{};
        fault.cpsr = 0x1FU;
        fault.registers[15] = 1U;
        ArmExceptionContext banks{};
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, fault, memory,
                                              banks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(fault.registers[15] == 1U && fault.cpsr == 0x1FU);
    }

    // A faulting A32 load enters data abort without completing the load.
    {
        ArmCpuState fault{};
        fault.cpsr = 0x1FU;
        fault.registers[15] = 100U;
        fault.registers[1] = 300U;
        fault.registers[0] = 42U;
        ArmExceptionContext banks{};
        assert(memory.write32(100U, 0xE5910000U)); // LDR R0, [R1]
        auto abort = stepArmWithInterrupts(CpuTarget::kArm11, fault, memory,
                                            banks, {}, 0U, 0U);
        assert(abort.status == ArmInterruptStepStatus::kDataAbortTaken);
        assert((fault.cpsr & 0x1FU) == 0x17U);
        assert(fault.registers[15] == 16U && fault.registers[14] == 108U);
        assert(fault.registers[0] == 42U);
        assert(returnFromArmException(fault, banks, 100U));
        assert(fault.cpsr == 0x1FU && fault.registers[15] == 100U);
    }

    // A failed store must not write memory or commit base writeback.
    for (bool byte : {false, true}) {
        ArmCpuState fault{};
        fault.cpsr = 0x1FU;
        fault.registers[15] = 104U;
        fault.registers[1] = 300U;
        fault.registers[0] = 0x12345678U;
        ArmExceptionContext banks{};
        // STR{B} R0, [R1, #4]!
        assert(memory.write32(104U, byte ? 0xE5E10004U : 0xE5A10004U));
        auto abort = stepArmWithInterrupts(CpuTarget::kArm11, fault, memory,
                                            banks, {}, 0U, 0U);
        assert(abort.status == ArmInterruptStepStatus::kDataAbortTaken);
        assert(fault.registers[15] == 16U && fault.registers[14] == 112U);
        assert(fault.registers[1] == 300U && fault.registers[0] == 0x12345678U);
        assert(returnFromArmException(fault, banks, 104U));
        assert(fault.cpsr == 0x1FU && fault.registers[15] == 104U);
    }

    // A decoded exception return with an invalid SPSR must stop atomically.
    {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x13U; // SVC
        state.registers[15] = 96U;
        state.registers[14] = 120U;
        auto* svc = exceptionBank(banks.banks, 0x13U);
        assert(svc);
        svc->spsr = 0U; // invalid mode
        assert(memory.write32(96U, 0xE1B0F00EU)); // MOVS PC, LR
        const auto before = state;
        auto result = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                             banks, {}, 0U, 0U);
        assert(result.status == ArmInterruptStepStatus::kStopped);
        assert(state.cpsr == before.cpsr && state.registers == before.registers);
        assert(svc->spsr == 0U);
    }

    // SUBS PC, LR, #4 must also stop on an invalid SPSR.
    {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x17U; // abort mode
        state.registers[15] = 96U;
        state.registers[14] = 120U;
        auto* abortBank = exceptionBank(banks.banks, 0x17U);
        assert(abortBank);
        abortBank->spsr = 0U;
        assert(memory.write32(96U, 0xE25EF004U));
        const auto before = state;
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                              banks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(state.cpsr == before.cpsr && state.registers == before.registers);
        // A failed condition must skip the instruction even with invalid SPSR.
        assert(memory.write32(96U, 0x025EF004U)); // EQ, Z clear
        auto skipped = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                              banks, {}, 0U, 0U);
        assert(skipped.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[15] == 100U && state.cpsr == before.cpsr);
    }

    // A synchronous exception in an invalid mode must stop without mutation.
    for (bool thumb : {false, true}) {
        for (bool udf : {false, true}) {
            ArmCpuState state{};
            ArmExceptionContext banks{};
            state.cpsr = thumb ? 0x20U : 0U; // invalid mode
            state.registers[15] = 96U;
            if (thumb) assert(memory.write16(96U, udf ? 0xDE00U : 0xDF00U));
            else assert(memory.write32(96U, udf ? 0xE7F000F0U : 0xEF000000U));
            const auto before = state;
            auto result = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                                 banks, {}, 0U, 0U);
            assert(result.status == ArmInterruptStepStatus::kStopped);
            assert(state.cpsr == before.cpsr && state.registers == before.registers);
        }
    }
    // A failed condition must suppress a faulting memory access.
    for (bool store : {false, true}) {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x1FU; // EQ fails when Z is clear
        state.registers[15] = 96U;
        state.registers[1] = 300U; // outside the bus
        state.registers[0] = 42U;
        assert(memory.write32(96U, store ? 0x05810000U : 0x05910000U));
        auto skipped = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                              banks, {}, 0U, 0U);
        assert(skipped.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[15] == 100U && state.cpsr == 0x1FU);
        assert(state.registers[0] == 42U && state.registers[1] == 300U);
    }

    // An accepted IRQ precedes an invalid instruction fetch; after return,
    // the same fetch must take a prefetch abort.
    for (bool thumb : {false, true}) {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x1FU | (thumb ? 0x20U : 0U);
        state.registers[15] = 256U;
        const auto saved = state.cpsr;
        auto irq = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                         banks, {true,false}, 0U, 260U);
        assert(irq.status == ArmInterruptStepStatus::kInterruptTaken);
        assert(state.registers[15] == 24U);
        assert(returnFromArmException(state, banks, 256U));
        assert(state.cpsr == saved);
        auto abort = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                           banks, {}, 0U, 0U);
        assert(abort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
        assert(state.registers[15] == 12U && state.registers[14] == 260U);
        assert(returnFromArmException(state, banks, 256U));
        assert(state.cpsr == saved);
    }


    // Nonzero vector bases must be applied to each exception vector.
    for (auto kind : {ArmExceptionKind::kUndefined, ArmExceptionKind::kSoftwareInterrupt,
                      ArmExceptionKind::kPrefetchAbort, ArmExceptionKind::kDataAbort,
                      ArmExceptionKind::kIrq, ArmExceptionKind::kFiq}) {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x1FU;
        state.registers[13] = 0x1234U;
        state.registers[14] = 0x5678U;
        auto low = planArmException(kind, 0U, state.cpsr, 100U);
        auto high = planArmException(kind, 0xFFFF0000U, state.cpsr, 100U);
        assert(high.vector == low.vector + 0xFFFF0000U);
        assert(enterArmException(state, banks, high));
        assert(state.registers[15] == high.vector && state.registers[14] == 100U);
        assert(returnFromArmException(state, banks, 100U));
        assert(state.cpsr == 0x1FU && state.registers[15] == 100U);
        assert(state.registers[13] == 0x1234U && state.registers[14] == 0x5678U);
    }

    // Data abort handler returns using SUBS PC, LR, #8 and retries the load.
    {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x1FU;
        state.registers[15] = 100U;
        state.registers[1] = 300U;
        assert(memory.write32(100U, 0xE5910000U)); // LDR R0, [R1]
        assert(memory.write32(16U, 0xE25EF008U)); // SUBS PC, LR, #8
        auto fault = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                            banks, {}, 0U, 0U);
        assert(fault.status == ArmInterruptStepStatus::kDataAbortTaken);
        auto ret = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                          banks, {}, 0U, 0U);
        assert(ret.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[15] == 100U && state.cpsr == 0x1FU);
        state.registers[1] = 200U;
        assert(memory.write32(200U, 123U));
        auto retry = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                             banks, {}, 0U, 0U);
        assert(retry.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[0] == 123U && state.registers[15] == 104U);
    }

    // Thumb LDR bus fault enters abort mode; retry resumes in Thumb.
    {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x3FU;
        state.registers[15] = 100U;
        state.registers[1] = 300U;
        assert(memory.write16(100U, 0x6808U)); // LDR R0, [R1]
        assert(memory.write32(16U, 0xE25EF008U)); // SUBS PC, LR, #8
        auto fault = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                           banks, {}, 0U, 0U);
        assert(fault.status == ArmInterruptStepStatus::kDataAbortTaken);
        assert(state.registers[15] == 16U && state.registers[14] == 108U);
        auto ret = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                         banks, {}, 0U, 0U);
        assert(ret.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[15] == 100U && state.cpsr == 0x3FU);
        state.registers[1] = 200U;
        assert(memory.write32(200U, 123U));
        auto retry = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                           banks, {}, 0U, 0U);
        assert(retry.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.registers[0] == 123U && state.registers[15] == 102U);
    }

    // Thumb stores that fail on the bus must enter the data-abort vector.
    for (std::uint16_t op : {std::uint16_t(0x6008U), std::uint16_t(0x7008U),
                             std::uint16_t(0x8008U), std::uint16_t(0x9000U)}) {
        ArmCpuState state{};
        ArmExceptionContext banks{};
        state.cpsr = 0x3FU;
        state.registers[15] = 100U;
        state.registers[1] = 300U;
        state.registers[13] = 300U;
        assert(memory.write16(100U, op));
        auto fault = stepArmWithInterrupts(CpuTarget::kArm11, state, memory,
                                           banks, {}, 0U, 0U);
        assert(fault.status == ArmInterruptStepStatus::kDataAbortTaken);
        assert(state.registers[15] == 16U && state.registers[14] == 108U);
        assert(returnFromArmException(state, banks, 100U));
        assert(state.cpsr == 0x3FU);
    }
    // IRQ taken at a Thumb instruction boundary uses the same +4 LR
    // adjustment as A32; the exception return resumes the next Thumb opcode.
    {
        ArmCpuState thumbIrq{};
        ArmExceptionContext thumbIrqContext{};
        thumbIrq.cpsr = 0x3FU; // System mode, Thumb state, FIQ masked.
        thumbIrq.registers[15] = 160U;
        assert(memory.write16(160U, 0x2001U)); // MOVS R0, #1.
        assert(memory.write32(24U, 0xE25EF004U)); // SUBS PC, LR, #4.
        const auto taken = stepArmWithInterrupts(
                CpuTarget::kArm11, thumbIrq, memory, thumbIrqContext,
                {true, false}, 0U, 164U);
        assert(taken.status == ArmInterruptStepStatus::kInterruptTaken);
        assert(thumbIrq.registers[14] == 164U);
        assert(thumbIrq.registers[15] == 24U);
        const auto returned = stepArmWithInterrupts(
                CpuTarget::kArm11, thumbIrq, memory, thumbIrqContext,
                {}, 0U, 0U);
        assert(returned.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(thumbIrq.cpsr == 0x3FU && thumbIrq.registers[15] == 160U);
        const auto resumed = stepArmWithInterrupts(
                CpuTarget::kArm11, thumbIrq, memory, thumbIrqContext,
                {}, 0U, 0U);
        assert(resumed.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(thumbIrq.registers[0] == 1U && thumbIrq.registers[15] == 162U);
    }

    // A32 and Thumb Data Abort return addresses must not wrap at 32-bit top.
    // The mapped high bank makes instruction fetch succeed while data access faults.
    {
        std::array<std::uint8_t, 4> highCode{};
        ArmMemoryBus highMemory(nullptr, 0U);
        assert(highMemory.mapBank(highCode.data(), highCode.size(), 0xFFFFFFF8U, true));
        assert(highMemory.write32(0xFFFFFFF8U, 0xE5910000U)); // LDR R0, [R1]
        ArmCpuState high{};
        ArmExceptionContext highBanks{};
        high.cpsr = 0x1FU;
        high.registers[15] = 0xFFFFFFF8U;
        high.registers[1] = 300U;
        high.registers[0] = 0x12345678U;
        const auto before = high;
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, high, highMemory,
                                              highBanks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(high.cpsr == before.cpsr && high.registers == before.registers);
    }
    {
        std::array<std::uint8_t, 2> highCode{};
        ArmMemoryBus highMemory(nullptr, 0U);
        assert(highMemory.mapBank(highCode.data(), highCode.size(), 0xFFFFFFFEU, true));
        assert(highMemory.write16(0xFFFFFFFEU, 0x6808U)); // LDR R0, [R1]
        ArmCpuState high{};
        ArmExceptionContext highBanks{};
        high.cpsr = 0x3FU;
        high.registers[15] = 0xFFFFFFFEU;
        high.registers[1] = 300U;
        high.registers[0] = 0x12345678U;
        const auto before = high;
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, high, highMemory,
                                              highBanks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(high.cpsr == before.cpsr && high.registers == before.registers);
    }
    // SVC at the address-space limit must not wrap the exception return address.
    for (bool thumb : {false, true}) {
        std::array<std::uint8_t, 4> code{};
        ArmMemoryBus highMemory(nullptr, 0U);
        const std::uint32_t pc = thumb ? 0xFFFFFFFEU : 0xFFFFFFFCU;
        assert(highMemory.mapBank(code.data(), thumb ? 2U : 4U, pc, true));
        if (thumb) assert(highMemory.write16(pc, 0xDF01U));
        else assert(highMemory.write32(pc, 0xEF000001U));
        ArmCpuState cpu{};
        ArmExceptionContext banks{};
        cpu.cpsr = thumb ? 0x3FU : 0x1FU;
        cpu.registers[15] = pc;
        const auto before = cpu;
        auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, cpu, highMemory,
                                              banks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
    }

    // An unmapped fetch at the address-space limit cannot form a valid
    // Prefetch Abort LR. Stop without changing the CPU or exception banks.
    for (bool thumb : {false, true}) {
        ArmMemoryBus unmapped(nullptr, 0U);
        ArmCpuState cpu{};
        ArmExceptionContext banks{};
        cpu.cpsr = thumb ? 0x3FU : 0x1FU;
        cpu.registers[15] = thumb ? 0xFFFFFFFEU : 0xFFFFFFFCU;
        const auto before = cpu;
        const auto saved = banks;
        const auto stopped = stepArmWithInterrupts(CpuTarget::kArm11, cpu,
                unmapped, banks, {}, 0U, 0U);
        assert(stopped.status == ArmInterruptStepStatus::kStopped);
        assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
        assert(banks.userSystem.sp == saved.userSystem.sp);
        assert(banks.userSystem.lr == saved.userSystem.lr);
        for (unsigned n = 0; n < banks.banks.banks.size(); ++n) {
            assert(banks.banks.banks[n].sp == saved.banks.banks[n].sp);
            assert(banks.banks.banks[n].lr == saved.banks.banks[n].lr);
            assert(banks.banks.banks[n].spsr == saved.banks.banks[n].spsr);
        }
    }

}
