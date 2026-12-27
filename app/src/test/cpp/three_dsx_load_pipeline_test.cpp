#include "three_dsx_service_session.h"
#include "three_dsx_process_session.h"
#include "gpu_command_processor.h"
#include "three_dsx_session.h"
#include "dual_screen_display.h"
#include "three_dsx_arm_memory.h"
#include "three_dsx_arm_entry.h"
#include "cpu_module.h"
#include "arm_interrupt_program_run.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

using namespace cyber3ds;

static void put16(std::vector<std::uint8_t>& b, std::size_t p, std::uint16_t v) {
    b[p] = static_cast<std::uint8_t>(v);
    b[p + 1U] = static_cast<std::uint8_t>(v >> 8U);
}

static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0U; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

static std::vector<std::uint8_t> makeHomebrewImage() {
    // Header + three relocation headers + code(8) + rodata(4) + data(4)
    // + one absolute and one relative relocation entry for the code segment.
    std::vector<std::uint8_t> file(32U + 24U + 20U + 4U + 8U, 0U);
    file[0] = '3'; file[1] = 'D'; file[2] = 'S'; file[3] = 'X';
    put16(file, 4U, 32U);
    put16(file, 6U, 8U);
    put32(file, 16U, 8U);
    put32(file, 20U, 4U);
    put32(file, 24U, 4U);
    put32(file, 28U, 4U);

    // Segment payload starts at 56. These two code words reference
    // ROData (image offset 0x1000) and Data (image offset 0x2000).
    put32(file, 56U, 0x00001000U);
    put32(file, 60U, 0x10002000U);
    put32(file, 68U, 0xAABBCCDDU); // initialized data; BSS is allocated separately

    // Code relocation header: one absolute table entry, one relative.
    put32(file, 32U, 1U);
    put32(file, 36U, 1U);
    put16(file, 72U, 0U); put16(file, 74U, 1U);
    put16(file, 76U, 1U); put16(file, 78U, 1U);
    return file;
}

