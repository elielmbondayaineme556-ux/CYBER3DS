#include "dual_cpu_execution.h"
#include "ipc_interrupt_lines.h"
#include "arm_memory_transfer.h"
#include <array>
#include <cassert>
#include <cstdint>
using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 128> arm9Bytes{};
    std::array<std::uint8_t, 128> arm11Bytes{};
    ArmMemoryBus arm9Memory(arm9Bytes.data(), arm9Bytes.size());
    ArmMemoryBus arm11Memory(arm11Bytes.data(), arm11Bytes.size());
    assert(arm9Memory.write32(0U, 0xE0810002U)); // ADD R0,R1,R2
    assert(arm11Memory.write32(0U, 0xE0810002U));
    CpuModule arm9Module;
    CpuModule arm11Module;
    assert(arm9Module.initialize({CpuTarget::kArm9}));
    assert(arm11Module.initialize({CpuTarget::kArm11}));

    DualCpuState state{};
    state.arm9.registers[15] = 0U;
    state.arm9.registers[1] = 10U;
    state.arm9.registers[2] = 2U;
    state.arm11.registers[15] = 0U;
    state.arm11.registers[1] = 20U;
    state.arm11.registers[2] = 3U;

    const std::array<ArmInterruptLines, 2> lines{};
    DualCpuInterruptInputs inputs{lines.data(), 2U, lines.data(), 2U, 0U, 0U};
    DualCpuExecution runner(1U);
    auto result = runner.run(state, arm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 2U);
    assert(!result.stopped && result.slicesCompleted == 2U);
    assert(result.arm9Cycles == 1U && result.arm11Cycles == 1U);
    assert(state.arm9.registers[0] == 12U);
    assert(state.arm11.registers[0] == 23U);

    // A module configured for the wrong CPU target must be rejected before
    // either CPU executes or the scheduler advances its round-robin state.
    CpuModule wrongArm9Module;
    assert(wrongArm9Module.initialize({CpuTarget::kArm11}));
    DualCpuState mismatchedState{};
    mismatchedState.arm9.cpsr = 0x1FU;
    mismatchedState.arm9.registers[15] = 0U;
    DualCpuExecution mismatchedRunner(1U);
    const auto mismatchedResult = mismatchedRunner.run(
            mismatchedState, wrongArm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 2U);
    assert(mismatchedResult.stopped);
    assert(mismatchedResult.slicesCompleted == 0U);
    assert(mismatchedResult.arm9Cycles == 0U && mismatchedResult.arm11Cycles == 0U);
    assert(mismatchedState.arm9.registers[15] == 0U);

    // An uninitialized ARM11 module is also rejected before ARM9 executes.
    CpuModule uninitializedArm11Module;
    DualCpuState uninitializedState{};
    uninitializedState.arm9.cpsr = 0x1FU;
    uninitializedState.arm9.registers[15] = 0U;
    DualCpuExecution uninitializedRunner(1U);
    const auto uninitializedResult = uninitializedRunner.run(
            uninitializedState, arm9Module, uninitializedArm11Module,
            arm9Memory, arm11Memory, inputs, 2U);
    assert(uninitializedResult.stopped);
    assert(uninitializedResult.slicesCompleted == 0U);
    assert(uninitializedResult.arm9Cycles == 0U &&
           uninitializedResult.arm11Cycles == 0U);
    assert(uninitializedState.arm9.registers[15] == 0U);

    // Missing samples stop safely without entering the next slice.
    // ARM9 has one sample; ARM11 has none, so its next slice must stop.
    DualCpuInterruptInputs incomplete{lines.data(), 1U, lines.data(), 0U, 0U, 0U};
    runner.reset();
    auto bounded = runner.run(state, arm9Module, arm11Module,
            arm9Memory, arm11Memory, incomplete, 2U);
    assert(bounded.stopped && bounded.slicesCompleted == 1U);

    // An incomplete sample window must not discard the ARM11 slice.
    const auto resumedBounded = runner.run(state, arm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 1U);
    assert(!resumedBounded.stopped && resumedBounded.slicesCompleted == 1U);
    assert(resumedBounded.lastCpu == CpuId::Arm11);
    assert(resumedBounded.arm11Cycles == 1U);

    // Interrupt state is kept per CPU; an ARM9 pending IRQ does not leak.
    state.arm9Pending.irq = true;
    assert(state.arm9Pending.irq && !state.arm11Pending.irq);

    // A pending ARM9 IRQ is delivered to its own vector and does not
    // interrupt ARM11, which continues executing its independent program.
    std::array<std::uint8_t, 128> irqArm9Bytes{};
    std::array<std::uint8_t, 128> irqArm11Bytes{};
    ArmMemoryBus irqArm9Memory(irqArm9Bytes.data(), irqArm9Bytes.size());
    ArmMemoryBus irqArm11Memory(irqArm11Bytes.data(), irqArm11Bytes.size());
    assert(irqArm9Memory.write32(24U, 0xE1A00000U)); // IRQ vector: MOV R0,R0
    assert(irqArm9Memory.write32(64U, 0xE0810002U)); // interrupted ADD
    assert(irqArm11Memory.write32(0U, 0xE0810002U)); // independent ADD
    DualCpuState irqState{};
    irqState.arm9.cpsr = 0x1FU; // System mode, IRQ unmasked
    irqState.arm9.registers[15] = 64U;
    irqState.arm9.registers[1] = 7U;
    irqState.arm9.registers[2] = 9U;
    irqState.arm11.cpsr = 0x1FU;
    irqState.arm11.registers[15] = 0U;
    irqState.arm11.registers[1] = 20U;
    irqState.arm11.registers[2] = 3U;
    irqState.arm9Pending.irq = true;
    const std::array<ArmInterruptLines, 1> quietLines{};
    DualCpuInterruptInputs irqInputs{
            quietLines.data(), 1U, quietLines.data(), 1U, 0U, 0U};
    DualCpuExecution irqRunner(1U);
    const auto irqResult = irqRunner.run(irqState, arm9Module, arm11Module,
            irqArm9Memory, irqArm11Memory, irqInputs, 2U);
    assert(!irqResult.stopped && irqResult.slicesCompleted == 2U);
    assert(irqState.arm9.registers[15] == 24U); // ARM9 entered IRQ vector
    assert(irqState.arm11.registers[0] == 23U); // ARM11 executed normally
    assert(irqState.arm11.registers[15] == 4U);
    assert(!irqState.arm9Pending.irq); // accepted latched IRQ is consumed

    // FIQ delivery uses the FIQ vector and swaps the banked R8-R12 set.
    std::array<std::uint8_t, 128> fiqArm9Bytes{};
    std::array<std::uint8_t, 128> fiqArm11Bytes{};
    ArmMemoryBus fiqArm9Memory(fiqArm9Bytes.data(), fiqArm9Bytes.size());
    ArmMemoryBus fiqArm11Memory(fiqArm11Bytes.data(), fiqArm11Bytes.size());
    assert(fiqArm9Memory.write32(28U, 0xE1A00000U)); // FIQ vector: MOV R0,R0
    assert(fiqArm11Memory.write32(0U, 0xE0810002U));
    DualCpuState fiqState{};
    fiqState.arm9.cpsr = 0x1FU; // FIQ unmasked
    fiqState.arm9.registers[15] = 64U;
    fiqState.arm9.registers[8] = 88U;
    fiqState.arm11.cpsr = 0x1FU;
    fiqState.arm11.registers[15] = 0U;
    fiqState.arm11.registers[1] = 4U;
    fiqState.arm11.registers[2] = 5U;
    fiqState.arm9Pending.fiq = true;
    DualCpuExecution fiqRunner(1U);
    const auto fiqResult = fiqRunner.run(fiqState, arm9Module, arm11Module,
            fiqArm9Memory, fiqArm11Memory, irqInputs, 2U);
    assert(!fiqResult.stopped && fiqResult.slicesCompleted == 2U);
    assert(fiqState.arm9.registers[15] == 28U); // ARM9 entered FIQ vector
    assert(fiqState.arm9.registers[8] == 0U); // switched to FIQ R8 bank
    assert(fiqState.arm9Exceptions.sharedR8R12[0] == 88U);
    assert(fiqState.arm11.registers[0] == 9U); // ARM11 did not receive ARM9 FIQ
    assert(fiqState.arm11.registers[15] == 4U);
    assert(!fiqState.arm9Pending.fiq); // accepted latched FIQ is consumed


    // A pending FIQ remains masked when CPSR.F is set; the instruction runs.
    std::array<std::uint8_t, 128> maskedFiqBytes{};
    ArmMemoryBus maskedFiqMemory(maskedFiqBytes.data(), maskedFiqBytes.size());
    assert(maskedFiqMemory.write32(0U, 0xE0810002U)); // ADD R0,R1,R2
    DualCpuState maskedFiqState{};
    maskedFiqState.arm9.cpsr = 0x5FU; // System mode with FIQ masked
    maskedFiqState.arm9.registers[15] = 0U;
    maskedFiqState.arm9.registers[1] = 6U;
    maskedFiqState.arm9.registers[2] = 7U;
    maskedFiqState.arm9Pending.fiq = true;
    DualCpuExecution maskedFiqRunner(1U);
    const auto maskedFiqResult = maskedFiqRunner.run(maskedFiqState,
            arm9Module, arm11Module, maskedFiqMemory, arm11Memory,
            irqInputs, 1U);
    assert(!maskedFiqResult.stopped && maskedFiqResult.slicesCompleted == 1U);
    assert(maskedFiqState.arm9.registers[0] == 13U);
    assert(maskedFiqState.arm9.registers[15] == 4U); // no FIQ vector entry
    assert(maskedFiqState.arm9Pending.fiq); // masked request remains latched

    // When both lines are asserted and unmasked, FIQ has priority over IRQ.
    std::array<std::uint8_t, 128> priorityBytes{};
    ArmMemoryBus priorityMemory(priorityBytes.data(), priorityBytes.size());
    assert(priorityMemory.write32(24U, 0xE1A00000U)); // IRQ vector
    assert(priorityMemory.write32(28U, 0xE1A00000U)); // FIQ vector
    DualCpuState priorityState{};
    priorityState.arm9.cpsr = 0x1FU; // System mode, IRQ and FIQ unmasked
    priorityState.arm9.registers[15] = 64U;
    priorityState.arm9Pending.fiq = true;
    priorityState.arm9Pending.irq = true;
    const std::array<ArmInterruptLines, 1> bothLines{{{true, true}}};
    DualCpuInterruptInputs priorityInputs{
            bothLines.data(), 1U, quietLines.data(), 1U, 0U, 0U};
    DualCpuExecution priorityRunner(1U);
    const auto priorityResult = priorityRunner.run(priorityState,
            arm9Module, arm11Module, priorityMemory, arm11Memory,
            priorityInputs, 1U);
    assert(!priorityResult.stopped && priorityResult.slicesCompleted == 1U);
    assert(priorityState.arm9.registers[15] == 28U); // FIQ wins over IRQ
    assert((priorityState.arm9.cpsr & 0x40U) != 0U); // FIQ is now masked
    assert(!priorityState.arm9Pending.fiq);
    assert(priorityState.arm9Pending.irq); // lower-priority request is retained

    // If FIQ is masked but IRQ is not, the pending IRQ remains eligible.
    // The masked FIQ must remain latched for a later boundary.
    std::array<std::uint8_t, 128> maskedFiqPriorityBytes{};
    ArmMemoryBus maskedFiqPriorityMemory(
            maskedFiqPriorityBytes.data(), maskedFiqPriorityBytes.size());
    assert(maskedFiqPriorityMemory.write32(24U, 0xE1A00000U));
    assert(maskedFiqPriorityMemory.write32(28U, 0xE1A00000U));
    DualCpuState maskedFiqPriorityState{};
    maskedFiqPriorityState.arm9.cpsr = 0x5FU; // FIQ masked, IRQ unmasked
    maskedFiqPriorityState.arm9.registers[15] = 64U;
    maskedFiqPriorityState.arm9Pending.fiq = true;
    maskedFiqPriorityState.arm9Pending.irq = true;
    DualCpuExecution maskedFiqPriorityRunner(1U);
    const auto maskedFiqPriorityResult = maskedFiqPriorityRunner.run(
            maskedFiqPriorityState, arm9Module, arm11Module,
            maskedFiqPriorityMemory, arm11Memory, priorityInputs, 1U);
    assert(!maskedFiqPriorityResult.stopped);
    assert(maskedFiqPriorityResult.slicesCompleted == 1U);
    assert(maskedFiqPriorityState.arm9.registers[15] == 24U);
    assert(!maskedFiqPriorityState.arm9Pending.irq);
    assert(maskedFiqPriorityState.arm9Pending.fiq);

    // Two CPU bus views can address the same caller-owned shared RAM.
    // This verifies backing-store visibility only, not 3DS arbitration/timing.
    std::array<std::uint8_t, 64> sharedRam{};
    ArmMemoryBus arm9SharedBus(sharedRam.data(), sharedRam.size());
    ArmMemoryBus arm11SharedBus(sharedRam.data(), sharedRam.size());
    assert(arm9SharedBus.write32(8U, 0x1234ABCDU));
    std::uint32_t sharedValue = 0U;
    assert(arm11SharedBus.read32(8U, sharedValue));
    assert(sharedValue == 0x1234ABCDU);
    assert(arm11SharedBus.write32(12U, 0xA5A55A5AU));
    assert(arm9SharedBus.read32(12U, sharedValue));
    assert(sharedValue == 0xA5A55A5AU);

    // Exercise actual bounded A32 STR/LDR operations through two CPU bus
    // views backed by the same RAM, not just host-side read/write helpers.
    std::array<std::uint8_t, 64> transferSharedRam{};
    ArmMemoryBus arm9TransferBus(transferSharedRam.data(), transferSharedRam.size());
    ArmMemoryBus arm11TransferBus(transferSharedRam.data(), transferSharedRam.size());
    ArmCpuState arm9TransferState{};
    ArmCpuState arm11TransferState{};
    assert(writeArmRegister(arm9TransferState, 1U, 16U));
    assert(writeArmRegister(arm9TransferState, 2U, 0xC001D00DU));
    const auto sharedStore = executeArmA32MemoryTransfer(
            0xE5812004U, CpuTarget::kArm9, arm9TransferState, arm9TransferBus);
    assert(sharedStore.status == ArmMemoryTransferStatus::kExecuted);
    assert(sharedStore.address == 20U && !sharedStore.load);
    assert(writeArmRegister(arm11TransferState, 1U, 16U));
    const auto sharedLoad = executeArmA32MemoryTransfer(
            0xE5913004U, CpuTarget::kArm11, arm11TransferState, arm11TransferBus);
    std::uint32_t loadedSharedValue = 0U;
    assert(sharedLoad.status == ArmMemoryTransferStatus::kExecuted);
    assert(sharedLoad.address == 20U && sharedLoad.load);
    assert(readArmRegister(arm11TransferState, 3U, loadedSharedValue));
    assert(loadedSharedValue == 0xC001D00DU);

    // If ARM9 faults after one committed cycle in a two-cycle slice,
    // resumption executes only the remaining cycle before ARM11 gets a turn.
    std::array<std::uint8_t, 64> retryArm9Bytes{};
    std::array<std::uint8_t, 64> retryArm11Bytes{};
    ArmMemoryBus retryArm9Bus(retryArm9Bytes.data(), retryArm9Bytes.size());
    ArmMemoryBus retryArm11Bus(retryArm11Bytes.data(), retryArm11Bytes.size());
    assert(retryArm9Bus.write32(0U, 0xE1A00000U)); // first cycle commits a NOP
    assert(retryArm9Bus.write32(4U, 0xE1A0F001U)); // second cycle faults: MOV PC,R1
    assert(retryArm9Bus.write32(8U, 0xE1A00000U)); // NOP after caller repair
    assert(retryArm11Bus.write32(0U, 0xE1A00000U));
    DualCpuState retryState{};
    retryState.arm9.cpsr = 0x1FU;
    retryState.arm9.registers[1] = 0xFFFFFFFFU;
    retryState.arm9.registers[15] = 0U;
    retryState.arm11.cpsr = 0x1FU;
    retryState.arm11.registers[15] = 0U;
    const std::array<ArmInterruptLines, 4> retryLines{};
    DualCpuInterruptInputs retryInputs{
            retryLines.data(), 4U, retryLines.data(), 4U, 0U, 0U};
    DualCpuExecution retryRunner(2U);
    const auto failedSlice = retryRunner.run(retryState, arm9Module,
            arm11Module, retryArm9Bus, retryArm11Bus, retryInputs, 1U);
    assert(failedSlice.stopped && failedSlice.slicesCompleted == 0U);
    assert(failedSlice.arm9Cycles == 1U && failedSlice.arm11Cycles == 0U);
    assert(failedSlice.lastCpu == CpuId::Arm9);
    retryState.arm9.registers[15] = 8U; // caller repairs the execution state
    const auto resumedSlice = retryRunner.run(retryState, arm9Module,
            arm11Module, retryArm9Bus, retryArm11Bus, retryInputs, 1U);
    assert(!resumedSlice.stopped && resumedSlice.slicesCompleted == 1U);
    assert(resumedSlice.arm9Cycles == 1U && resumedSlice.arm11Cycles == 0U);
    assert(resumedSlice.lastCpu == CpuId::Arm9);
    const auto followingSlice = retryRunner.run(retryState, arm9Module,
            arm11Module, retryArm9Bus, retryArm11Bus, retryInputs, 1U);
    assert(!followingSlice.stopped && followingSlice.slicesCompleted == 1U);
    assert(followingSlice.arm9Cycles == 0U && followingSlice.arm11Cycles == 2U);
    assert(followingSlice.lastCpu == CpuId::Arm11);
    assert(retryState.arm11.registers[15] == 8U);

    // Four bounded slices must alternate ARM9/ARM11 twice, with independent
    // PCs and two completed instructions per CPU.
    std::array<std::uint8_t, 128> repeatArm9Bytes{};
    std::array<std::uint8_t, 128> repeatArm11Bytes{};
    ArmMemoryBus repeatArm9Memory(repeatArm9Bytes.data(), repeatArm9Bytes.size());
    ArmMemoryBus repeatArm11Memory(repeatArm11Bytes.data(), repeatArm11Bytes.size());
    assert(repeatArm9Memory.write32(0U, 0xE0810002U));
    assert(repeatArm9Memory.write32(4U, 0xE0810002U));
    assert(repeatArm11Memory.write32(0U, 0xE0810002U));
    assert(repeatArm11Memory.write32(4U, 0xE0810002U));
    DualCpuState repeatState{};
    repeatState.arm9.cpsr = 0x1FU;
    repeatState.arm9.registers[1] = 10U;
    repeatState.arm9.registers[2] = 2U;
    repeatState.arm11.cpsr = 0x1FU;
    repeatState.arm11.registers[1] = 20U;
    repeatState.arm11.registers[2] = 3U;
    const std::array<ArmInterruptLines, 4> repeatLines{};
    DualCpuInterruptInputs repeatInputs{
            repeatLines.data(), 4U, repeatLines.data(), 4U, 0U, 0U};
    DualCpuExecution repeatRunner(1U);
    const auto repeatResult = repeatRunner.run(repeatState, arm9Module,
            arm11Module, repeatArm9Memory, repeatArm11Memory,
            repeatInputs, 4U);
    assert(!repeatResult.stopped && repeatResult.slicesCompleted == 4U);
    assert(repeatResult.arm9Cycles == 2U && repeatResult.arm11Cycles == 2U);
    assert(repeatState.arm9.registers[0] == 12U);
    assert(repeatState.arm11.registers[0] == 23U);
    assert(repeatState.arm9.registers[15] == 8U);
    assert(repeatState.arm11.registers[15] == 8U);

    // End-to-end interleaving: ARM9 executes STR, then ARM11 executes LDR
    // through separate bus views backed by the same caller-owned RAM.
    // This validates sequential cross-CPU visibility through the real
    // interrupt-aware program runner, not hardware bus arbitration.
    std::array<std::uint8_t, 128> interleavedSharedRam{};
    ArmMemoryBus interleavedArm9Bus(
            interleavedSharedRam.data(), interleavedSharedRam.size());
    ArmMemoryBus interleavedArm11Bus(
            interleavedSharedRam.data(), interleavedSharedRam.size());
    assert(interleavedArm9Bus.write32(0U, 0xE5812000U)); // STR R2,[R1]
    assert(interleavedArm11Bus.write32(4U, 0xE5913000U)); // LDR R3,[R1]
    DualCpuState interleavedState{};
    interleavedState.arm9.cpsr = 0x1FU;
    interleavedState.arm9.registers[15] = 0U;
    interleavedState.arm9.registers[1] = 64U;
    interleavedState.arm9.registers[2] = 0x6A5B4C3DU;
    interleavedState.arm11.cpsr = 0x1FU;
    interleavedState.arm11.registers[15] = 4U;
    interleavedState.arm11.registers[1] = 64U;
    const std::array<ArmInterruptLines, 1> interleavedLines{};
    DualCpuInterruptInputs interleavedInputs{
            interleavedLines.data(), 1U,
            interleavedLines.data(), 1U, 0U, 0U};
    DualCpuExecution interleavedRunner(1U);
    const auto interleavedResult = interleavedRunner.run(
            interleavedState, arm9Module, arm11Module,
            interleavedArm9Bus, interleavedArm11Bus,
            interleavedInputs, 2U);
    assert(!interleavedResult.stopped);
    assert(interleavedResult.slicesCompleted == 2U);
    assert(interleavedResult.arm9Cycles == 1U &&
           interleavedResult.arm11Cycles == 1U);
    assert(interleavedState.arm9.registers[15] == 4U);
    assert(interleavedState.arm11.registers[15] == 8U);
    assert(interleavedState.arm11.registers[3] == 0x6A5B4C3DU);
    std::uint32_t interleavedValue = 0U;
    assert(interleavedArm9Bus.read32(64U, interleavedValue));
    assert(interleavedValue == 0x6A5B4C3DU);


    // Reverse direction: ARM11 stores first, then ARM9 observes the value
    // on its next scheduler slice. Two leading/trailing NOPs preserve the
    // scheduler's ARM9 -> ARM11 alternation and exercise both CPU runners.
    std::array<std::uint8_t, 128> reverseSharedRam{};
    ArmMemoryBus reverseArm9Bus(reverseSharedRam.data(), reverseSharedRam.size());
    ArmMemoryBus reverseArm11Bus(reverseSharedRam.data(), reverseSharedRam.size());
    // Keep both instruction streams in distinct shared-RAM addresses:
    // the two CPU bus views share bytes, including executable code.
    assert(reverseArm9Bus.write32(16U, 0xE1A00000U)); // ARM9: MOV R0,R0
    assert(reverseArm9Bus.write32(20U, 0xE5914000U)); // ARM9: LDR R4,[R1]
    assert(reverseArm11Bus.write32(0U, 0xE5812000U)); // ARM11: STR R2,[R1]
    assert(reverseArm11Bus.write32(4U, 0xE1A00000U)); // ARM11: MOV R0,R0
    DualCpuState reverseState{};
    reverseState.arm9.cpsr = 0x1FU;
    reverseState.arm9.registers[15] = 16U;
    reverseState.arm9.registers[1] = 68U;
    reverseState.arm11.cpsr = 0x1FU;
    reverseState.arm11.registers[15] = 0U;
    reverseState.arm11.registers[1] = 68U;
    reverseState.arm11.registers[2] = 0xB16B00B5U;
    const std::array<ArmInterruptLines, 2> reverseLines{};
    DualCpuInterruptInputs reverseInputs{
            reverseLines.data(), 2U, reverseLines.data(), 2U, 0U, 0U};
    DualCpuExecution reverseRunner(1U);
    const auto reverseResult = reverseRunner.run(
            reverseState, arm9Module, arm11Module,
            reverseArm9Bus, reverseArm11Bus, reverseInputs, 4U);
    assert(!reverseResult.stopped && reverseResult.slicesCompleted == 4U);
    assert(reverseResult.arm9Cycles == 2U && reverseResult.arm11Cycles == 2U);
    assert(reverseState.arm9.registers[4] == 0xB16B00B5U);
    std::uint32_t reverseValue = 0U;
    assert(reverseArm11Bus.read32(68U, reverseValue));
    assert(reverseValue == 0xB16B00B5U);


    // Interrupt samples are a stream across scheduler slices, not a per-slice
    // array that restarts at element zero. The IRQ appears only on ARM9's
    // second slice, after ARM11 has had its own first slice.
    std::array<std::uint8_t, 128> streamArm9Bytes{};
    std::array<std::uint8_t, 128> streamArm11Bytes{};
    ArmMemoryBus streamArm9Memory(streamArm9Bytes.data(), streamArm9Bytes.size());
    ArmMemoryBus streamArm11Memory(streamArm11Bytes.data(), streamArm11Bytes.size());
    assert(streamArm9Memory.write32(24U, 0xE1A00000U)); // IRQ vector
    assert(streamArm9Memory.write32(64U, 0xE1A00000U));
    assert(streamArm9Memory.write32(68U, 0xE1A00000U));
    assert(streamArm11Memory.write32(0U, 0xE1A00000U));
    assert(streamArm11Memory.write32(4U, 0xE1A00000U));
    DualCpuState streamState{};
    streamState.arm9.cpsr = 0x1FU;
    streamState.arm9.registers[15] = 64U;
    streamState.arm11.cpsr = 0x1FU;
    const std::array<ArmInterruptLines, 2> arm9Stream{{{false, false}, {true, false}}};
    const std::array<ArmInterruptLines, 2> arm11Stream{};
    DualCpuInterruptInputs streamInputs{
            arm9Stream.data(), 2U, arm11Stream.data(), 2U, 0U, 0U};
    DualCpuExecution streamRunner(1U);
    const auto streamResult = streamRunner.run(streamState, arm9Module,
            arm11Module, streamArm9Memory, streamArm11Memory, streamInputs, 4U);
    assert(!streamResult.stopped && streamResult.slicesCompleted == 4U);
    assert(streamState.arm9.registers[15] == 24U); // second ARM9 sample asserted IRQ
    assert(streamState.arm11.registers[15] == 8U);

    // Long-run integration stress: execute real bounded instructions through
    // both CPU modules for 10,000 scheduler slices. This checks the connected
    // execution path, not just the scheduler's abstract round-robin counter.
    constexpr std::uint32_t kStressInstructionsPerCpu = 5000U;
    constexpr std::uint32_t kStressSlices = kStressInstructionsPerCpu * 2U;
    std::array<std::uint8_t, kStressInstructionsPerCpu * 4U> stressArm9Bytes{};
    std::array<std::uint8_t, kStressInstructionsPerCpu * 4U> stressArm11Bytes{};
    ArmMemoryBus stressArm9Memory(stressArm9Bytes.data(), stressArm9Bytes.size());
    ArmMemoryBus stressArm11Memory(stressArm11Bytes.data(), stressArm11Bytes.size());
    for (std::uint32_t i = 0U; i < kStressInstructionsPerCpu; ++i) {
        const std::uint32_t address = i * 4U;
        assert(stressArm9Memory.write32(address, 0xE1A00000U)); // MOV R0,R0
        assert(stressArm11Memory.write32(address, 0xE1A00000U));
    }
    std::array<ArmInterruptLines, kStressInstructionsPerCpu> stressLines{};
    DualCpuInterruptInputs stressInputs{
            stressLines.data(), kStressInstructionsPerCpu,
            stressLines.data(), kStressInstructionsPerCpu, 0U, 0U};
    DualCpuState stressState{};
    stressState.arm9.cpsr = 0x1FU;
    stressState.arm11.cpsr = 0x1FU;
    DualCpuExecution stressRunner(1U);
    const auto stressResult = stressRunner.run(
            stressState, arm9Module, arm11Module,
            stressArm9Memory, stressArm11Memory, stressInputs, kStressSlices);
    assert(!stressResult.stopped);
    assert(stressResult.slicesCompleted == kStressSlices);
    assert(stressResult.arm9Cycles == kStressInstructionsPerCpu);
    assert(stressResult.arm11Cycles == kStressInstructionsPerCpu);
    assert(stressState.arm9.registers[15] == stressArm9Bytes.size());
    assert(stressState.arm11.registers[15] == stressArm11Bytes.size());

    // Mailbox notification is sampled by the dual-CPU execution loop as an
    // IRQ source and remains latched until explicit acknowledgement.
    std::array<std::uint8_t, 128> mailboxArm9Bytes{};
    std::array<std::uint8_t, 128> mailboxArm11Bytes{};
    ArmMemoryBus mailboxArm9Memory(mailboxArm9Bytes.data(), mailboxArm9Bytes.size());
    ArmMemoryBus mailboxArm11Memory(mailboxArm11Bytes.data(), mailboxArm11Bytes.size());
    assert(mailboxArm9Memory.write32(0U, 0xE1A00000U));
    assert(mailboxArm11Memory.write32(24U, 0xE1A00000U)); // ARM11 IRQ vector
    assert(mailboxArm11Memory.write32(64U, 0xE0810002U));
    DualCpuState mailboxState{};
    mailboxState.arm9.cpsr = 0x1FU;
    mailboxState.arm9.registers[15] = 0U;
    mailboxState.arm11.cpsr = 0x1FU;
    mailboxState.arm11.registers[15] = 64U;
    signalInterCpuEvent(mailboxState, CpuId::Arm9);
    const std::array<ArmInterruptLines, 2> mailboxQuietLines{};
    DualCpuInterruptInputs mailboxInputs{
            mailboxQuietLines.data(), 2U, mailboxQuietLines.data(), 2U, 0U, 0U};
    DualCpuExecution mailboxRunner(1U);
    const auto mailboxResult = mailboxRunner.run(mailboxState,
            arm9Module, arm11Module, mailboxArm9Memory, mailboxArm11Memory,
            mailboxInputs, 2U);
    assert(!mailboxResult.stopped && mailboxResult.slicesCompleted == 2U);
    assert(mailboxState.arm11.registers[15] == 24U);
    assert(mailboxState.pending(CpuId::Arm11).interCpuIrq);
    assert(mailboxState.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(acknowledgeInterCpuEvent(mailboxState, CpuId::Arm11));
    assert(!mailboxState.pending(CpuId::Arm11).interCpuIrq);
    assert(!mailboxState.interCpuEvents.pendingFor(CpuId::Arm11));

    // Reverse direction: an ARM11-originated mailbox event interrupts ARM9
    // through the same bounded execution path, without interrupting ARM11.
    std::array<std::uint8_t, 128> reverseMailboxArm9Bytes{};
    std::array<std::uint8_t, 128> reverseMailboxArm11Bytes{};
    ArmMemoryBus reverseMailboxArm9Memory(
            reverseMailboxArm9Bytes.data(), reverseMailboxArm9Bytes.size());
    ArmMemoryBus reverseMailboxArm11Memory(
            reverseMailboxArm11Bytes.data(), reverseMailboxArm11Bytes.size());
    assert(reverseMailboxArm9Memory.write32(24U, 0xE1A00000U)); // ARM9 IRQ vector
    assert(reverseMailboxArm9Memory.write32(64U, 0xE0810002U));
    assert(reverseMailboxArm11Memory.write32(0U, 0xE1A00000U));
    DualCpuState reverseMailboxState{};
    reverseMailboxState.arm9.cpsr = 0x1FU;
    reverseMailboxState.arm9.registers[15] = 64U;
    reverseMailboxState.arm11.cpsr = 0x1FU;
    reverseMailboxState.arm11.registers[15] = 0U;
    signalInterCpuEvent(reverseMailboxState, CpuId::Arm11);
    DualCpuExecution reverseMailboxRunner(1U);
    const auto reverseMailboxResult = reverseMailboxRunner.run(
            reverseMailboxState, arm9Module, arm11Module,
            reverseMailboxArm9Memory, reverseMailboxArm11Memory,
            mailboxInputs, 2U);
    assert(!reverseMailboxResult.stopped);
    assert(reverseMailboxResult.slicesCompleted == 2U);
    assert(reverseMailboxState.arm9.registers[15] == 24U);
    assert(reverseMailboxState.pending(CpuId::Arm9).interCpuIrq);
    assert(reverseMailboxState.interCpuEvents.pendingFor(CpuId::Arm9));
    assert(reverseMailboxState.arm11.registers[15] == 4U);
    assert(acknowledgeInterCpuEvent(reverseMailboxState, CpuId::Arm9));
    assert(!reverseMailboxState.pending(CpuId::Arm9).interCpuIrq);
    assert(!reverseMailboxState.interCpuEvents.pendingFor(CpuId::Arm9));


    // End-to-end FIFO delivery: a queued word raises the receiving CPU's
    // IRQ, remains pending while data is queued, and is acknowledged only
    // after the final word is consumed.
    std::array<std::uint8_t, 128> fifoArm9Bytes{};
    std::array<std::uint8_t, 128> fifoArm11Bytes{};
    ArmMemoryBus fifoArm9Memory(fifoArm9Bytes.data(), fifoArm9Bytes.size());
    ArmMemoryBus fifoArm11Memory(fifoArm11Bytes.data(), fifoArm11Bytes.size());
    assert(fifoArm9Memory.write32(0U, 0xE1A00000U)); // ARM9 NOP
    assert(fifoArm11Memory.write32(24U, 0xE1A00000U)); // ARM11 IRQ vector
    assert(fifoArm11Memory.write32(64U, 0xE1A00000U)); // ARM11 handler body
    DualCpuState fifoState{};
    fifoState.arm9.cpsr = 0x1FU;
    fifoState.arm11.cpsr = 0x1FU;
    fifoState.arm9.registers[15] = 0U;
    fifoState.arm11.registers[15] = 64U;
    assert(sendInterCpuMessage(fifoState, CpuId::Arm9, 0x13579BDFU));
    assert(sendInterCpuMessage(fifoState, CpuId::Arm9, 0x2468ACE0U));
    DualCpuExecution fifoRunner(1U);
    const auto fifoRun = fifoRunner.run(fifoState, arm9Module, arm11Module,
            fifoArm9Memory, fifoArm11Memory, mailboxInputs, 2U);
    assert(!fifoRun.stopped && fifoRun.slicesCompleted == 2U);
    assert(fifoState.arm11.registers[15] == 24U);
    assert(fifoState.pending(CpuId::Arm11).interCpuIrq);
    std::uint32_t fifoWord = 0U;
    assert(receiveInterCpuMessage(fifoState, CpuId::Arm11, fifoWord));
    assert(fifoWord == 0x13579BDFU);
    assert(fifoState.pending(CpuId::Arm11).interCpuIrq);
    assert(receiveInterCpuMessage(fifoState, CpuId::Arm11, fifoWord));
    assert(fifoWord == 0x2468ACE0U);
    assert(!fifoState.pending(CpuId::Arm11).interCpuIrq);
    assert(!receiveInterCpuMessage(fifoState, CpuId::Arm11, fifoWord));

    // Reverse FIFO path: ARM11 sends a word, ARM9 receives its IRQ and drains
    // the inbox; the independent ARM11 instruction stream still advances.
    std::array<std::uint8_t, 128> fifoReverseArm9Bytes{};
    std::array<std::uint8_t, 128> fifoReverseArm11Bytes{};
    ArmMemoryBus fifoReverseArm9Memory(
            fifoReverseArm9Bytes.data(), fifoReverseArm9Bytes.size());
    ArmMemoryBus fifoReverseArm11Memory(
            fifoReverseArm11Bytes.data(), fifoReverseArm11Bytes.size());
    assert(fifoReverseArm9Memory.write32(24U, 0xE1A00000U)); // ARM9 IRQ vector
    assert(fifoReverseArm9Memory.write32(64U, 0xE1A00000U));
    assert(fifoReverseArm11Memory.write32(0U, 0xE1A00000U)); // ARM11 NOP
    DualCpuState fifoReverseState{};
    fifoReverseState.arm9.cpsr = 0x1FU;
    fifoReverseState.arm11.cpsr = 0x1FU;
    fifoReverseState.arm9.registers[15] = 64U;
    fifoReverseState.arm11.registers[15] = 0U;
    assert(sendInterCpuMessage(fifoReverseState, CpuId::Arm11, 0xCAFEBABEU));
    DualCpuExecution fifoReverseRunner(1U);
    const auto fifoReverseRun = fifoReverseRunner.run(
            fifoReverseState, arm9Module, arm11Module,
            fifoReverseArm9Memory, fifoReverseArm11Memory, mailboxInputs, 2U);
    assert(!fifoReverseRun.stopped && fifoReverseRun.slicesCompleted == 2U);
    assert(fifoReverseState.arm9.registers[15] == 24U);
    assert(fifoReverseState.arm11.registers[15] == 4U);
    assert(fifoReverseState.pending(CpuId::Arm9).interCpuIrq);
    assert(receiveInterCpuMessage(fifoReverseState, CpuId::Arm9, fifoWord));
    assert(fifoWord == 0xCAFEBABEU);
    assert(!fifoReverseState.pending(CpuId::Arm9).interCpuIrq);

    // FIFO saturation through the dual-CPU API: the seventeenth message is
    // rejected, the first sixteen remain ordered, and the receiver IRQ stays
    // asserted until the inbox is completely drained.
    DualCpuState saturatedFifoState{};
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(sendInterCpuMessage(saturatedFifoState, CpuId::Arm9,
                0x90000000U + i));
    }
    assert(saturatedFifoState.ipcFifo.fullFor(CpuId::Arm11));
    assert(saturatedFifoState.pending(CpuId::Arm11).interCpuIrq);
    assert(!sendInterCpuMessage(saturatedFifoState, CpuId::Arm9,
            0xFFFFFFFFU));
    assert(saturatedFifoState.ipcFifo.sizeFor(CpuId::Arm11) ==
            DualCpuIpcFifo::kCapacity);
    assert(saturatedFifoState.pending(CpuId::Arm11).interCpuIrq);
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(receiveInterCpuMessage(saturatedFifoState, CpuId::Arm11, fifoWord));
        assert(fifoWord == 0x90000000U + i);
        assert(saturatedFifoState.pending(CpuId::Arm11).interCpuIrq ==
                (i + 1U < DualCpuIpcFifo::kCapacity));
    }
    assert(saturatedFifoState.ipcFifo.emptyFor(CpuId::Arm11));

    // Optional external IPC level: masked IRQ remains pending until unmasked.
    DualCpuState levelState{};
    levelState.arm9.cpsr = 0x1FU;
    levelState.arm11.cpsr = 0x1FU | 0x80U;
    levelState.arm9.registers[15] = 0U;
    levelState.arm11.registers[15] = 0U;
    DualCpuIpcFifo levelFifo{};
    IpcNotification levelNotification(levelFifo);
    IpcInterruptLines levelLines(levelNotification);
    levelNotification.setReceiveEnabled(CpuId::Arm11, true);
    assert(levelFifo.send(CpuId::Arm9, 42U));
    DualCpuInterruptInputs levelInputs{lines.data(), 2U, lines.data(), 2U, 0U, 0U};
    levelInputs.ipc = &levelLines;
    DualCpuExecution levelRunner(1U);
    auto masked = levelRunner.run(levelState, arm9Module, arm11Module,
            arm9Memory, arm11Memory, levelInputs, 2U);
    assert(!masked.stopped && levelState.arm11.registers[15] == 4U);
    assert(levelLines.asserted(CpuId::Arm11));
    levelState.arm11.cpsr &= ~0x80U;
    auto unmasked = levelRunner.run(levelState, arm9Module, arm11Module,
            arm9Memory, arm11Memory, levelInputs, 2U);
    assert(!unmasked.stopped && levelState.arm11.registers[15] == 24U);
    std::uint32_t levelWord = 0U;
    assert(levelFifo.receive(CpuId::Arm11, levelWord) && levelWord == 42U);
    assert(!levelLines.asserted(CpuId::Arm11));

    // Both inboxes can assert IRQ independently; draining one must not
    // deassert the other CPU's interrupt line.
    std::array<std::uint8_t, 128> both9Bytes{};
    std::array<std::uint8_t, 128> both11Bytes{};
    ArmMemoryBus both9(both9Bytes.data(), both9Bytes.size());
    ArmMemoryBus both11(both11Bytes.data(), both11Bytes.size());
    assert(both9.write32(24U, 0xE1A00000U));
    assert(both11.write32(24U, 0xE1A00000U));
    assert(both9.write32(64U, 0xE1A00000U));
    assert(both11.write32(64U, 0xE1A00000U));
    DualCpuState bothState{};
    bothState.arm9.cpsr = 0x1FU;
    bothState.arm11.cpsr = 0x1FU;
    bothState.arm9.registers[15] = 64U;
    bothState.arm11.registers[15] = 64U;
    DualCpuIpcFifo bothFifo{};
    IpcNotification bothNotification(bothFifo);
    IpcInterruptLines bidirectionalIpcLines(bothNotification);
    bothNotification.setReceiveEnabled(CpuId::Arm9, true);
    bothNotification.setReceiveEnabled(CpuId::Arm11, true);
    assert(bothFifo.send(CpuId::Arm9, 11U));
    assert(bothFifo.send(CpuId::Arm11, 9U));
    DualCpuInterruptInputs bothInputs{mailboxQuietLines.data(), 2U,
            mailboxQuietLines.data(), 2U, 0U, 0U};
    bothInputs.ipc = &bidirectionalIpcLines;
    DualCpuExecution bothRunner(1U);
    const auto bothRun = bothRunner.run(bothState, arm9Module, arm11Module,
            both9, both11, bothInputs, 2U);
    assert(!bothRun.stopped && bothRun.slicesCompleted == 2U);
    assert(bothState.arm9.registers[15] == 24U);
    assert(bothState.arm11.registers[15] == 24U);
    std::uint32_t bothWord = 0U;
    assert(bothFifo.receive(CpuId::Arm9, bothWord) && bothWord == 9U);
    assert(!bidirectionalIpcLines.asserted(CpuId::Arm9));
    assert(bidirectionalIpcLines.asserted(CpuId::Arm11));
    assert(bothFifo.receive(CpuId::Arm11, bothWord) && bothWord == 11U);
    assert(!bidirectionalIpcLines.asserted(CpuId::Arm11));

    // Saturating one direction must not block or clear the opposite inbox.
    DualCpuState independentFifoState{};
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(sendInterCpuMessage(independentFifoState, CpuId::Arm9, i));
    }
    assert(!sendInterCpuMessage(independentFifoState, CpuId::Arm9, 99U));
    assert(sendInterCpuMessage(independentFifoState, CpuId::Arm11, 123U));
    assert(independentFifoState.pending(CpuId::Arm9).interCpuIrq);
    assert(independentFifoState.pending(CpuId::Arm11).interCpuIrq);
    std::uint32_t independentWord = 0U;
    assert(receiveInterCpuMessage(independentFifoState, CpuId::Arm9, independentWord));
    assert(independentWord == 123U);
    assert(!independentFifoState.pending(CpuId::Arm9).interCpuIrq);
    assert(independentFifoState.pending(CpuId::Arm11).interCpuIrq);
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(receiveInterCpuMessage(independentFifoState, CpuId::Arm11, independentWord));
        assert(independentWord == i);
    }
    assert(!independentFifoState.pending(CpuId::Arm11).interCpuIrq);
    // Both directions can be full simultaneously. Freeing one slot must
    // permit a new message only in that direction, preserving FIFO order.
    DualCpuState fullBoth{};
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(sendInterCpuMessage(fullBoth, CpuId::Arm9, 100U + i));
        assert(sendInterCpuMessage(fullBoth, CpuId::Arm11, 200U + i));
    }
    assert(!sendInterCpuMessage(fullBoth, CpuId::Arm9, 999U));
    assert(!sendInterCpuMessage(fullBoth, CpuId::Arm11, 999U));
    std::uint32_t fullWord = 0U;
    assert(receiveInterCpuMessage(fullBoth, CpuId::Arm11, fullWord));
    assert(fullWord == 100U);
    assert(sendInterCpuMessage(fullBoth, CpuId::Arm9, 999U));
    assert(!sendInterCpuMessage(fullBoth, CpuId::Arm11, 999U));
    for (std::uint32_t i = 1U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(receiveInterCpuMessage(fullBoth, CpuId::Arm11, fullWord));
        assert(fullWord == 100U + i);
    }
    assert(receiveInterCpuMessage(fullBoth, CpuId::Arm11, fullWord));
    assert(fullWord == 999U);
    assert(!fullBoth.pending(CpuId::Arm11).interCpuIrq);
    assert(fullBoth.pending(CpuId::Arm9).interCpuIrq);
    for (std::uint32_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(receiveInterCpuMessage(fullBoth, CpuId::Arm9, fullWord));
        assert(fullWord == 200U + i);
    }
    assert(!fullBoth.pending(CpuId::Arm9).interCpuIrq);

    // A zero-slice call must not consume the next scheduled CPU.
    DualCpuState zeroState{};
    zeroState.arm9.cpsr = 0x1FU;
    zeroState.arm11.cpsr = 0x1FU;
    DualCpuExecution zeroRunner(1U);
    const auto zeroResult = zeroRunner.run(zeroState, arm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 0U);
    assert(!zeroResult.stopped && zeroResult.slicesCompleted == 0U);
    assert(zeroResult.arm9Cycles == 0U && zeroResult.arm11Cycles == 0U);
    const auto afterZero = zeroRunner.run(zeroState, arm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 1U);
    assert(!afterZero.stopped && afterZero.lastCpu == CpuId::Arm9);
    assert(afterZero.arm9Cycles == 1U && afterZero.arm11Cycles == 0U);

}
