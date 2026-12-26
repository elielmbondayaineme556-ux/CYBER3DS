#include "cxi_segment_population.h"
#include "cxi_session.h"
#include "cxi_process_image_loader.h"
#include "cxi_executable_inspector.h"
#include "cpu_module.h"
#include "arm_interrupt_program_run.h"
#include "arm_stack_init.h"
#include <array>
#include <cassert>
#include <cstring>
using namespace cyber3ds;

static void putLe32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}
// Exercise inspection, metadata planning, staging, mapping and ARM execution
// from one synthetic readable NCCH/CXI partition.
static void testLoadedImageExecution() {
    std::array<std::uint8_t, 0xA00U> partitionBytes{};
    partitionBytes[0x100U] = 'N';
    partitionBytes[0x101U] = 'C';
    partitionBytes[0x102U] = 'C';
    partitionBytes[0x103U] = 'H';
    putLe32(partitionBytes.data() + 0x104U, 5U);
    putLe32(partitionBytes.data() + 0x180U, 0x400U);
    putLe32(partitionBytes.data() + 0x1A0U, 3U);
    putLe32(partitionBytes.data() + 0x1A4U, 2U);

    // System Control Info: text segment, stack, data segment and BSS.
    putLe32(partitionBytes.data() + 0x210U, 0x1000U);
    putLe32(partitionBytes.data() + 0x214U, 1U);
    putLe32(partitionBytes.data() + 0x218U, 8U);
    putLe32(partitionBytes.data() + 0x21CU, 0x1000U);
    putLe32(partitionBytes.data() + 0x230U, 0x3000U);
    putLe32(partitionBytes.data() + 0x234U, 1U);
    putLe32(partitionBytes.data() + 0x238U, 4U);
    putLe32(partitionBytes.data() + 0x23CU, 4U);

    // ExeFS contains a 12-byte .code: two ARM ADDs and one data word.
    std::memcpy(partitionBytes.data() + 0x600U, ".code", 5U);
    putLe32(partitionBytes.data() + 0x608U, 0U);
    putLe32(partitionBytes.data() + 0x60CU, 12U);
    const std::array<std::uint8_t, 12U> program{{
        0x02U, 0x00U, 0x81U, 0xE0U,
        0x02U, 0x00U, 0x80U, 0xE0U,
        0x78U, 0x56U, 0x34U, 0x12U}};
    std::memcpy(partitionBytes.data() + 0x800U, program.data(), program.size());

    MemoryByteSource source(partitionBytes.data(), partitionBytes.size());
    BoundedReader partition(source, 0U, partitionBytes.size());
    CxiExecutableViews executable{};
    assert(inspectReadableCxiExecutable(partition, executable) ==
           CxiExecutableStatus::kValid);
    CxiProcessImagePlan plan{};
    assert(planReadableCxiProcess(executable, plan) ==
           CxiProcessPlanStatus::kValid);
    assert(plan.segments[0].virtualAddress == 0x1000U);
    assert(plan.segments[2].virtualAddress == 0x3000U);
    assert(plan.stackSizeBytes == 0x1000U && plan.bssSizeBytes == 4U);

    std::array<std::uint8_t, 12U> scratch{};
    std::array<std::uint8_t, 16U> image{};
    CxiLoadedProcessImage loaded{};
    assert(loadPlannedCxiImage(plan, executable.code, scratch.data(), scratch.size(),
        image.data(), image.size(), loaded) == CxiImageLoadStatus::kLoaded);
    std::array<std::uint8_t, 4096> text{}, data{}, stack{};
    text.fill(0xCCU);
    data.fill(0xCCU);
    std::array<CxiSegmentBacking, 3> backing{{{text.data(), text.size()},
        {nullptr, 0U}, {data.data(), data.size()}}};
    // Reject malformed metadata before modifying any backing.
    auto invalid = loaded;
    invalid.segments[2].imageOffsetBytes = 0U;
    assert(!populateCxiSegmentBacking(plan, invalid, image.data(), image.size(), backing));
    assert(text[0] == 0xCCU && data[0] == 0xCCU);
    assert(!populateCxiSegmentBacking(plan, loaded, text.data(), text.size(), backing));
    assert(text[0] == 0xCCU && data[0] == 0xCCU);
    assert(populateCxiSegmentBacking(plan, loaded, image.data(), image.size(), backing));
    assert(text[8] == 0U && data[4] == 0U && data.back() == 0U);
    ArmMemoryBus bus(nullptr, 0);
    assert(mapCxiSegmentsWithStack(plan, backing,
        {stack.data(), stack.size()}, 0x5000U, bus));
    // Prepare a session from the populated image and validate its entry and SP.
    ArmCpuState sessionState{};
    ArmExceptionContext sessionExceptions{};
    ArmMemoryBus sessionBus(nullptr, 0U);
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1000U, ArmInstructionSetState::kA32, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kReady);
    assert(sessionState.registers[15] == 0x1000U);
    assert(sessionState.registers[13] == 0x6000U);
    const auto savedSession = sessionState;
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1008U, ArmInstructionSetState::kA32, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidEntry);
    assert(sessionState.registers == savedSession.registers);
    std::uint32_t sessionWord = 0U;
    assert(sessionBus.read32(0x1000U, sessionWord) && sessionWord == 0xE0810002U);
    // Thumb entry must be halfword aligned and entirely inside text.
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1002U, ArmInstructionSetState::kThumb, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kReady);
    assert(sessionState.registers[15] == 0x1002U);
    assert(sessionState.registers[13] == 0x6000U);
    assert((sessionState.cpsr & 0x20U) != 0U);
    // The last complete Thumb instruction is valid; the next halfword is not.
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1006U, ArmInstructionSetState::kThumb, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kReady);
    assert(sessionState.registers[15] == 0x1006U);
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1008U, ArmInstructionSetState::kThumb, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidEntry);
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1000U, static_cast<ArmInstructionSetState>(255U), sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidEntry);
    assert(sessionState.registers[15] == 0x1006U);
    assert((sessionState.cpsr & 0x20U) != 0U);
    const auto thumbSession = sessionState;
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1001U, ArmInstructionSetState::kThumb, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidEntry);
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x5000U, 0x1008U, ArmInstructionSetState::kThumb, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidEntry);
    assert(prepareCxiSession(plan, backing, {stack.data(), stack.size()},
        0x3000U, 0x1000U, ArmInstructionSetState::kA32, sessionBus,
        sessionState, sessionExceptions) == CxiSessionStatus::kInvalidMapping);
    assert(sessionState.registers == thumbSession.registers);
    assert(sessionState.cpsr == thumbSession.cpsr);
    assert(sessionBus.read32(0x1000U, sessionWord) && sessionWord == 0xE0810002U);
    // Reject stack mappings that overlap a loaded segment or have the wrong
    // backing size; the previously constructed bus remains usable.
    ArmMemoryBus overlappingStackBus(nullptr, 0U);
    assert(!mapCxiSegmentsWithStack(plan, backing,
        {stack.data(), stack.size()}, 0x3000U, overlappingStackBus));
    ArmMemoryBus undersizedStackBus(nullptr, 0U);
    assert(!mapCxiSegmentsWithStack(plan, backing,
        {stack.data(), stack.size() - 1U}, 0x7000U, undersizedStackBus));
    // A failed remap must leave the already usable bus intact.
    assert(!mapCxiSegmentsWithStack(plan, backing,
        {stack.data(), stack.size()}, 0x3000U, bus));
    std::uint32_t preservedInstruction = 0U;
    assert(bus.read32(0x1000U, preservedInstruction));
    assert(preservedInstruction == 0xE0810002U);
    assert(bus.write32(0x5FFCU, 0x11223344U));
    assert(!mapCxiSegmentsWithStack(plan, backing,
        {stack.data(), stack.size() - 1U}, 0x5000U, bus));
    assert(bus.read32(0x5FFCU, preservedInstruction));
    assert(preservedInstruction == 0x11223344U);
    // A writable stack must never alias the read-only code backing.
    assert(!mapCxiSegmentsWithStack(plan, backing,
        {text.data(), text.size()}, 0x7000U, bus));
    assert(bus.read32(0x1000U, preservedInstruction));
    assert(preservedInstruction == 0xE0810002U);
    assert(!bus.write32(0x1000U, 0U));
    assert(bus.read32(0x5FFCU, preservedInstruction));
    assert(preservedInstruction == 0x11223344U);
    ArmCpuState stackState{};
    assert(initializeArmStack(stackState, bus, 0x6000U) ==
           ArmStackInitStatus::kReady);
    assert(stackState.registers[kArmStackPointer] == 0x6000U);
    // Failed stack initialization must not alter the existing CPU state.
    const ArmCpuState savedStackState = stackState;
    assert(initializeArmStack(stackState, bus, 0x5FFCU) ==
           ArmStackInitStatus::kUnalignedStackTop);
    assert(stackState.registers == savedStackState.registers);
    assert(initializeArmStack(stackState, bus, 0x7000U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(stackState.registers == savedStackState.registers);
    assert(initializeArmStack(stackState, bus, 0U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(stackState.registers == savedStackState.registers);
    assert(bus.write32(0x5FFCU, 0x53544143U));
    std::uint32_t stackWord = 0U;
    assert(bus.read32(0x5FFCU, stackWord) && stackWord == 0x53544143U);
    std::uint32_t value = 0U;
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    assert(bus.read32(0x3004U, value) && value == 0U);
    assert(bus.write32(0x3004U, 0xAABBCCDDU));
    assert(bus.read32(0x3004U, value) && value == 0xAABBCCDDU);
    assert(!bus.write32(0x1000U, 0U));
    // Verify that an unmapped gap and the zero-filled tail remain distinct
    // from writable initialized data after executing the loaded image.
    assert(!bus.read32(0x2000U, value));
    assert(bus.read32(0x3008U, value) && value == 0U);
    assert(bus.write32(0x3008U, 0xCAFEBABEU));
    assert(bus.read32(0x3008U, value) && value == 0xCAFEBABEU);
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    CpuModule module;
    assert(module.initialize({CpuTarget::kArm11}));
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[kArmStackPointer] = stackState.registers[kArmStackPointer];
    cpu.registers[15] = plan.segments[0].virtualAddress;
    cpu.registers[1] = 20U;
    cpu.registers[2] = 3U;
    ArmExceptionContext context{};
    const ArmInterruptLines quiet{};
    const auto result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 23U && cpu.registers[15] == 0x1004U);
    const auto second = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(second.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(second.executedInstructions == 1U && second.takenExceptions == 0U);
    assert(cpu.registers[0] == 26U && cpu.registers[15] == 0x1008U);
    assert(cpu.registers[kArmStackPointer] == 0x6000U);
    assert(bus.read32(0x5FFCU, value) && value == 0x53544143U);
    assert(bus.read32(0x3000U, value) && value == 0x12345678U);
    // Restart the loaded program with a two-instruction execution budget.
    ArmCpuState batch{};
    batch.cpsr = 0x1FU;
    batch.registers[kArmStackPointer] = stackState.registers[kArmStackPointer];
    batch.registers[15] = plan.segments[0].virtualAddress;
    batch.registers[1] = 20U;
    batch.registers[2] = 3U;
    ArmExceptionContext batchContext{};
    const std::array<ArmInterruptLines, 2> samples{};
    const auto batched = module.runInterruptAware(batch, bus, batchContext, samples.data(), 2U, 2U, 0U);
    assert(batched.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(batched.executedInstructions == 2U && batched.takenExceptions == 0U);
    assert(batch.registers[0] == cpu.registers[0]);
    assert(batch.registers[15] == cpu.registers[15]);
    assert(batch.registers[kArmStackPointer] == cpu.registers[kArmStackPointer]);
    assert(batch.registers[1] == cpu.registers[1]);
    assert(batch.registers[2] == cpu.registers[2]);
    assert(batch.cpsr == cpu.cpsr);
    assert(bus.read32(0x5FFCU, value) && value == 0x53544143U);
    // The loaded code ends here; do not treat page padding as a third instruction.
    // Verify that the same CPU state can be resumed after a bounded run.
    assert(cpu.registers[1] == 20U && cpu.registers[2] == 3U);
    assert(bus.read32(0x3004U, value) && value == 0xAABBCCDDU);
}

int main() {
    testLoadedImageExecution();
    std::array<std::uint8_t, 4096> text{}, ro{}, data{};
    // Synthetic ARM instruction: ADD R0,R1,R2 (little endian).
    text[0] = 0x02; text[1] = 0x00; text[2] = 0x81; text[3] = 0xE0;
    // ADD R0,R0,R2: execute a dependent instruction next.
    text[4] = 0x02; text[5] = 0x00; text[6] = 0x80; text[7] = 0xE0;
    // Third ADD uses the result of the preceding instruction.
    text[8] = 0x02; text[9] = 0x00; text[10] = 0x80; text[11] = 0xE0;
    CxiProcessImagePlan plan{};
    plan.segments[0] = {0x1000, 1, 4, 4096};
    plan.segments[1] = {0x3000, 1, 4, 4096};
    plan.segments[2] = {0x5000, 1, 4, 4096};
    std::array<CxiSegmentBacking, 3> backing{{{text.data(), text.size()},
        {ro.data(), ro.size()}, {data.data(), data.size()}}};
    ArmMemoryBus bus(nullptr, 0);
    assert(mapCxiSegments(plan, backing, bus));
    CpuModule module;
    assert(module.initialize({CpuTarget::kArm11}));
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 0x1000U;
    cpu.registers[1] = 20U;
    cpu.registers[2] = 3U;
    ArmExceptionContext context{};
    const ArmInterruptLines quiet{};
    auto result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 23U && cpu.registers[15] == 0x1004U);
    result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 26U && cpu.registers[15] == 0x1008U);
    result = module.runInterruptAware(cpu, bus, context, &quiet, 1U, 1U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 1U && result.takenExceptions == 0U);
    assert(cpu.registers[0] == 29U && cpu.registers[15] == 0x100CU);
    // A single bounded run must match three resumed single-instruction runs.
    ArmCpuState batch{};
    batch.cpsr = 0x1FU;
    batch.registers[15] = 0x1000U;
    batch.registers[1] = 20U;
    batch.registers[2] = 3U;
    ArmExceptionContext batchContext{};
    const std::array<ArmInterruptLines, 3> samples{};
    const auto batched = module.runInterruptAware(batch, bus, batchContext,
        samples.data(), 3U, 3U, 0U);
    assert(batched.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(batched.executedInstructions == 3U && batched.takenExceptions == 0U);
    assert(batch.registers == cpu.registers);
    assert(batch.cpsr == cpu.cpsr);

    assert(!bus.write32(0x1000U, 0U));
    assert(!bus.write32(0x3000U, 0U));
    assert(bus.write32(0x5000U, 0x12345678U));
    std::uint32_t value = 0U;
    assert(bus.read32(0x5000U, value) && value == 0x12345678U);
    // A word crossing the mapped data bank must not partially modify it.
    assert(bus.write32(0x5FFCU, 0xA1B2C3D4U));
    assert(!bus.write32(0x5FFEU, 0x11223344U));
    assert(bus.read32(0x5FFCU, value) && value == 0xA1B2C3D4U);
    // A word ending exactly at the bank boundary remains valid.
    assert(!bus.read32(0x5FFEU, value));
    // The final halfword and byte are valid; crossing the bank is not.
    assert(bus.write16(0x5FFEU, 0xBEEFU));
    std::uint16_t half = 0U;
    assert(bus.read16(0x5FFEU, half) && half == 0xBEEFU);
    assert(!bus.write16(0x5FFFU, 0x1234U));
    assert(!bus.read16(0x5FFFU, half) && half == 0xBEEFU);
    std::uint8_t byte = 0U;
    assert(bus.read8(0x5FFFU, byte) && byte == 0xBEU);
    assert(!bus.write8(0x6000U, 0U));
    assert(bus.read32(0x5FFCU, value) && value == 0xBEEFC3D4U);
    // Write permission checks must agree with actual word writes.
    assert(!bus.canWrite32(0x1000U));
    assert(!bus.canWrite32(0x3000U));
    assert(bus.canWrite32(0x5FFCU));
    assert(!bus.canWrite32(0x5FFDU));
    assert(!bus.canWrite32(0x6000U));
    assert(!bus.canWrite32(0xFFFFFFFEU));
    assert(bus.read32(0x5FFCU, value) && value == 0xBEEFC3D4U);
}
