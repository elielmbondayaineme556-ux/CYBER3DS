#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
// A fault, exception return and retry across bounded runner calls.
int main() {
    std::uint8_t a[256]{}, b[256]{};
    ArmMemoryBus m11(a, sizeof a), m9(b, sizeof b);
    assert(m11.write32(64, 0xE5910000U)); // LDR r0,[r1]
    assert(m11.write32(16, 0xE25EF008U)); // SUBS pc,lr,#8
    assert(m9.write32(0, 0xE3A00007U)); // MOV r0,#7
    assert(m9.write32(4, 0xE3A00008U)); // MOV r0,#8
    DualCpuState state{};
    state.arm11.cpsr = state.arm9.cpsr = 0x1FU;
    state.arm11.registers[15] = 64;
    state.arm11.registers[1] = 300;
    DualCpuRunner runner(1);
    auto warmup = runner.run(state, 1, [](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) { assert(slice.cpu == CpuId::Arm9); return true; });
    assert(!warmup.stopped);
    unsigned n = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        const bool nine = slice.cpu == CpuId::Arm9;
        auto r = stepDualCpu(slice.cpu, state, nine ? m9 : m11, {});
        if (n == 0) assert(r.status == ArmInterruptStepStatus::kDataAbortTaken);
        else assert(r.status == ArmInterruptStepStatus::kInstructionExecuted);
        ++n;
        return r.status != ArmInterruptStepStatus::kStopped;
    };
    auto first = runner.run(state, 2, execute);
    assert(!first.stopped && first.slicesCompleted == 2);
    assert(state.arm11.registers[15] == 16 && state.arm9.registers[0] == 7);
    assert(state.arm9.registers[15] == 4 && state.arm9.cpsr == 0x1FU);
    assert(state.arm11.registers[1] == 300);
    auto second = runner.run(state, 2, execute);
    assert(!second.stopped && second.slicesCompleted == 2);
    assert(state.arm11.registers[15] == 64 && state.arm11.cpsr == 0x1FU);
    assert(state.arm9.registers[0] == 8 && state.arm9.registers[15] == 8);
    assert(state.arm9.cpsr == 0x1FU && state.arm11.registers[1] == 300);
    state.arm11.registers[1] = 128;
    assert(m11.write32(128, 123));
    auto third = runner.run(state, 1, execute);
    assert(!third.stopped && third.slicesCompleted == 1);
    assert(state.arm11.registers[0] == 123 && state.arm11.registers[15] == 68);
    assert(state.arm9.registers[0] == 8 && state.arm9.registers[15] == 8);
    // Retrying ARM11 must not alter ARM9 state or its separate memory.
    assert(n == 5 && state.arm9.cpsr == 0x1FU);
    assert(state.arm11.cpsr == 0x1FU && state.arm11.registers[1] == 128);
    std::uint32_t value = 0;
    assert(m9.read32(128, value) && value == 0);
    assert(m11.read32(128, value) && value == 123);
    assert(m9.read32(0, value) && value == 0xE3A00007U);
    // An ARM11 IRQ must not change ARM9 or execute an instruction.
    DualCpuState irqState{};
    irqState.arm9.cpsr = irqState.arm11.cpsr = 0x1FU;
    irqState.arm11.registers[15] = 64;
    DualCpuBoundary irq{};
    irq.lines.irq = true;
    irq.returnAddress = 68;
    auto delivered = stepDualCpu(CpuId::Arm11, irqState, m11, irq);
    assert(delivered.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(irqState.arm11.registers[15] == 0x18U);
    assert(irqState.arm11.registers[14] == 68U);
    assert((irqState.arm11.cpsr & 0x9FU) == 0x92U);
    assert(irqState.arm9.cpsr == 0x1FU && irqState.arm9.registers[15] == 0);
    auto nine = stepDualCpu(CpuId::Arm9, irqState, m9, {});
    assert(nine.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(irqState.arm9.registers[0] == 7 && irqState.arm9.registers[15] == 4);
    assert(irqState.arm11.registers[15] == 0x18U && irqState.arm11.registers[14] == 68U);
    // IRQ is masked on entry: the next boundary must execute, not redeliver.
    // SUBS pc,lr,#4 returns to the interrupted instruction at 64.
    assert(m11.write32(0x18, 0xE25EF004U));
    assert(m11.write32(64, 0xE3A0002AU)); // MOV r0,#42
    auto masked = stepDualCpu(CpuId::Arm11, irqState, m11, irq);
    assert(masked.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(irqState.arm11.registers[15] == 64 && irqState.arm11.cpsr == 0x1FU);
    auto resumed = stepDualCpu(CpuId::Arm11, irqState, m11, {});
    assert(resumed.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(irqState.arm11.registers[0] == 42 && irqState.arm11.registers[15] == 68);
    assert(irqState.arm9.registers[0] == 7 && irqState.arm9.registers[15] == 4);
    assert(irqState.arm9.cpsr == 0x1FU);
    // FIQ banks r8-r12 and restores the interrupted register set on return.
    DualCpuState fiqState{};
    fiqState.arm9.cpsr = fiqState.arm11.cpsr = 0x1FU;
    fiqState.arm11.registers[15] = 64;
    fiqState.arm11.registers[8] = 0x1234U;
    DualCpuBoundary fiq{};
    fiq.lines.fiq = true;
    fiq.returnAddress = 68;
    assert(m11.write32(0x1C, 0xE25EF004U)); // SUBS pc,lr,#4
    auto entered = stepDualCpu(CpuId::Arm11, fiqState, m11, fiq);
    assert(entered.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(fiqState.arm11.registers[15] == 0x1CU);
    assert((fiqState.arm11.cpsr & 0xDFU) == 0xD1U);
    // Modify the FIQ bank while the handler is active.
    for (unsigned i = 8; i <= 12; ++i) fiqState.arm11.registers[i] = 0xF000U + i;
    auto returned = stepDualCpu(CpuId::Arm11, fiqState, m11, {});
    assert(returned.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(fiqState.arm11.registers[15] == 64 && fiqState.arm11.cpsr == 0x1FU);
    assert(fiqState.arm11.registers[8] == 0x1234U);
    for (unsigned i = 9; i <= 12; ++i) assert(fiqState.arm11.registers[i] == 0);
    // A second FIQ must recover the handler's bank, not the shared bank.
    auto again = stepDualCpu(CpuId::Arm11, fiqState, m11, fiq);
    assert(again.status == ArmInterruptStepStatus::kInterruptTaken);
    for (unsigned i = 8; i <= 12; ++i) assert(fiqState.arm11.registers[i] == 0xF000U + i);
    auto returnedAgain = stepDualCpu(CpuId::Arm11, fiqState, m11, {});
    assert(returnedAgain.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(fiqState.arm11.registers[8] == 0x1234U && fiqState.arm11.registers[15] == 64);
    assert(fiqState.arm9.cpsr == 0x1FU && fiqState.arm9.registers[15] == 0);
    // FIQ can interrupt an IRQ handler; each return restores its own mode.
    DualCpuState nested{};
    nested.arm9.cpsr = nested.arm11.cpsr = 0x1FU;
    nested.arm11.registers[15] = 64;
    nested.arm11.registers[13] = 200;
    assert(m11.write32(0x18, 0xE25EF004U));
    assert(m11.write32(0x1C, 0xE25EF004U));
    auto irqEntry = stepDualCpu(CpuId::Arm11, nested, m11, irq);
    assert(irqEntry.status == ArmInterruptStepStatus::kInterruptTaken);
    const auto irqCpsr = nested.arm11.cpsr;
    const auto irqLr = nested.arm11.registers[14];
    DualCpuBoundary nestedFiq{};
    nestedFiq.lines.fiq = true;
    nestedFiq.returnAddress = 28;
    auto fiqEntry = stepDualCpu(CpuId::Arm11, nested, m11, nestedFiq);
    assert(fiqEntry.status == ArmInterruptStepStatus::kInterruptTaken);
    auto fiqReturn = stepDualCpu(CpuId::Arm11, nested, m11, {});
    assert(fiqReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nested.arm11.cpsr == irqCpsr && nested.arm11.registers[15] == 24);
    assert(nested.arm11.registers[14] == irqLr);
    auto irqReturn = stepDualCpu(CpuId::Arm11, nested, m11, {});
    assert(irqReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nested.arm11.cpsr == 0x1FU && nested.arm11.registers[15] == 64);
    assert(nested.arm11.registers[13] == 200);
    assert(nested.arm9.cpsr == 0x1FU && nested.arm9.registers[15] == 0);
    // Both pending: FIQ has priority when both are enabled.
    DualCpuState priority{};
    priority.arm11.cpsr = priority.arm9.cpsr = 0x1FU;
    priority.arm11.registers[15] = 64;
    DualCpuBoundary both{};
    both.lines.irq = both.lines.fiq = true;
    both.returnAddress = 68;
    auto high = stepDualCpu(CpuId::Arm11, priority, m11, both);
    assert(high.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(priority.arm11.registers[15] == 0x1CU);
    // Masked FIQ must not prevent an enabled IRQ from being accepted.
    DualCpuState maskedFiq{};
    maskedFiq.arm11.cpsr = 0x5FU;
    maskedFiq.arm9.cpsr = 0x1FU;
    auto low = stepDualCpu(CpuId::Arm11, maskedFiq, m11, both);
    assert(low.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(maskedFiq.arm11.registers[15] == 0x18U);
    assert(maskedFiq.arm9.cpsr == 0x1FU);
    // With both lines masked, execute the instruction instead.
    DualCpuState maskedBoth{};
    maskedBoth.arm11.cpsr = 0xDFU;
    maskedBoth.arm11.registers[15] = 64;
    auto normal = stepDualCpu(CpuId::Arm11, maskedBoth, m11, both);
    assert(normal.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(maskedBoth.arm11.registers[15] == 68 && maskedBoth.arm11.registers[0] == 42);
    assert(maskedBoth.arm11.cpsr == 0xDFU);
    // A pending IRQ is accepted after the FIQ handler restores the mask.
    DualCpuState pending{};
    pending.arm9.cpsr = pending.arm11.cpsr = 0x1FU;
    pending.arm11.registers[15] = 64;
    auto firstFiq = stepDualCpu(CpuId::Arm11, pending, m11, both);
    assert(firstFiq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(pending.arm11.registers[15] == 0x1CU);
    auto leaveFiq = stepDualCpu(CpuId::Arm11, pending, m11, {});
    assert(leaveFiq.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(pending.arm11.cpsr == 0x1FU && pending.arm11.registers[15] == 64);
    auto pendingIrq = stepDualCpu(CpuId::Arm11, pending, m11, irq);
    assert(pendingIrq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(pending.arm11.registers[15] == 0x18U);
    auto leaveIrq = stepDualCpu(CpuId::Arm11, pending, m11, {});
    assert(leaveIrq.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(pending.arm11.cpsr == 0x1FU && pending.arm11.registers[15] == 64);
    assert(pending.arm9.cpsr == 0x1FU && pending.arm9.registers[15] == 0);
    // An unmasked interrupt in an invalid mode must stop, not run an opcode.
    DualCpuState invalid{};
    invalid.arm11.cpsr = 0x00U;
    invalid.arm11.registers[15] = 64;
    auto rejected = stepDualCpu(CpuId::Arm11, invalid, m11, irq);
    assert(rejected.status == ArmInterruptStepStatus::kStopped);
    assert(invalid.arm11.cpsr == 0 && invalid.arm11.registers[15] == 64);
    // An unreadable fetch with an invalid CPU mode must stop atomically.
    DualCpuState badFetch{};
    badFetch.arm11.cpsr = 0;
    badFetch.arm11.registers[15] = 512;
    auto fetchFailure = stepDualCpu(CpuId::Arm11, badFetch, m11, {});
    assert(fetchFailure.status == ArmInterruptStepStatus::kStopped);
    assert(badFetch.arm11.cpsr == 0 && badFetch.arm11.registers[15] == 512);
    assert(badFetch.arm9.registers[15] == 0);
    // A valid prefetch abort enters the abort vector and can return to retry.
    DualCpuState prefetch{};
    prefetch.arm11.cpsr = prefetch.arm9.cpsr = 0x1FU;
    prefetch.arm11.registers[15] = 512;
    auto abort = stepDualCpu(CpuId::Arm11, prefetch, m11, {});
    assert(abort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(prefetch.arm11.registers[15] == 0x0CU);
    assert(prefetch.arm11.registers[14] == 516);
    assert((prefetch.arm11.cpsr & 0x1FU) == 0x17U);
    assert(prefetch.arm9.cpsr == 0x1FU && prefetch.arm9.registers[15] == 0);
    assert(m11.write32(0x0C, 0xE25EF004U)); // SUBS pc,lr,#4
    auto retry = stepDualCpu(CpuId::Arm11, prefetch, m11, {});
    assert(retry.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(prefetch.arm11.registers[15] == 512 && prefetch.arm11.cpsr == 0x1FU);
    auto stillFaulted = stepDualCpu(CpuId::Arm11, prefetch, m11, {});
    assert(stillFaulted.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    // ARM9 prefetch abort must leave ARM11 untouched, including its registers.
    DualCpuState nineFetch{};
    nineFetch.arm9.cpsr = nineFetch.arm11.cpsr = 0x1FU;
    nineFetch.arm9.registers[15] = 512;
    nineFetch.arm11.registers[0] = 0xABCDU;
    nineFetch.arm11.registers[15] = 64;
    DualCpuBoundary highVectors{};
    highVectors.vectorBase = 0x40U;
    auto nineAbort = stepDualCpu(CpuId::Arm9, nineFetch, m9, highVectors);
    assert(nineAbort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(nineFetch.arm9.registers[15] == 0x4CU);
    assert(nineFetch.arm9.registers[14] == 516);
    assert((nineFetch.arm9.cpsr & 0x1FU) == 0x17U);
    assert(nineFetch.arm11.cpsr == 0x1FU && nineFetch.arm11.registers[0] == 0xABCDU);
    assert(nineFetch.arm11.registers[15] == 64);
    assert(m9.write32(0x4C, 0xE25EF004U)); // SUBS pc,lr,#4
    auto nineReturn = stepDualCpu(CpuId::Arm9, nineFetch, m9, {});
    assert(nineReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nineFetch.arm9.registers[15] == 512 && nineFetch.arm9.cpsr == 0x1FU);
    assert(nineFetch.arm11.registers[0] == 0xABCDU && nineFetch.arm11.registers[15] == 64);
    // A Thumb prefetch abort must save T and return to the halfword address.
    DualCpuState thumbFetch{};
    thumbFetch.arm9.cpsr = 0x1FU;
    thumbFetch.arm11.cpsr = 0x3FU;
    thumbFetch.arm11.registers[15] = 514;
    auto thumbAbort = stepDualCpu(CpuId::Arm11, thumbFetch, m11, {});
    assert(thumbAbort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(thumbFetch.arm11.registers[15] == 0x0CU);
    assert(thumbFetch.arm11.registers[14] == 518);
    assert((thumbFetch.arm11.cpsr & 0x3FU) == 0x17U);
    assert(m11.write32(0x0C, 0xE25EF004U)); // SUBS pc,lr,#4
    auto thumbReturn = stepDualCpu(CpuId::Arm11, thumbFetch, m11, {});
    assert(thumbReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(thumbFetch.arm11.registers[15] == 514 && thumbFetch.arm11.cpsr == 0x3FU);
    assert(thumbFetch.arm9.cpsr == 0x1FU && thumbFetch.arm9.registers[15] == 0);
    // Thumb prefetch abort on ARM9 restores T and preserves ARM11.
    DualCpuState nineThumb{};
    nineThumb.arm9.cpsr = 0x3FU;
    nineThumb.arm11.cpsr = 0x1FU;
    nineThumb.arm9.registers[15] = 514;
    nineThumb.arm11.registers[0] = 0x1234U;
    nineThumb.arm11.registers[15] = 64;
    auto nineThumbAbort = stepDualCpu(CpuId::Arm9, nineThumb, m9, highVectors);
    assert(nineThumbAbort.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(nineThumb.arm9.registers[15] == 0x4CU);
    assert(nineThumb.arm9.registers[14] == 518);
    assert((nineThumb.arm9.cpsr & 0x3FU) == 0x17U);
    auto nineThumbReturn = stepDualCpu(CpuId::Arm9, nineThumb, m9, {});
    assert(nineThumbReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nineThumb.arm9.registers[15] == 514 && nineThumb.arm9.cpsr == 0x3FU);
    assert(nineThumb.arm11.cpsr == 0x1FU && nineThumb.arm11.registers[0] == 0x1234U);
    assert(nineThumb.arm11.registers[15] == 64);
    // Thumb LDR data abort on ARM9: return to the faulting halfword.
    assert(m9.write16(66, 0x6808U)); // LDR r0,[r1,#0]
    DualCpuState nineThumbData{};
    nineThumbData.arm9.cpsr = 0x3FU;
    nineThumbData.arm9.registers[15] = 66;
    nineThumbData.arm9.registers[1] = 300;
    nineThumbData.arm11.cpsr = 0x1FU;
    nineThumbData.arm11.registers[0] = 0xABCDU;
    auto thumbDataAbort = stepDualCpu(CpuId::Arm9, nineThumbData, m9, {});
    assert(thumbDataAbort.status == ArmInterruptStepStatus::kDataAbortTaken);
    assert(nineThumbData.arm9.registers[15] == 0x10U);
    assert(nineThumbData.arm9.registers[14] == 74);
    assert((nineThumbData.arm9.cpsr & 0x3FU) == 0x17U);
    assert(m9.write32(0x10, 0xE25EF008U)); // SUBS pc,lr,#8
    auto thumbDataReturn = stepDualCpu(CpuId::Arm9, nineThumbData, m9, {});
    assert(thumbDataReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nineThumbData.arm9.registers[15] == 66 && nineThumbData.arm9.cpsr == 0x3FU);
    assert(nineThumbData.arm11.cpsr == 0x1FU && nineThumbData.arm11.registers[0] == 0xABCDU);
    // Repair the address and retry the Thumb load after the data abort.
    nineThumbData.arm9.registers[1] = 128;
    assert(m9.write32(128, 0x12345678U));
    auto thumbLoadRetry = stepDualCpu(CpuId::Arm9, nineThumbData, m9, {});
    assert(thumbLoadRetry.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nineThumbData.arm9.registers[0] == 0x12345678U);
    assert(nineThumbData.arm9.registers[15] == 68 && nineThumbData.arm9.cpsr == 0x3FU);
    assert(nineThumbData.arm11.cpsr == 0x1FU && nineThumbData.arm11.registers[0] == 0xABCDU);

    // ARM11 Thumb data abort: repair the address and retry the same load.
    assert(m11.write16(66, 0x6808U)); // LDR r0,[r1,#0]
    assert(m11.write32(0x10, 0xE25EF008U)); // SUBS pc,lr,#8
    DualCpuState elevenThumb{};
    elevenThumb.arm11.cpsr = 0x3FU;
    elevenThumb.arm11.registers[15] = 66;
    elevenThumb.arm11.registers[1] = 300;
    elevenThumb.arm9.cpsr = 0x1FU;
    elevenThumb.arm9.registers[0] = 0xBEEFU;
    auto elevenAbort = stepDualCpu(CpuId::Arm11, elevenThumb, m11, {});
    assert(elevenAbort.status == ArmInterruptStepStatus::kDataAbortTaken);
    assert(elevenThumb.arm11.registers[15] == 0x10U);
    assert(elevenThumb.arm11.registers[14] == 74);
    auto elevenReturn = stepDualCpu(CpuId::Arm11, elevenThumb, m11, {});
    assert(elevenReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(elevenThumb.arm11.registers[15] == 66 && elevenThumb.arm11.cpsr == 0x3FU);
    elevenThumb.arm11.registers[1] = 128;
    assert(m11.write32(128, 0x87654321U));
    auto elevenRetry = stepDualCpu(CpuId::Arm11, elevenThumb, m11, {});
    assert(elevenRetry.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(elevenThumb.arm11.registers[0] == 0x87654321U);
    assert(elevenThumb.arm11.registers[15] == 68 && elevenThumb.arm11.cpsr == 0x3FU);
    assert(elevenThumb.arm9.cpsr == 0x1FU && elevenThumb.arm9.registers[0] == 0xBEEFU);

    // ARM9 IRQ entry and return must preserve the ARM11 state.
    DualCpuState nineIrq{};
    nineIrq.arm9.cpsr = nineIrq.arm11.cpsr = 0x1FU;
    nineIrq.arm9.registers[15] = 64;
    nineIrq.arm11.registers[0] = 0xCAFEU;
    nineIrq.arm11.registers[15] = 80;
    assert(m9.write32(0x18, 0xE25EF004U)); // SUBS pc,lr,#4
    auto nineIrqEntry = stepDualCpu(CpuId::Arm9, nineIrq, m9, irq);
    assert(nineIrqEntry.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(nineIrq.arm9.registers[15] == 0x18U);
    assert(nineIrq.arm9.registers[14] == 68U);
    assert((nineIrq.arm9.cpsr & 0x9FU) == 0x92U);
    auto nineIrqReturn = stepDualCpu(CpuId::Arm9, nineIrq, m9, {});
    assert(nineIrqReturn.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(nineIrq.arm9.registers[15] == 64 && nineIrq.arm9.cpsr == 0x1FU);
    assert(nineIrq.arm11.registers[0] == 0xCAFEU);
    assert(nineIrq.arm11.registers[15] == 80 && nineIrq.arm11.cpsr == 0x1FU);


    // Thumb high-register ADD/MOV without PC operands, on both CPU targets.
    for (const auto id : {CpuId::Arm9, CpuId::Arm11}) {
        std::uint8_t bytes[128]{};
        ArmMemoryBus mem(bytes, sizeof bytes);
        assert(mem.write16(0, 0x4488U)); // ADD r8,r1
        assert(mem.write16(2, 0x4691U)); // MOV r9,r2
        DualCpuState thumb{};
        auto& cpu = thumb.cpu(id);
        cpu.cpsr = 0xA000003FU;
        cpu.registers[8] = 10U;
        cpu.registers[1] = 7U;
        cpu.registers[2] = 0x1234U;
        auto add = stepDualCpu(id, thumb, mem, {});
        assert(add.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(cpu.registers[8] == 17U && cpu.registers[15] == 2U);
        assert(cpu.cpsr == 0xA000003FU);
        auto mov = stepDualCpu(id, thumb, mem, {});
        assert(mov.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(cpu.registers[9] == 0x1234U && cpu.registers[15] == 4U);
        assert(cpu.cpsr == 0xA000003FU);
    }
}