int main() {
    const auto file = makeHomebrewImage();
    std::array<std::uint8_t, 8> code{};
    std::array<std::uint8_t, 4> readOnly{};
    std::array<std::uint8_t, 8> data{};
    const ThreeDsxSegmentBuffers buffers{
        code.data(), code.size(), readOnly.data(), readOnly.size(),
        data.data(), data.size()
    };

    ThreeDsxInfo info{};
    assert(inspectThreeDsx(file.data(), file.size(), info) == ThreeDsxStatus::kValid);
    assert(loadThreeDsxSegments(file.data(), file.size(), buffers, &info) ==
           ThreeDsxLoadStatus::kLoaded);
    assert(readLe32(code.data()) == 0x00001000U);
    assert(readLe32(code.data() + 4U) == 0x10002000U);
    assert(readLe32(data.data()) == 0xAABBCCDDU);
    assert(readLe32(data.data() + 4U) == 0U); // BSS must be zero-filled

    const ThreeDsxSegmentBases bases{0x00100000U, 0x00101000U, 0x00102000U};
    assert(applyThreeDsxRelocations(file.data(), file.size(), buffers, bases) ==
           ThreeDsxRelocationStatus::kApplied);

    assert(readLe32(code.data()) == 0x00101000U);
    assert(readLe32(code.data() + 4U) == 0x00001FFCU);

    // Verify the relocated image through the ARM memory bridge.
    ThreeDsxArmMemoryView memory(info, buffers, bases);
    assert(memory.valid());

    // Prepare a CPU entry state against the loaded image, then fetch the
    // first instruction through the same mapped guest address space.
    ArmCpuState entryState{};
    assert(initializeThreeDsxArmEntry(
            info, bases.code, 0U, ArmInstructionSetState::kA32, entryState) ==
            ThreeDsxArmEntryStatus::kReady);
    std::uint32_t entryPc = 0U;
    assert(readArmRegister(entryState, kArmProgramCounter, entryPc));
    assert(entryPc == bases.code);
    std::uint32_t entryWord = 0U;
    assert(memory.bus().read32(entryPc, entryWord));
    assert(entryWord == readLe32(code.data()));

    // Thumb entry uses the same mapped image but sets CPSR.T.
    assert(initializeThreeDsxArmEntry(
            info, bases.code, 2U, ArmInstructionSetState::kThumb, entryState) ==
            ThreeDsxArmEntryStatus::kReady);
    assert(readArmRegister(entryState, kArmProgramCounter, entryPc));
    assert(entryPc == bases.code + 2U);
    assert(readArmInstructionSetState(entryState) == ArmInstructionSetState::kThumb);

    std::uint32_t word = 0U;
    assert(memory.bus().read32(bases.code, word) && word == 0x00101000U);
    assert(memory.bus().read32(bases.code + 4U, word) && word == 0x00001FFCU);

    // Follow the relocated absolute pointer into the read-only bank.
    assert(memory.bus().read32(bases.code, word));
    assert(word == bases.readOnly);
    std::uint32_t targetWord = 0xFFFFFFFFU;
    assert(memory.bus().read32(word, targetWord) && targetWord == 0U);
    assert(!memory.bus().write32(word, 0x12345678U));
    assert(memory.bus().read32(word, targetWord) && targetWord == 0U);

    // The relative relocation resolves from its own word to the data bank.
    assert(memory.bus().read32(bases.code + 4U, word));
    const std::uint32_t dataAddress = bases.code + 4U + word;
    assert(dataAddress == bases.data);
    assert(memory.bus().write32(dataAddress, 0x12345678U));
    assert(memory.bus().read32(dataAddress, targetWord) && targetWord == 0x12345678U);

    // The bridge must reject invalid mappings independently of relocation.
    const auto savedCode = code;
    const auto savedReadOnly = readOnly;
    const auto savedData = data;
    const ThreeDsxSegmentBases overlappingView{bases.code, bases.code, bases.data};
    const ThreeDsxSegmentBases unalignedView{bases.code, bases.readOnly + 1U, bases.data};
    ThreeDsxArmMemoryView overlapMemory(info, buffers, overlappingView);
    ThreeDsxArmMemoryView unalignedMemory(info, buffers, unalignedView);
    assert(!overlapMemory.valid() && !unalignedMemory.valid());
    auto aliasedViewBuffers = buffers;
    aliasedViewBuffers.readOnly = code.data() + 4U;
    ThreeDsxArmMemoryView aliasedMemory(info, aliasedViewBuffers, bases);
    assert(!aliasedMemory.valid());
    auto shortViewBuffers = buffers;
    shortViewBuffers.dataCapacity = 3U;
    ThreeDsxArmMemoryView shortMemory(info, shortViewBuffers, bases);
    assert(!shortMemory.valid());
    assert(code == savedCode && readOnly == savedReadOnly && data == savedData);

    // A malformed relocation table must be rejected without partially
    // patching the destination code segment.
    auto malformed = file;
    put16(malformed, 72U, 2U); // skip beyond the last code word
    std::array<std::uint8_t, 8> rejectedCode{};
    std::array<std::uint8_t, 4> rejectedReadOnly{};
    std::array<std::uint8_t, 8> rejectedData{};
    const ThreeDsxSegmentBuffers rejectedBuffers{
        rejectedCode.data(), rejectedCode.size(),
        rejectedReadOnly.data(), rejectedReadOnly.size(),
        rejectedData.data(), rejectedData.size()
    };
    assert(loadThreeDsxSegments(malformed.data(), malformed.size(), rejectedBuffers) ==
           ThreeDsxLoadStatus::kLoaded);
    const auto originalCode = rejectedCode;
    assert(applyThreeDsxRelocations(malformed.data(), malformed.size(),
                                    rejectedBuffers, bases) ==
           ThreeDsxRelocationStatus::kInvalidRelocationTable);
    assert(rejectedCode == originalCode);
    // Invalid guest mappings must not partially relocate any segment.
    const auto codeBefore = rejectedCode;
    const auto roBefore = rejectedReadOnly;
    const auto dataBefore = rejectedData;
    const ThreeDsxSegmentBases overlappingBases{bases.code, bases.code, bases.data};
    assert(applyThreeDsxRelocations(file.data(), file.size(), rejectedBuffers, overlappingBases) ==
           ThreeDsxRelocationStatus::kInvalidSegmentBases);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    const ThreeDsxSegmentBases unalignedBases{bases.code, bases.readOnly + 1U, bases.data};
    assert(applyThreeDsxRelocations(file.data(), file.size(), rejectedBuffers, unalignedBases) ==
           ThreeDsxRelocationStatus::kInvalidSegmentBases);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    // Host buffers must also be distinct, even when guest bases are valid.
    auto aliased = rejectedBuffers;
    aliased.readOnly = rejectedCode.data();
    assert(applyThreeDsxRelocations(file.data(), file.size(), aliased, bases) ==
           ThreeDsxRelocationStatus::kInvalidBuffers);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    // Partial host overlap is also invalid, even with distinct pointers.
    auto partial = rejectedBuffers;
    partial.readOnly = rejectedCode.data() + 4U;
    assert(applyThreeDsxRelocations(file.data(), file.size(), partial, bases) ==
           ThreeDsxRelocationStatus::kInvalidBuffers);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    // Relocation must never overwrite the source file, even partially.
    auto sourceAliasFile = file;
    auto sourceAliasBuffers = rejectedBuffers;
    sourceAliasBuffers.code = sourceAliasFile.data() + 56U;
    assert(applyThreeDsxRelocations(sourceAliasFile.data(), sourceAliasFile.size(),
                                    sourceAliasBuffers, bases) ==
           ThreeDsxRelocationStatus::kInvalidBuffers);
    assert(sourceAliasFile == file);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    // Absolute and relative tables must not patch the same word.
    // Rejection must leave every segment unchanged.
    auto overlapping = file;
    put16(overlapping, 76U, 0U); // relative patch starts at code word zero
    assert(applyThreeDsxRelocations(overlapping.data(), overlapping.size(),
                                    rejectedBuffers, bases) ==
           ThreeDsxRelocationStatus::kOverlappingRelocations);
    assert(rejectedCode == codeBefore && rejectedReadOnly == roBefore && rejectedData == dataBefore);

    // Empty entries may advance a cursor but must not count as patches.
    const std::uint8_t emptyThenPatch[] = {0U, 0U, 0U, 0U, 0U, 0U, 1U, 0U,
                                           1U, 0U, 1U, 0U};
    assert(!threeDsxRelocationsOverlap(emptyThenPatch, 0U, 2U, 8U, 1U));
    assert(threeDsxRelocationsOverlap(emptyThenPatch, 0U, 2U, 4U, 1U));

    // Reject a page-rounded mapping that exceeds the 32-bit address space.
    // Use a valid small segment at the final page as a boundary control.
    const ThreeDsxSegmentBases finalPage{bases.code, bases.readOnly, 0xFFFFF000U};
    // A relative 31-bit relocation from code to the final page is out of range.
    // Isolate the page-boundary test from that independent relocation limit.
    auto boundaryFile = file;
    put32(boundaryFile, 36U, 0U);
    assert(applyThreeDsxRelocations(boundaryFile.data(), boundaryFile.size(), rejectedBuffers, finalPage) ==
           ThreeDsxRelocationStatus::kApplied);

    // The last guest page is usable, but accesses crossing the address-space
    // boundary must fail without changing the mapped bytes.
    ThreeDsxArmMemoryView finalMemory(info, rejectedBuffers, finalPage);
    assert(finalMemory.valid());
    assert(finalMemory.bus().write32(finalPage.data, 0x11223344U));
    std::uint32_t lastWord = 0U;
    assert(finalMemory.bus().read32(finalPage.data, lastWord) && lastWord == 0x11223344U);
    assert(!finalMemory.bus().write32(0xFFFFFFFEU, 0xAABBCCDDU));
    assert(finalMemory.bus().read32(finalPage.data, lastWord) && lastWord == 0x11223344U);

    // Compare the linear overlap detector with a small word-by-word oracle.
    // Each table contains three (skip, patch) entries, including empty patches.
    for (unsigned seed = 0U; seed < 256U; ++seed) {
        std::vector<std::uint8_t> tables(24U, 0U);
        bool occupied[2][24]{};
        for (unsigned t = 0U; t < 2U; ++t) {
            unsigned cursor = 0U;
            for (unsigned n = 0U; n < 3U; ++n) {
                const unsigned skip = (seed >> ((n + t * 2U) % 8U)) & 1U;
                const unsigned count = (seed >> ((n * 2U + t + 1U) % 8U)) & 3U;
                const std::size_t offset = t * 12U + n * 4U;
                put16(tables, offset, static_cast<std::uint16_t>(skip));
                put16(tables, offset + 2U, static_cast<std::uint16_t>(count));
                cursor += skip;
                for (unsigned k = 0U; k < count; ++k) occupied[t][cursor + k] = true;
                cursor += count;
            }
        }
        bool expected = false;
        for (unsigned word = 0U; word < 24U; ++word)
            expected = expected || (occupied[0][word] && occupied[1][word]);
        assert(threeDsxRelocationsOverlap(tables.data(), 0U, 3U, 12U, 3U) == expected);
        assert(threeDsxRelocationsOverlap(tables.data(), 12U, 3U, 0U, 3U) == expected);
    }

    // Adjacent ranges must not overlap; a one-word intersection must overlap.
    std::vector<std::uint8_t> adjacent(8U, 0U);
    put16(adjacent, 2U, 2U);
    put16(adjacent, 4U, 2U);
    put16(adjacent, 6U, 2U);
    assert(!threeDsxRelocationsOverlap(adjacent.data(), 0U, 1U, 4U, 1U));
    put16(adjacent, 4U, 1U);
    assert(threeDsxRelocationsOverlap(adjacent.data(), 0U, 1U, 4U, 1U));
    put16(adjacent, 4U, 0U);
    put16(adjacent, 6U, 0U);
    assert(!threeDsxRelocationsOverlap(adjacent.data(), 0U, 1U, 4U, 1U));
    assert(!threeDsxRelocationsOverlap(adjacent.data(), 0U, 0U, 4U, 1U));

    // A nonempty segment may end exactly at 2^32, but its rounded
    // page range must never extend beyond that boundary.
    const ThreeDsxSegmentBases highUnaligned{bases.code, bases.readOnly, 0xFFFFFFFCU};
    ThreeDsxArmMemoryView highUnalignedMemory(info, rejectedBuffers, highUnaligned);
    assert(!highUnalignedMemory.valid());

    // Page-rounded guest ranges must not overlap even if their actual
    // byte ranges would be disjoint.
    const ThreeDsxSegmentBases samePage{bases.code, bases.code + 4U, bases.data};
    ThreeDsxArmMemoryView samePageMemory(info, rejectedBuffers, samePage);
    assert(!samePageMemory.valid());

    // Execute synthetic ARM instructions through the loaded 3DSX memory view.
    // Replace the relocation test words only after all relocation checks.
    code[0] = 0x02U; code[1] = 0x00U; code[2] = 0x81U; code[3] = 0xE0U;
    code[4] = 0x02U; code[5] = 0x00U; code[6] = 0x80U; code[7] = 0xE0U;
    ArmCpuState running{};
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
           ArmInstructionSetState::kA32, running) == ThreeDsxArmEntryStatus::kReady);
    running.cpsr = 0x1FU;
    running.registers[1] = 20U;
    running.registers[2] = 3U;
    CpuModule cpu;
    assert(cpu.initialize({CpuTarget::kArm11}));
    ArmExceptionContext context{};
    const std::array<ArmInterruptLines, 2> quiet{};
    const auto result = cpu.runInterruptAware(running, memory.bus(), context,
                                               quiet.data(), quiet.size(), 2U, 0U);
    assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(result.executedInstructions == 2U && result.takenExceptions == 0U);
    assert(running.registers[0] == 26U && running.registers[15] == bases.code + 8U);
    // A single-instruction budget must stop between the two loaded instructions.
    ArmCpuState stepped{};
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
           ArmInstructionSetState::kA32, stepped) == ThreeDsxArmEntryStatus::kReady);
    stepped.cpsr = 0x1FU;
    stepped.registers[1] = 20U;
    stepped.registers[2] = 3U;
    ArmExceptionContext steppedContext{};
    const auto first = cpu.runInterruptAware(stepped, memory.bus(), steppedContext,
                                             quiet.data(), 1U, 1U, 0U);
    assert(first.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(first.executedInstructions == 1U && first.takenExceptions == 0U);
    assert(stepped.registers[0] == 23U && stepped.registers[15] == bases.code + 4U);
    const auto second = cpu.runInterruptAware(stepped, memory.bus(), steppedContext,
                                              quiet.data(), 1U, 1U, 0U);
    assert(second.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(second.executedInstructions == 1U && second.takenExceptions == 0U);
    assert(stepped.registers[0] == running.registers[0] &&
           stepped.registers[15] == running.registers[15]);
    // A short interrupt sample buffer must be rejected before any execution.
    ArmCpuState rejected{};
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
           ArmInstructionSetState::kA32, rejected) == ThreeDsxArmEntryStatus::kReady);
    rejected.cpsr = 0x1FU;
    rejected.registers[1] = 20U;
    rejected.registers[2] = 3U;
    const ArmCpuState beforeRejected = rejected;
    ArmExceptionContext rejectedContext{};
    const auto invalid = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                quiet.data(), 1U, 2U, 0U);
    assert(invalid.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(invalid.completedCycles == 0U && invalid.executedInstructions == 0U &&
           invalid.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(rejected.registers[i] == beforeRejected.registers[i]);
    assert(rejected.cpsr == beforeRejected.cpsr);
    // Invalid cycle budgets and missing samples must not execute instructions.
    const auto zeroBudget = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                  quiet.data(), 1U, 0U, 0U);
    assert(zeroBudget.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(zeroBudget.completedCycles == 0U && zeroBudget.executedInstructions == 0U &&
           zeroBudget.takenExceptions == 0U);
    const auto missingSamples = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                      nullptr, 1U, 1U, 0U);
    assert(missingSamples.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(missingSamples.completedCycles == 0U && missingSamples.executedInstructions == 0U &&
           missingSamples.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(rejected.registers[i] == beforeRejected.registers[i]);
    assert(rejected.cpsr == beforeRejected.cpsr);
    // A request above the hard cycle cap must be rejected before execution.
    const auto overBudget = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                   quiet.data(), 1U,
                                                   kArmMaximumInterruptRunCycles + 1U, 0U);
    assert(overBudget.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(overBudget.completedCycles == 0U && overBudget.executedInstructions == 0U &&
           overBudget.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(rejected.registers[i] == beforeRejected.registers[i]);
    assert(rejected.cpsr == beforeRejected.cpsr);
    // Missing samples with an empty buffer must also be rejected.
    const auto emptySamples = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                     nullptr, 0U, 1U, 0U);
    assert(emptySamples.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(emptySamples.requestedCycles == 1U && emptySamples.completedCycles == 0U &&
           emptySamples.executedInstructions == 0U && emptySamples.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(rejected.registers[i] == beforeRejected.registers[i]);
    assert(rejected.cpsr == beforeRejected.cpsr);
    // A short sample buffer must not partially execute a multi-cycle request.
    const auto shortSamples = cpu.runInterruptAware(rejected, memory.bus(), rejectedContext,
                                                     quiet.data(), 1U, 2U, 0U);
    assert(shortSamples.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(shortSamples.lastStepStatus == ArmInterruptStepStatus::kStopped);
    assert(shortSamples.requestedCycles == 2U && shortSamples.completedCycles == 0U &&
           shortSamples.executedInstructions == 0U && shortSamples.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(rejected.registers[i] == beforeRejected.registers[i]);
    assert(rejected.cpsr == beforeRejected.cpsr);
    // An interrupt return address must not wrap at the 32-bit boundary.
    ArmCpuState overflowPc = beforeRejected;
    overflowPc.registers[kArmProgramCounter] = 0xFFFFFFFCU;
    const ArmCpuState beforeOverflow = overflowPc;
    ArmExceptionContext overflowContext{};
    const auto overflow = cpu.runInterruptAware(overflowPc, memory.bus(), overflowContext,
                                                quiet.data(), 1U, 1U, 0U);
    assert(overflow.status == ArmInterruptRunStatus::kStoppedOnError);
    assert(overflow.completedCycles == 0U && overflow.executedInstructions == 0U &&
           overflow.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(overflowPc.registers[i] == beforeOverflow.registers[i]);
    assert(overflowPc.cpsr == beforeOverflow.cpsr);
    // An unaligned vector must stop an eligible IRQ without executing an opcode.
    ArmCpuState badVector = beforeRejected;
    const ArmCpuState beforeBadVector = badVector;
    ArmExceptionContext badVectorContext{};
    const ArmInterruptLines irq{true, false};
    const auto badVectorResult = cpu.runInterruptAware(badVector, memory.bus(),
            badVectorContext, &irq, 1U, 1U, 1U);
    assert(badVectorResult.status == ArmInterruptRunStatus::kStoppedOnError);
    assert(badVectorResult.completedCycles == 0U &&
           badVectorResult.executedInstructions == 0U &&
           badVectorResult.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(badVector.registers[i] == beforeBadVector.registers[i]);
    assert(badVector.cpsr == beforeBadVector.cpsr);
    // An eligible IRQ consumes one cycle, but no instruction.
    ArmCpuState irqCpu = beforeRejected;
    const auto irqPc = irqCpu.registers[kArmProgramCounter];
    ArmExceptionContext irqContext{};
    const auto irqResult = cpu.runInterruptAware(irqCpu, memory.bus(),
            irqContext, &irq, 1U, 1U, 0U);
    assert(irqResult.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(irqResult.lastStepStatus == ArmInterruptStepStatus::kInterruptTaken);
    assert(irqResult.completedCycles == 1U && irqResult.executedInstructions == 0U &&
           irqResult.takenExceptions == 1U);
    assert((irqCpu.cpsr & 0x1FU) == 0x12U);
    assert((irqCpu.cpsr & 0x80U) != 0U);
    assert(irqCpu.registers[kArmProgramCounter] == 0x18U);
    assert(irqCpu.registers[14] == irqPc + 4U);
    // A quiet instruction followed by an IRQ consumes two cycles, not two instructions.
    ArmCpuState sequenceCpu = beforeRejected;
    ArmExceptionContext sequenceContext{};
    const std::array<ArmInterruptLines, 2> sequence{{{false, false}, {true, false}}};
    const auto sequenceResult = cpu.runInterruptAware(sequenceCpu, memory.bus(),
            sequenceContext, sequence.data(), sequence.size(), 2U, 0U);
    assert(sequenceResult.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(sequenceResult.completedCycles == 2U && sequenceResult.executedInstructions == 1U &&
           sequenceResult.takenExceptions == 1U);
    assert(sequenceResult.lastStepStatus == ArmInterruptStepStatus::kInterruptTaken);
    assert(sequenceCpu.registers[0] == 23U);
    assert(sequenceCpu.registers[14] == beforeRejected.registers[kArmProgramCounter] + 8U);
    assert(sequenceCpu.registers[kArmProgramCounter] == 0x18U);
    // A masked IRQ must not prevent execution of the next instruction.
    ArmCpuState maskedCpu = beforeRejected;
    maskedCpu.cpsr |= 0x80U;
    ArmExceptionContext maskedContext{};
    const auto maskedResult = cpu.runInterruptAware(maskedCpu, memory.bus(),
            maskedContext, &irq, 1U, 1U, 0U);
    assert(maskedResult.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(maskedResult.lastStepStatus == ArmInterruptStepStatus::kInstructionExecuted);
    assert(maskedResult.completedCycles == 1U && maskedResult.executedInstructions == 1U &&
           maskedResult.takenExceptions == 0U);
    assert(maskedCpu.registers[kArmProgramCounter] == beforeRejected.registers[kArmProgramCounter] + 4U);
    assert(maskedCpu.registers[0] == 23U);
    assert((maskedCpu.cpsr & 0x80U) != 0U);
    // Synthetic bridge: an ARM store supplies a color to the software renderer.
    // This is a test harness, not a PICA200 command or a 3DS system service.
    code[0] = 0x00U; code[1] = 0x20U; code[2] = 0x81U; code[3] = 0xE5U; // STR R2,[R1]
    ArmCpuState colorCpu{};
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
           ArmInstructionSetState::kA32, colorCpu) == ThreeDsxArmEntryStatus::kReady);
    colorCpu.cpsr = 0x1FU;
    colorCpu.registers[1] = bases.data;
    colorCpu.registers[2] = 0x2468ACFFU;
    ArmExceptionContext colorContext{};
    const auto colorRun = cpu.runInterruptAware(colorCpu, memory.bus(), colorContext,
                                                quiet.data(), 1U, 1U, 0U);
    assert(colorRun.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(colorRun.executedInstructions == 1U && colorRun.takenExceptions == 0U);
    std::uint32_t color = 0U;
    assert(memory.bus().read32(bases.data, color) && color == 0x2468ACFFU);
    std::array<std::uint8_t, 16> pixels{};
    std::array<float, 4> depth{};
    Framebuffer frame;
    assert(frame.bind(pixels.data(), pixels.size(), 2U, 2U, 8U));
    GpuCommandProcessor gpu;
    assert(gpu.enqueueClear(color));
    assert(gpu.execute(frame, 2U, 2U, depth.data(), depth.size()));
    std::uint32_t pixel = 0U;
    assert(frame.getPixel(1U, 1U, pixel) && pixel == color);
    // Compose the CPU-derived color into the actual top-screen dimensions.
    // The lower screen is independent and centered in the combined output.
    std::vector<std::uint8_t> top(400U * 240U * 4U);
    std::vector<std::uint8_t> bottom(320U * 240U * 4U);
    std::vector<std::uint8_t> output(400U * 480U * 4U, 0x7FU);
    std::vector<float> screenDepth(400U * 240U);
    Framebuffer topFrame, bottomFrame;
    assert(topFrame.bind(top.data(), top.size(), 400U, 240U, 1600U));
    assert(bottomFrame.bind(bottom.data(), bottom.size(), 320U, 240U, 1280U));
    assert(gpu.enqueueClear(color));
    assert(gpu.execute(topFrame, 400U, 240U, screenDepth.data(), screenDepth.size()));
    assert(bottomFrame.setPixel(0U, 0U, 0x112233FFU));
    assert(composeDualScreens(top.data(), top.size(), 1600U,
            bottom.data(), bottom.size(), 1280U,
            output.data(), output.size(), 1600U));
    const auto pixelAt = [&output](std::size_t x, std::size_t y) {
        return (y * 400U + x) * 4U;
    };
    const auto topPixel = pixelAt(399U, 239U);
    assert(output[topPixel] == 0x24U && output[topPixel + 1U] == 0x68U &&
           output[topPixel + 2U] == 0xACU && output[topPixel + 3U] == 0xFFU);
    const auto bottomPixel = pixelAt(40U, 240U);
    assert(output[bottomPixel] == 0x11U && output[bottomPixel + 1U] == 0x22U &&
           output[bottomPixel + 2U] == 0x33U && output[bottomPixel + 3U] == 0xFFU);
    // Fresh session: execute a synthetic MOV through the integrated bridge.
    code[0] = 0x2AU; code[1] = 0x00U; code[2] = 0xA0U; code[3] = 0xE3U;
    ArmCpuState sessionCpu{};
    ArmExceptionContext sessionExceptions{};
    const auto session = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, sessionCpu, sessionExceptions,
            quiet.data(), quiet.size(), 1U, 0U);
    assert(session.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(session.execution.executedInstructions == 1U);
    assert(sessionCpu.registers[0] == 42U);
    assert(sessionCpu.registers[kArmProgramCounter] == bases.code + 4U);
    const auto savedSession = sessionCpu;
    const auto badSession = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, sessionCpu, sessionExceptions,
            nullptr, 0U, 1U, 0U);
    assert(badSession.status == ThreeDsxSessionStatus::kExecutionStopped);
    assert(badSession.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(sessionCpu.registers[0] == savedSession.registers[0]);
    assert(sessionCpu.registers[kArmProgramCounter] == savedSession.registers[kArmProgramCounter]);
    // Resume without resetting registers or the program counter.
    code[4] = 0x01U; code[5] = 0x00U; code[6] = 0x80U; code[7] = 0xE2U; // ADD R0,R0,#1
    const auto resumed = resumeThreeDsxSession(info, buffers, bases,
            sessionCpu, sessionExceptions, quiet.data(), quiet.size(), 1U, 0U);
    assert(resumed.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(resumed.execution.executedInstructions == 1U);
    assert(sessionCpu.registers[0] == 43U);
    assert(sessionCpu.registers[kArmProgramCounter] == bases.code + 8U);
    const auto beforeResume = sessionCpu;
    const auto rejectedResume = resumeThreeDsxSession(info, buffers, bases,
            sessionCpu, sessionExceptions, nullptr, 0U, 1U, 0U);
    assert(rejectedResume.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(sessionCpu.registers[0] == beforeResume.registers[0]);
    assert(sessionCpu.registers[kArmProgramCounter] == beforeResume.registers[kArmProgramCounter]);
    // Splitting a run must match a continuous run on the same image.
    ArmCpuState continuous{};
    ArmExceptionContext continuousExceptions{};
    const auto full = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, continuous, continuousExceptions,
            quiet.data(), quiet.size(), 2U, 0U);
    assert(full.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(full.execution.executedInstructions == 2U);
    assert(full.execution.takenExceptions == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(continuous.registers[i] == sessionCpu.registers[i]);
    assert(continuous.cpsr == sessionCpu.cpsr);
    // Invalid mappings must not change the resumed CPU.
    const auto invalidMapping = resumeThreeDsxSession(info, buffers, overlappingView,
            sessionCpu, sessionExceptions, quiet.data(), quiet.size(), 1U, 0U);
    assert(invalidMapping.status == ThreeDsxSessionStatus::kInvalidMemory);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(sessionCpu.registers[i] == beforeResume.registers[i]);
    assert(sessionCpu.cpsr == beforeResume.cpsr);
    // Interrupt delivery must also agree across a session boundary.
    ArmCpuState irqFull{}, irqSplit{};
    ArmExceptionContext irqFullContext{}, irqSplitContext{};
    const std::array<ArmInterruptLines, 2> irqSamples{{{false, false}, {true, false}}};
    const auto fullIrq = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, irqFull, irqFullContext,
            irqSamples.data(), irqSamples.size(), 2U, 0U);
    const auto firstIrq = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, irqSplit, irqSplitContext,
            irqSamples.data(), 1U, 1U, 0U);
    const auto secondIrq = resumeThreeDsxSession(info, buffers, bases,
            irqSplit, irqSplitContext, irqSamples.data() + 1U, 1U, 1U, 0U);
    assert(fullIrq.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(firstIrq.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(secondIrq.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(fullIrq.execution.executedInstructions ==
           firstIrq.execution.executedInstructions + secondIrq.execution.executedInstructions);
    assert(fullIrq.execution.takenExceptions == 1U);
    assert(secondIrq.execution.takenExceptions == 1U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(irqFull.registers[i] == irqSplit.registers[i]);
    assert(irqFull.cpsr == irqSplit.cpsr);
    // Reject an oversized resume budget without changing the CPU.
    const auto beforeOversized = sessionCpu;
    const auto oversized = resumeThreeDsxSession(info, buffers, bases,
            sessionCpu, sessionExceptions, quiet.data(), quiet.size(),
            kArmMaximumInterruptRunCycles + 1U, 0U);
    assert(oversized.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(oversized.execution.completedCycles == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        assert(sessionCpu.registers[i] == beforeOversized.registers[i]);
    assert(sessionCpu.cpsr == beforeOversized.cpsr);
    // Thumb homebrew session: resume after MOVS and execute ADDS.
    code[0] = 0x2AU; code[1] = 0x20U; // MOVS R0,#42
    code[2] = 0x01U; code[3] = 0x30U; // ADDS R0,#1
    ArmCpuState thumbCpu{};
    ArmExceptionContext thumbContext{};
    const auto thumbFirst = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kThumb, thumbCpu, thumbContext,
            quiet.data(), quiet.size(), 1U, 0U);
    assert(thumbFirst.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(thumbCpu.registers[0] == 42U);
    assert(thumbCpu.registers[kArmProgramCounter] == bases.code + 2U);
    const auto thumbNext = resumeThreeDsxSession(info, buffers, bases,
            thumbCpu, thumbContext, quiet.data(), quiet.size(), 1U, 0U);
    assert(thumbNext.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(thumbCpu.registers[0] == 43U);
    assert(thumbCpu.registers[kArmProgramCounter] == bases.code + 4U);
    assert(readArmInstructionSetState(thumbCpu) == ArmInstructionSetState::kThumb);
    // Thumb conditional branch after resuming: MOVS sets Z, BEQ skips a halfword.
    code[0] = 0x00U; code[1] = 0x20U; // MOVS R0,#0
    code[2] = 0x00U; code[3] = 0xD0U; // BEQ +0
    code[4] = 0x11U; code[5] = 0x21U; // skipped MOVS R1,#17
    code[6] = 0x22U; code[7] = 0x21U; // MOVS R1,#34
    ArmCpuState branchCpu{};
    ArmExceptionContext branchContext{};
    const auto branchFirst = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kThumb, branchCpu, branchContext,
            quiet.data(), quiet.size(), 1U, 0U);
    assert(branchFirst.status == ThreeDsxSessionStatus::kBudgetReached);
    const auto branchNext = resumeThreeDsxSession(info, buffers, bases,
            branchCpu, branchContext, quiet.data(), quiet.size(), 2U, 0U);
    assert(branchNext.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(branchNext.execution.executedInstructions == 2U);
    assert(branchCpu.registers[1] == 34U);
    assert(branchCpu.registers[kArmProgramCounter] == bases.code + 8U);
    // Optional stack is mapped separately and initialized only on fresh entry.
    std::array<std::uint8_t, 4096> stackBytes{};
    const ThreeDsxStack stack{stackBytes.data(), stackBytes.size(), 0x00200000U};
    ThreeDsxArmMemoryView stackMemory(info, buffers, bases, &stack);
    assert(stackMemory.valid());
    assert(stackMemory.bus().write32(stack.base + 4092U, 0x12345678U));
    std::uint32_t stackWord = 0U;
    assert(stackMemory.bus().read32(stack.base + 4092U, stackWord) && stackWord == 0x12345678U);
    assert(!stackMemory.bus().write32(stack.base + 4094U, 0U));
    const ThreeDsxStack overlapStack{stackBytes.data(), stackBytes.size(), bases.code};
    const ThreeDsxStack aliasStack{code.data(), 4096U, 0x00200000U};
    const ThreeDsxStack badStack{stackBytes.data(), 4095U, 0x00200000U};
    assert(!ThreeDsxArmMemoryView(info, buffers, bases, &overlapStack).valid());
    assert(!ThreeDsxArmMemoryView(info, buffers, bases, &aliasStack).valid());
    assert(!ThreeDsxArmMemoryView(info, buffers, bases, &badStack).valid());
    ArmCpuState stackCpu{};
    ArmExceptionContext stackContext{};
    const auto stackRun = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kThumb, stackCpu, stackContext,
            quiet.data(), quiet.size(), 1U, 0U, &stack);
    assert(stackRun.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(stackCpu.registers[kArmStackPointer] == stack.base + stack.size);
    stackCpu.registers[kArmStackPointer] -= 4U;
    const auto stackResume = resumeThreeDsxSession(info, buffers, bases,
            stackCpu, stackContext, quiet.data(), quiet.size(), 1U, 0U, &stack);
    assert(stackResume.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(stackCpu.registers[kArmStackPointer] == stack.base + stack.size - 4U);
    {
    // Invalid service-run budgets must not execute guest code or dispatch.
    PrototypeServiceBridge<1U, 8U> bridge;
    GuestServiceAdapter<1U, 8U> adapter(bridge);
    ArmCpuState serviceCpu = stackCpu;
    ArmExceptionContext serviceContext = stackContext;
    const auto beforeService = serviceCpu;
    const auto invalidServiceRun = resumePrototypeThreeDsxWithServices(
            info, buffers, bases, &stack, serviceCpu, serviceContext,
            quiet.data(), quiet.size(), 0U, 0U, adapter);
    assert(invalidServiceRun.status == PrototypeServiceRunStatus::kInvalidArguments);
    assert(invalidServiceRun.completedCycles == 0U);
    assert(invalidServiceRun.dispatchedServices == 0U);
    assert(serviceCpu.registers == beforeService.registers);
    assert(serviceCpu.cpsr == beforeService.cpsr);
    const auto oversizedServiceRun = resumePrototypeThreeDsxWithServices(
            info, buffers, bases, &stack, serviceCpu, serviceContext,
            quiet.data(), quiet.size(), kArmMaximumInterruptRunCycles + 1U, 0U, adapter);
    assert(oversizedServiceRun.status == PrototypeServiceRunStatus::kInvalidArguments);
    assert(oversizedServiceRun.completedCycles == 0U && oversizedServiceRun.dispatchedServices == 0U);
    assert(serviceCpu.registers == beforeService.registers);
    assert(serviceCpu.cpsr == beforeService.cpsr);
    const auto missingSamples = resumePrototypeThreeDsxWithServices(
            info, buffers, bases, &stack, serviceCpu, serviceContext,
            nullptr, 0U, 1U, 0U, adapter);
    assert(missingSamples.status == PrototypeServiceRunStatus::kInvalidArguments);
    assert(missingSamples.completedCycles == 0U && missingSamples.dispatchedServices == 0U);
    assert(serviceCpu.registers == beforeService.registers);
    assert(serviceCpu.cpsr == beforeService.cpsr);
    // An unrecognized SVC must stop the prototype runner, not dispatch.
    // This is a synthetic test, not a Nintendo kernel service.
    code[0] = 0x2BU; code[1] = 0x00U; code[2] = 0x00U; code[3] = 0xEFU;
    ArmCpuState rejectedCpu{};
    ArmExceptionContext rejectedContext{};
    const auto yielded = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, rejectedCpu, rejectedContext,
            quiet.data(), quiet.size(), 1U, 0U, &stack, true);
    assert(yielded.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    assert(yielded.execution.lastSoftwareInterruptImmediate == 0x2BU);
    const auto rejectedState = rejectedCpu;
    const auto rejected = handlePrototypeThreeDsxInterrupt(yielded, info, buffers,
            bases, &stack, rejectedCpu, rejectedContext, adapter);
    assert(rejected == ServiceDispatchStatus::kInvalidPayload);
    assert(rejectedCpu.registers == rejectedState.registers);
    assert(rejectedCpu.cpsr == rejectedState.cpsr);
    // Exercise the runner itself with a fresh session at the unknown SVC.
    ArmCpuState runnerCpu{};
    ArmExceptionContext runnerContext{};
    const auto initialized = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, runnerCpu, runnerContext,
            quiet.data(), quiet.size(), 1U, 0U, &stack, true);
    assert(initialized.status == ThreeDsxSessionStatus::kSoftwareInterrupt);
    // Re-enter the same instruction from the original user/system context.
    // Restore a fresh state by initializing at the entry through the entry API.
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
            ArmInstructionSetState::kA32, runnerCpu) == ThreeDsxArmEntryStatus::kReady);
    runnerCpu.cpsr = (runnerCpu.cpsr & ~0x1FU) | 0x1FU;
    runnerContext = ArmExceptionContext{};
    const auto rejectedRun = resumePrototypeThreeDsxWithServices(info, buffers,
            bases, &stack, runnerCpu, runnerContext, quiet.data(), quiet.size(),
            1U, 0U, adapter);
    assert(rejectedRun.status == PrototypeServiceRunStatus::kUnhandledSvc);
    assert(rejectedRun.completedCycles == 1U && rejectedRun.dispatchedServices == 0U);
    // Synthetic service: dispatch a bounded guest payload and resume execution.
    unsigned calls = 0U;
    const auto handler = +[](const std::uint8_t* payload, std::size_t size, void* context) noexcept {
        if (size != 1U || payload[0] != 0x5AU) return false;
        ++*static_cast<unsigned*>(context);
        return true;
    };
    assert(bridge.registry().registerService("test", handler, &calls) == ServiceDispatchStatus::kDispatched);
    data[0] = 't'; data[1] = 'e'; data[2] = 's'; data[3] = 't'; data[4] = 0U; data[5] = 0x5AU;
    code[0] = 0x2AU; code[1] = 0U; code[2] = 0U; code[3] = 0xEFU; // synthetic SVC
    code[4] = 0x07U; code[5] = 0x00U; code[6] = 0xA0U; code[7] = 0xE3U; // MOV R0,#7
    ArmCpuState dispatchCpu{};
    ArmExceptionContext dispatchContext{};
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
            ArmInstructionSetState::kA32, dispatchCpu) == ThreeDsxArmEntryStatus::kReady);
    dispatchCpu.cpsr = (dispatchCpu.cpsr & ~0x1FU) | 0x1FU;
    dispatchCpu.registers[0] = bases.data;
    dispatchCpu.registers[1] = bases.data + 5U;
    dispatchCpu.registers[2] = 1U;
    const auto dispatchedRun = resumePrototypeThreeDsxWithServices(info, buffers,
            bases, &stack, dispatchCpu, dispatchContext, quiet.data(), quiet.size(),
            2U, 0U, adapter);
    assert(dispatchedRun.status == PrototypeServiceRunStatus::kBudgetReached);
    assert(dispatchedRun.dispatchedServices == 1U && calls == 1U);
    assert(dispatchedRun.completedCycles == 2U);
    assert(dispatchCpu.registers[0] == 7U);
    assert(dispatchCpu.registers[kArmProgramCounter] == bases.code + 8U);
    // An unhandled SVC consumes a cycle and enters an exception, not a guest instruction.
    assert(rejectedRun.executedInstructions == 0U);
    assert(rejectedRun.takenExceptions == 1U);
    assert(rejectedRun.dispatchedServices == 0U);
    assert(rejectedRun.lastSession.execution.lastSoftwareInterruptImmediate == 0x2BU);
    // Unknown service names must stop execution without invoking the registered handler.
    code[0] = 0x2AU;
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
            ArmInstructionSetState::kA32, runnerCpu) == ThreeDsxArmEntryStatus::kReady);
    runnerCpu.cpsr = (runnerCpu.cpsr & ~0x1FU) | 0x1FU;
    runnerContext = ArmExceptionContext{};
    data[0] = 'x'; data[1] = 0U;
    runnerCpu.registers[0] = bases.data;
    runnerCpu.registers[1] = bases.data + 5U;
    runnerCpu.registers[2] = 1U;
    const auto unknownRun = resumePrototypeThreeDsxWithServices(info, buffers,
            bases, &stack, runnerCpu, runnerContext, quiet.data(), quiet.size(),
            2U, 0U, adapter);
    assert(unknownRun.status == PrototypeServiceRunStatus::kServiceRejected);
    assert(unknownRun.lastDispatch == ServiceDispatchStatus::kUnknownService);
    assert(unknownRun.completedCycles == 1U && unknownRun.dispatchedServices == 0U);
    assert(calls == 1U);
    // Fresh entry rejects invalid budgets without changing the caller's CPU.
    const auto beforeFresh = runnerCpu;
    const auto invalidFresh = runPrototypeThreeDsxWithServices(info, buffers, bases,
            &stack, 0U, ArmInstructionSetState::kA32, runnerCpu, runnerContext,
            quiet.data(), quiet.size(), 0U, 0U, adapter);
    assert(invalidFresh.status == PrototypeServiceRunStatus::kInvalidArguments);
    assert(runnerCpu.registers == beforeFresh.registers && runnerCpu.cpsr == beforeFresh.cpsr);
    assert(invalidFresh.dispatchedServices == 0U);
    // Fresh entry can dispatch and continue through the next instruction.
    data[0] = 't'; data[1] = 'e'; data[2] = 's'; data[3] = 't'; data[4] = 0U; data[5] = 0x5AU;
    // The fresh entry starts with zeroed registers, so this case is rejected.
    const auto fresh = runPrototypeThreeDsxWithServices(info, buffers, bases,
            &stack, 0U, ArmInstructionSetState::kA32, runnerCpu, runnerContext,
            quiet.data(), quiet.size(), 1U, 0U, adapter);
    assert(fresh.status == PrototypeServiceRunStatus::kServiceRejected);
    assert(fresh.lastDispatch == ServiceDispatchStatus::kInvalidName);
    assert(calls == 1U);
    // A known service with a rejected payload must not resume guest execution.
    data[0] = 't'; data[1] = 'e'; data[2] = 's'; data[3] = 't'; data[4] = 0U;
    data[5] = 0U;
    assert(initializeThreeDsxArmEntry(info, bases.code, 0U,
            ArmInstructionSetState::kA32, runnerCpu) == ThreeDsxArmEntryStatus::kReady);
    runnerCpu.cpsr = (runnerCpu.cpsr & ~0x1FU) | 0x1FU;
    runnerContext = ArmExceptionContext{};
    runnerCpu.registers[0] = bases.data;
    runnerCpu.registers[1] = bases.data + 5U;
    runnerCpu.registers[2] = 1U;
    const auto deniedRun = resumePrototypeThreeDsxWithServices(info, buffers,
            bases, &stack, runnerCpu, runnerContext, quiet.data(), quiet.size(),
            2U, 0U, adapter);
    assert(deniedRun.status == PrototypeServiceRunStatus::kServiceRejected);
    assert(deniedRun.lastDispatch == ServiceDispatchStatus::kHandlerRejected);
    assert(deniedRun.completedCycles == 1U && deniedRun.dispatchedServices == 0U);
    assert(calls == 1U);
    }
    // ExitProcess stops at the SVC; unknown SVCs must not be treated as exit.
    std::array<ArmInterruptLines, 2> processSamples{};
    ArmCpuState processCpu{};
    ArmExceptionContext processExceptions{};
    code[0] = 0x03U; code[1] = 0U; code[2] = 0U; code[3] = 0xEFU;
    code[4] = 0x07U; code[5] = 0U; code[6] = 0xA0U; code[7] = 0xE3U;
    auto exited = runThreeDsxProcessUntilSvc(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U);
    assert(exited.status == ThreeDsProcessStatus::kExited);
    assert(exited.session.execution.completedCycles == 1U);
    assert(processCpu.registers[0] == 0U);
    code[0] = 0x04U;
    auto unknown = runThreeDsxProcessUntilSvc(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U);
    assert(unknown.status == ThreeDsProcessStatus::kUnhandledSvc);
    assert(processCpu.registers[0] == 0U);
    // Thumb SVC uses a different instruction encoding but the same process boundary.
    code[0] = 0x03U; code[1] = 0xDFU; // SVC 3
    code[2] = 0x07U; code[3] = 0x20U; // MOVS R0, #7
    auto thumbExit = runThreeDsxProcessUntilSvc(info, buffers, bases, 0U,
            ArmInstructionSetState::kThumb, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U);
    assert(thumbExit.status == ThreeDsProcessStatus::kExited);
    assert(thumbExit.session.execution.completedCycles == 1U);
    assert(processCpu.registers[0] == 0U);
    code[0] = 0x04U; // SVC 4 is not implemented.
    auto thumbUnknown = runThreeDsxProcessUntilSvc(info, buffers, bases, 0U,
            ArmInstructionSetState::kThumb, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U);
    assert(thumbUnknown.status == ThreeDsProcessStatus::kUnhandledSvc);
    assert(processCpu.registers[0] == 0U);
    // The service runner must stop at ExitProcess, before the following MOV.
    PrototypeServiceBridge<1U, 8U> processBridge;
    GuestServiceAdapter<1U, 8U> processAdapter(processBridge);
    code[0] = 0x03U; code[1] = 0U; code[2] = 0U; code[3] = 0xEFU;
    code[4] = 0x07U; code[5] = 0U; code[6] = 0xA0U; code[7] = 0xE3U;
    const auto serviceExit = runPrototypeThreeDsxWithServices(info, buffers, bases,
            &stack, 0U, ArmInstructionSetState::kA32, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U, processAdapter);
    assert(serviceExit.status == PrototypeServiceRunStatus::kProcessExited);
    assert(serviceExit.completedCycles == 1U && serviceExit.dispatchedServices == 0U);
    assert(processCpu.registers[0] == 0U);
    assert(serviceExit.lastSession.execution.lastSoftwareInterruptImmediate == 0x03U);
    // Unknown SVCs are distinct from rejected synthetic service requests.
    code[0] = 0x04U;
    const auto unhandledSvc = runPrototypeThreeDsxWithServices(info, buffers, bases,
            &stack, 0U, ArmInstructionSetState::kA32, processCpu, processExceptions,
            processSamples.data(), processSamples.size(), 2U, 0U, processAdapter);
    assert(unhandledSvc.status == PrototypeServiceRunStatus::kUnhandledSvc);
    assert(unhandledSvc.completedCycles == 1U && unhandledSvc.dispatchedServices == 0U);
    assert(processCpu.registers[0] == 0U);
    assert(unhandledSvc.lastSession.execution.lastSoftwareInterruptImmediate == 0x04U);
    // End-to-end prepared image: inspect, load, relocate, map, then execute
    // a tiny synthetic ARM11 program until its ExitProcess SVC.
    std::vector<std::uint8_t> executable(64U, 0U);
    executable[0] = '3'; executable[1] = 'D';
    executable[2] = 'S'; executable[3] = 'X';
    put16(executable, 4U, 32U);
    put16(executable, 6U, 8U);
    put32(executable, 16U, 8U);
    put32(executable, 20U, 0U);
    put32(executable, 24U, 0U);
    put32(executable, 28U, 0U);
    // MOV R0, #42 ; SVC #3 (ExitProcess).
    put32(executable, 56U, 0xE3A0002AU);
    put32(executable, 60U, 0xEF000003U);
    std::array<std::uint8_t, 8U> executableCode{};
    std::array<std::uint8_t, 0U> executableReadOnly{};
    std::array<std::uint8_t, 0U> executableData{};
    const ThreeDsxSegmentBuffers executableBuffers{
        executableCode.data(), executableCode.size(),
        executableReadOnly.data(), executableReadOnly.size(),
        executableData.data(), executableData.size()
    };
    const ThreeDsxSegmentBases executableBases{
        0x00100000U, 0x00101000U, 0x00101000U
    };
    ThreeDsxInfo executableInfo{};
    const auto preparedExecutable = prepareThreeDsxImage(
        executable.data(), executable.size(), executableBuffers,
        executableBases, executableInfo);
    assert(preparedExecutable.status == ThreeDsxPrepareStatus::kReady);
    std::array<std::uint8_t, 4096U> executableStackBytes{};
    const ThreeDsxStack executableStack{
        executableStackBytes.data(), executableStackBytes.size(), 0x00200000U
    };
    std::array<ArmInterruptLines, 2U> executableQuietSamples{};
    ArmCpuState executableCpu{};
    ArmExceptionContext executableExceptions{};
    const auto executableResult = runThreeDsxProcessUntilSvc(
        executableInfo, executableBuffers, executableBases, 0U,
        ArmInstructionSetState::kA32, executableCpu, executableExceptions,
        executableQuietSamples.data(), executableQuietSamples.size(),
        2U, 0U, &executableStack);
    assert(executableResult.status == ThreeDsProcessStatus::kExited);
    assert(executableResult.session.execution.executedInstructions == 1U);
    assert(executableResult.session.execution.lastSoftwareInterruptImmediate ==
           kThreeDsExitProcessSvc);
    assert(executableCpu.registers[0] == 42U);
    return 0;
}
