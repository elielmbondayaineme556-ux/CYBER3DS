#include "three_dsx_arm_memory.h"
#include "three_dsx_session.h"
#include "arm_program_step.h"
#include "arm_program_run.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

static void put16(std::vector<std::uint8_t>& bytes, std::size_t offset,
                   std::uint16_t value) {
    bytes[offset] = static_cast<std::uint8_t>(value);
    bytes[offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
}

static void put32(std::vector<std::uint8_t>& bytes, std::size_t offset,
                   std::uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i)
        bytes[offset + i] = static_cast<std::uint8_t>(value >> (i * 8U));
}

static std::vector<std::uint8_t> makeExecutableImage() {
    std::vector<std::uint8_t> file(72U, 0U);
    file[0] = '3'; file[1] = 'D'; file[2] = 'S'; file[3] = 'X';
    put16(file, 4U, 32U);
    put16(file, 6U, 8U);
    put32(file, 16U, 8U);
    put32(file, 20U, 4U);
    put32(file, 24U, 8U);
    put32(file, 28U, 4U);
    put32(file, 56U, 0xE3A0002AU); // MOV r0, #42
    put32(file, 60U, 0xE2801001U); // ADD r1, r0, #1
    put32(file, 64U, 0x12345678U);
    return file;
}

int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 8U> code{{0x2AU, 0x00U, 0xA0U, 0xE3U}}; // MOV r0, #42
    std::array<std::uint8_t, 4U> ro{{0x11U, 0x12U, 0x13U, 0x14U}};
    std::array<std::uint8_t, 8U> data{{0x21U, 0x22U, 0x23U, 0x24U}};
    ThreeDsxInfo info{};
    info.codeSize = 4U;
    info.readOnlySize = 4U;
    info.dataSize = 4U; // Initialized data only.
    info.bssSize = 4U;
    ThreeDsxSegmentBuffers buffers{
        code.data(), code.size(), ro.data(), ro.size(), data.data(), data.size()
    };
    const ThreeDsxSegmentBases bases{0x00100000U, 0x00101000U, 0x00102000U};
    ThreeDsxArmMemoryView view(info, buffers, bases);
    assert(view.valid());

    // Exercise fresh process startup with a caller-owned stack. The session
    // must initialize SP to the stack top before the bounded ARM11 run.
    std::array<std::uint8_t, 4096U> processStack{};
    const ThreeDsxStack stack{processStack.data(), processStack.size(), 0x00103000U};
    ThreeDsxArmMemoryView stackedView(info, buffers, bases, &stack);
    assert(stackedView.valid());
    ThreeDsxStack overlappingStack{processStack.data(), processStack.size(),
                                   bases.data};
    ThreeDsxArmMemoryView overlappingStackView(info, buffers, bases,
                                                &overlappingStack);
    assert(!overlappingStackView.valid());
    ThreeDsxStack aliasedStack{code.data(), processStack.size(), 0x00103000U};
    ThreeDsxArmMemoryView aliasedStackView(info, buffers, bases, &aliasedStack);
    assert(!aliasedStackView.valid());

    ArmCpuState processCpu{};
    ArmExceptionContext processExceptions{};
    const ArmInterruptLines quietInterrupts{};
    const auto processRun = runThreeDsxSession(info, buffers, bases, 0U,
            ArmInstructionSetState::kA32, processCpu, processExceptions,
            &quietInterrupts, 1U, 1U, 0U, &stack);
    assert(processRun.status == ThreeDsxSessionStatus::kBudgetReached);
    assert(processRun.execution.executedInstructions == 1U);
    assert(processCpu.registers[kArmStackPointer] ==
           stack.base + static_cast<std::uint32_t>(stack.size));
    assert(processCpu.registers[0] == 42U);

    std::uint32_t word = 0U;
    assert(view.bus().read32(bases.code, word) && word == 0xE3A0002AU);
    ArmCpuState cpu{};
    cpu.registers[kArmProgramCounter] = bases.code;
    const ArmProgramStepResult executed =
            executeArmA32ProgramStep(CpuTarget::kArm9, cpu, view.bus());
    assert(executed.status == ArmProgramStepStatus::kExecuted);
    assert(cpu.registers[0] == 42U);
    assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
    assert(view.bus().read32(bases.readOnly, word) && word == 0x14131211U);
    assert(view.bus().read32(bases.data, word) && word == 0x24232221U);
    assert(view.bus().read32(bases.data + 4U, word) && word == 0U);
    assert(!view.bus().write32(bases.code, 0U));
    assert(!view.bus().write32(bases.readOnly, 0U));
    assert(view.bus().write32(bases.data, 0xAABBCCDDU));
    assert(data[0] == 0xDDU && data[3] == 0xAAU);

    // Multi-byte accesses must stay inside a single mapped bank.
    const auto dataBeforeBoundary = data;
    word = 0xDEADBEEFU;
    assert(!view.bus().read32(bases.data + 5U, word));
    assert(word == 0xDEADBEEFU);
    assert(!view.bus().write32(bases.data + 5U, 0x11223344U));
    assert(data == dataBeforeBoundary);
    std::uint16_t boundaryHalf = 0U;
    assert(view.bus().read16(bases.data + 6U, boundaryHalf) && boundaryHalf == 0U);
    assert(!view.bus().write16(bases.data + 7U, 0xFFFFU));
    assert(data == dataBeforeBoundary);

    ThreeDsxSegmentBases overlap{0x00100000U, 0x00100004U, 0x00102000U};
    ThreeDsxArmMemoryView rejected(info, buffers, overlap);
    assert(!rejected.valid());

    ThreeDsxSegmentBuffers aliased = buffers;
    aliased.readOnly = code.data();
    ThreeDsxArmMemoryView aliasRejected(info, aliased, bases);
    assert(!aliasRejected.valid());

    ThreeDsxSegmentBuffers tooSmall = buffers;
    tooSmall.dataCapacity = 4U;
    ThreeDsxArmMemoryView insufficient(info, tooSmall, bases);
    assert(!insufficient.valid());

    ThreeDsxInfo emptyReadOnly = info;
    emptyReadOnly.readOnlySize = 0U;
    ThreeDsxSegmentBuffers noReadOnly = buffers;
    noReadOnly.readOnly = nullptr;
    noReadOnly.readOnlyCapacity = 0U;
    ThreeDsxArmMemoryView optionalBank(emptyReadOnly, noReadOnly, bases);
    assert(optionalBank.valid());
    assert(optionalBank.bus().read32(bases.code, word));

    // Reject unaligned bases and page-rounded overlap even if bytes do not overlap.
    ThreeDsxSegmentBases unalignedBases = bases;
    unalignedBases.data += 1U;
    ThreeDsxArmMemoryView unalignedView(info, buffers, unalignedBases);
    assert(!unalignedView.valid());
    ThreeDsxSegmentBases samePage = bases;
    samePage.readOnly = bases.code;
    ThreeDsxArmMemoryView samePageView(info, buffers, samePage);
    assert(!samePageView.valid());
    // A segment may end exactly at the 32-bit address-space boundary.
    ThreeDsxSegmentBases lastPage = bases;
    lastPage.data = 0xFFFFF000U;
    ThreeDsxArmMemoryView lastPageView(info, buffers, lastPage);
    assert(lastPageView.valid());
    assert(lastPageView.bus().read32(lastPage.data, word));
    assert(!lastPageView.bus().read32(0U, word));

    // Complete synthetic path: inspect, load, relocate, map, fetch and execute.
    const std::vector<std::uint8_t> executableFile = makeExecutableImage();
    std::array<std::uint8_t, 8U> loadedCode{};
    std::array<std::uint8_t, 4U> loadedReadOnly{};
    std::array<std::uint8_t, 8U> loadedData{};
    const ThreeDsxSegmentBuffers loadedBuffers{
        loadedCode.data(), loadedCode.size(),
        loadedReadOnly.data(), loadedReadOnly.size(),
        loadedData.data(), loadedData.size()
    };
    // Reject overlapping output segments and source before any write.
    ThreeDsxSegmentBuffers overlapping = loadedBuffers;
    overlapping.readOnly = loadedCode.data() + 2U;
    const auto originalCode = loadedCode;
    assert(loadThreeDsxSegments(executableFile.data(), executableFile.size(),
                               overlapping) == ThreeDsxLoadStatus::kInvalidOutputBuffer);
    assert(loadedCode == originalCode);
    auto aliasedFile = executableFile;
    ThreeDsxSegmentBuffers sourceAlias = loadedBuffers;
    sourceAlias.code = aliasedFile.data() + 56U;
    assert(loadThreeDsxSegments(aliasedFile.data(), aliasedFile.size(),
                               sourceAlias) == ThreeDsxLoadStatus::kInvalidOutputBuffer);
    assert(aliasedFile == executableFile);
    assert(loadedCode == originalCode);
    ThreeDsxInfo loadedInfo{};
    assert(inspectThreeDsx(executableFile.data(), executableFile.size(), loadedInfo) ==
           ThreeDsxStatus::kValid);
    assert(loadThreeDsxSegments(executableFile.data(), executableFile.size(),
                                loadedBuffers, &loadedInfo) == ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(executableFile.data(), executableFile.size(),
                                    loadedBuffers, bases) ==
           ThreeDsxRelocationStatus::kApplied);
    assert(loadedData[4] == 0U && loadedData[7] == 0U);
    ThreeDsxArmMemoryView loadedView(loadedInfo, loadedBuffers, bases);
    assert(loadedView.valid());
    ArmCpuState loadedCpu{};
    loadedCpu.registers[kArmProgramCounter] = bases.code;
    const auto loadedStep = executeArmA32ProgramStep(
            CpuTarget::kArm9, loadedCpu, loadedView.bus());
    assert(loadedStep.status == ArmProgramStepStatus::kExecuted);
    assert(loadedCpu.registers[0] == 42U);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 4U);

    // Execute the loaded image through the bounded multi-instruction runner.
    loadedCpu.registers[kArmProgramCounter] = bases.code;
    const auto loadedRun = runArmA32Program(
            CpuTarget::kArm9, loadedCpu, loadedView.bus(), 2U);
    assert(loadedRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(loadedRun.completedSteps == 2U);
    assert(loadedCpu.registers[0] == 42U);
    assert(loadedCpu.registers[1] == 43U);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 8U);

    // The same loaded image must produce identical state across bounded slices.
    ArmCpuState slicedCpu{};
    slicedCpu.registers[kArmProgramCounter] = bases.code;
    const auto firstSlice = runArmA32Program(CpuTarget::kArm9, slicedCpu, loadedView.bus(), 1U);
    assert(firstSlice.status == ArmProgramRunStatus::kStepLimitReached);
    assert(firstSlice.completedSteps == 1U && firstSlice.hasLastStep);
    assert(slicedCpu.registers[0] == 42U);
    assert(slicedCpu.registers[kArmProgramCounter] == bases.code + 4U);
    const auto secondSlice = runArmA32Program(CpuTarget::kArm9, slicedCpu, loadedView.bus(), 1U);
    assert(secondSlice.status == ArmProgramRunStatus::kStepLimitReached);
    assert(secondSlice.completedSteps == 1U && secondSlice.hasLastStep);
    assert(slicedCpu.registers == loadedCpu.registers);
    assert(slicedCpu.cpsr == loadedCpu.cpsr);
    const auto slicedFault = runArmA32Program(CpuTarget::kArm9, slicedCpu, loadedView.bus(), 1U);
    assert(slicedFault.status == ArmProgramRunStatus::kStoppedOnError);
    assert(slicedFault.completedSteps == 0U && slicedFault.hasLastStep);
    assert(slicedFault.lastStep.status == ArmProgramStepStatus::kFetchOutOfRange);
    assert(slicedCpu.registers == loadedCpu.registers);

    // A longer run must count only the two successful instructions before a fault.
    loadedCpu.registers[kArmProgramCounter] = bases.code;
    const auto overrun = runArmA32Program(CpuTarget::kArm9, loadedCpu, loadedView.bus(), 3U);
    assert(overrun.status == ArmProgramRunStatus::kStoppedOnError);
    assert(overrun.completedSteps == 2U && overrun.hasLastStep);
    assert(overrun.lastStep.status == ArmProgramStepStatus::kFetchOutOfRange);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 8U);

    // The next fetch is outside the loaded code bank: stop without advancing PC.
    const auto fault = runArmA32Program(CpuTarget::kArm9, loadedCpu, loadedView.bus(), 1U);
    assert(fault.status == ArmProgramRunStatus::kStoppedOnError);
    assert(fault.completedSteps == 0U && fault.hasLastStep);
    assert(fault.lastStep.status == ArmProgramStepStatus::kFetchOutOfRange);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 8U);

    // Invalid limits must not execute or mutate the CPU.
    const auto invalid = runArmA32Program(CpuTarget::kArm9, loadedCpu, loadedView.bus(), 0U);
    assert(invalid.status == ArmProgramRunStatus::kInvalidStepLimit);
    assert(invalid.completedSteps == 0U && !invalid.hasLastStep);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 8U);

    // A32 fetch must reject an unaligned PC without changing it.
    loadedCpu.registers[kArmProgramCounter] = bases.code + 1U;
    const auto unaligned = runArmA32Program(CpuTarget::kArm9, loadedCpu, loadedView.bus(), 1U);
    assert(unaligned.status == ArmProgramRunStatus::kStoppedOnError);
    assert(unaligned.completedSteps == 0U && unaligned.hasLastStep);
    assert(unaligned.lastStep.status == ArmProgramStepStatus::kFetchUnaligned);
    assert(loadedCpu.registers[kArmProgramCounter] == bases.code + 1U);

    // Reject limits above the cap before fetching or changing registers.
    const auto savedRegisters = loadedCpu.registers;
    const auto excessive = runArmA32Program(
            CpuTarget::kArm9, loadedCpu, loadedView.bus(), kArmMaximumProgramSteps + 1U);
    assert(excessive.status == ArmProgramRunStatus::kInvalidStepLimit);
    assert(excessive.completedSteps == 0U && !excessive.hasLastStep);
    assert(loadedCpu.registers == savedRegisters);

    // Run STR r0, [r1] then LDR r2, [r1] through the fetched program.
    // Code is initialized by the host before execution; guest writes remain denied.
    loadedCode = {{0x00U, 0x00U, 0x81U, 0xE5U, 0x00U, 0x20U, 0x91U, 0xE5U}};
    ArmCpuState transferCpu{};
    transferCpu.registers[kArmProgramCounter] = bases.code;
    transferCpu.registers[0] = 0x12345678U;
    transferCpu.registers[1] = bases.data;
    const auto transferRun = runArmA32Program(
            CpuTarget::kArm9, transferCpu, loadedView.bus(), 2U);
    assert(transferRun.status == ArmProgramRunStatus::kStepLimitReached);
    assert(transferRun.completedSteps == 2U);
    assert(transferCpu.registers[2] == 0x12345678U);
    assert(transferCpu.registers[kArmProgramCounter] == bases.code + 8U);
    assert(loadedView.bus().read32(bases.data, word) && word == 0x12345678U);

    // STR into read-only code must abort without changing code or PC.
    ArmCpuState protectedCpu{};
    protectedCpu.registers[kArmProgramCounter] = bases.code;
    protectedCpu.registers[0] = 0xDEADBEEFU;
    protectedCpu.registers[1] = bases.code;
    const auto protectedRegisters = protectedCpu.registers;
    const auto codeBefore = loadedCode;
    const auto denied = runArmA32Program(
            CpuTarget::kArm9, protectedCpu, loadedView.bus(), 1U);
    assert(denied.status == ArmProgramRunStatus::kStoppedOnError);
    assert(denied.completedSteps == 0U && denied.hasLastStep);
    assert(denied.lastStep.status == ArmProgramStepStatus::kDataAbort);
    assert(protectedCpu.registers == protectedRegisters);
    assert(loadedCode == codeBefore);

    // The same instruction must also reject writes to read-only data.
    protectedCpu.registers[1] = bases.readOnly;
    const auto roRegisters = protectedCpu.registers;
    const auto roBefore = loadedReadOnly;
    const auto deniedRo = runArmA32Program(
            CpuTarget::kArm9, protectedCpu, loadedView.bus(), 1U);
    assert(deniedRo.status == ArmProgramRunStatus::kStoppedOnError);
    assert(deniedRo.completedSteps == 0U && deniedRo.hasLastStep);
    assert(deniedRo.lastStep.status == ArmProgramStepStatus::kDataAbort);
    assert(loadedReadOnly == roBefore);
    assert(protectedCpu.registers == roRegisters);
    assert(protectedCpu.registers[kArmProgramCounter] == bases.code);

    // Unmapped data addresses must abort both STR and LDR without CPU changes.
    ArmCpuState unmappedCpu{};
    unmappedCpu.registers[kArmProgramCounter] = bases.code;
    unmappedCpu.registers[0] = 0x87654321U;
    unmappedCpu.registers[1] = 0x00300000U;
    const auto unmappedRegisters = unmappedCpu.registers;
    const auto dataBeforeUnmapped = loadedData;
    const auto unmappedStore = runArmA32Program(
            CpuTarget::kArm9, unmappedCpu, loadedView.bus(), 1U);
    assert(unmappedStore.status == ArmProgramRunStatus::kStoppedOnError);
    assert(unmappedStore.completedSteps == 0U && unmappedStore.hasLastStep);
    assert(unmappedStore.lastStep.status == ArmProgramStepStatus::kDataAbort);
    assert(unmappedCpu.registers == unmappedRegisters);
    unmappedCpu.registers[kArmProgramCounter] = bases.code + 4U;
    const auto unmappedLoadRegisters = unmappedCpu.registers;
    const auto unmappedLoad = runArmA32Program(
            CpuTarget::kArm9, unmappedCpu, loadedView.bus(), 1U);
    assert(unmappedLoad.status == ArmProgramRunStatus::kStoppedOnError);
    assert(unmappedLoad.completedSteps == 0U && unmappedLoad.hasLastStep);
    assert(unmappedLoad.lastStep.status == ArmProgramStepStatus::kDataAbort);
    assert(unmappedCpu.registers == unmappedLoadRegisters);
    assert(loadedData == dataBeforeUnmapped);
    assert(loadedCode == codeBefore);
    assert(loadedReadOnly == roBefore);

    // The final aligned word belongs to each mapped segment; the next does not.
    assert(loadedView.bus().read32(bases.code + 4U, word));
    assert(!loadedView.bus().read32(bases.code + 8U, word));
    assert(loadedView.bus().read32(bases.readOnly, word));
    assert(!loadedView.bus().read32(bases.readOnly + 4U, word));
    assert(loadedView.bus().read32(bases.data + 4U, word));
    assert(!loadedView.bus().read32(bases.data + 8U, word));
    const auto boundaryData = loadedData;
    assert(!loadedView.bus().write32(bases.data + 8U, 0x11223344U));
    assert(loadedData == boundaryData);

    // A multi-byte access crossing a bank boundary must be atomic.
    const auto beforeCrossing = loadedData;
    assert(!loadedView.bus().write16(bases.data + 7U, 0xABCDU));
    assert(!loadedView.bus().write32(bases.data + 6U, 0x12345678U));
    assert(loadedData == beforeCrossing);
    std::uint16_t half = 0xCAFEU;
    assert(!loadedView.bus().read16(bases.data + 7U, half));
    assert(half == 0xCAFEU);
    word = 0xDEADBEEFU;
    assert(!loadedView.bus().read32(bases.data + 6U, word));
    assert(word == 0xDEADBEEFU);

    // A failed EQ condition must skip an otherwise invalid memory access.
    // STR EQ r0, [r1] with Z clear must not cause a data abort.
    loadedCode = {{0x00U, 0x00U, 0x81U, 0x05U, 0x00U, 0x20U, 0x91U, 0x05U}};
    ArmCpuState conditionalCpu{};
    conditionalCpu.registers[kArmProgramCounter] = bases.code;
    conditionalCpu.registers[0] = 0xCAFEBABEU;
    conditionalCpu.registers[1] = 0x00300000U;
    const auto conditionalBefore = conditionalCpu.registers;
    const auto conditionalData = loadedData;
    const auto skipped = executeArmA32ProgramStep(CpuTarget::kArm9, conditionalCpu, loadedView.bus());
    assert(skipped.status == ArmProgramStepStatus::kConditionFailed);
    auto expected = conditionalBefore;
    expected[kArmProgramCounter] += 4U;
    assert(conditionalCpu.registers == expected);
    assert(conditionalCpu.cpsr == 0U && loadedData == conditionalData);
    // The same unmapped address must abort when the condition passes.
    conditionalCpu.registers[kArmProgramCounter] = bases.code;
    writeArmStatusFlag(conditionalCpu, ArmStatusFlag::Zero, true);
    const auto beforeAbort = conditionalCpu.registers;
    const auto flagsBeforeAbort = conditionalCpu.cpsr;
    const auto conditionalAbort = executeArmA32ProgramStep(CpuTarget::kArm9, conditionalCpu, loadedView.bus());
    assert(conditionalAbort.status == ArmProgramStepStatus::kDataAbort);
    assert(conditionalCpu.registers == beforeAbort);
    assert(conditionalCpu.cpsr == flagsBeforeAbort && loadedData == conditionalData);

    // A fault after a successful instruction preserves the committed result.
    // MOV r0, #42; LDR r2, [r1] with r1 unmapped.
    loadedCode = {{0x2AU, 0x00U, 0xA0U, 0xE3U, 0x00U, 0x20U, 0x91U, 0xE5U}};
    ArmCpuState sequenceCpu{};
    sequenceCpu.registers[kArmProgramCounter] = bases.code;
    sequenceCpu.registers[1] = 0x00300000U;
    sequenceCpu.registers[2] = 0x11223344U;
    const auto sequenceData = loadedData;
    const auto sequence = runArmA32Program(CpuTarget::kArm9, sequenceCpu, loadedView.bus(), 2U);
    assert(sequence.status == ArmProgramRunStatus::kStoppedOnError);
    assert(sequence.completedSteps == 1U && sequence.hasLastStep);
    assert(sequence.lastStep.status == ArmProgramStepStatus::kDataAbort);
    assert(sequenceCpu.registers[0] == 42U);
    assert(sequenceCpu.registers[2] == 0x11223344U);
    assert(sequenceCpu.registers[kArmProgramCounter] == bases.code + 4U);
    assert(loadedData == sequenceData);

    // A skipped invalid access counts as a step and execution continues.
    // STREQ r0, [r1]; MOV r2, #7.
    loadedCode = {{0x00U, 0x00U, 0x81U, 0x05U, 0x07U, 0x20U, 0xA0U, 0xE3U}};
    ArmCpuState skipSequence{};
    skipSequence.registers[kArmProgramCounter] = bases.code;
    skipSequence.registers[0] = 0xCAFEBABEU;
    skipSequence.registers[1] = 0x00300000U;
    const auto skipData = loadedData;
    const auto skipResult = runArmA32Program(CpuTarget::kArm9, skipSequence, loadedView.bus(), 2U);
    assert(skipResult.status == ArmProgramRunStatus::kStepLimitReached);
    assert(skipResult.completedSteps == 2U && skipResult.hasLastStep);
    assert(skipResult.lastStep.status == ArmProgramStepStatus::kExecuted);
    assert(skipSequence.registers[0] == 0xCAFEBABEU);
    assert(skipSequence.registers[2] == 7U);
    assert(skipSequence.registers[kArmProgramCounter] == bases.code + 8U);
    assert(loadedData == skipData);

    // A self-branch must remain bounded on both CPU targets.
    // B . (EAFFFFFE) targets the current instruction, not PC + 4.
    loadedCode = {{0xFEU, 0xFFU, 0xFFU, 0xEAU, 0x00U, 0x00U, 0xA0U, 0xE3U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState loopCpu{};
        loopCpu.registers[kArmProgramCounter] = bases.code;
        loopCpu.registers[0] = 0x12345678U;
        const auto before = loopCpu.registers;
        const auto loop = runArmA32Program(target, loopCpu, loadedView.bus(), kArmMaximumProgramSteps);
        assert(loop.status == ArmProgramRunStatus::kStepLimitReached);
        assert(loop.completedSteps == kArmMaximumProgramSteps && loop.hasLastStep);
        assert(loop.lastStep.status == ArmProgramStepStatus::kExecuted);
        assert(loopCpu.registers == before);
        assert(loopCpu.cpsr == 0U);
    }

    // A branch to itself must stop at the requested budget, on both targets.
    // A32 B . (PC + 8 - 8), followed by an unused word.
    loadedCode = {{0xFEU, 0xFFU, 0xFFU, 0xEAU, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState loopCpu{};
        loopCpu.registers[kArmProgramCounter] = bases.code;
        loopCpu.registers[0] = 0x12345678U;
        const auto before = loopCpu.registers;
        const auto loop = runArmA32Program(target, loopCpu, loadedView.bus(), 32U);
        assert(loop.status == ArmProgramRunStatus::kStepLimitReached);
        assert(loop.completedSteps == 32U && loop.hasLastStep);
        assert(loop.lastStep.status == ArmProgramStepStatus::kExecuted);
        assert(loopCpu.registers == before);
    }

    // Thumb data faults must be distinguished from instruction fetch faults.
    // LDR r0, [r1, #0], with an unmapped data address.
    loadedCode = {{0x08U, 0x68U, 0U, 0U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState thumbCpu{};
        thumbCpu.cpsr = 0x20U;
        thumbCpu.registers[kArmProgramCounter] = bases.code;
        thumbCpu.registers[0] = 0x12345678U;
        thumbCpu.registers[1] = 0x00300000U;
        const auto before = thumbCpu.registers;
        assert(executeArmThumbProgramStep(target, thumbCpu, loadedView.bus()) ==
               ArmProgramStepStatus::kDataAbort);
        assert(thumbCpu.registers == before && thumbCpu.cpsr == 0x20U);
        thumbCpu.registers[kArmProgramCounter] = bases.code + 8U;
        const auto fetchBefore = thumbCpu.registers;
        assert(executeArmThumbProgramStep(target, thumbCpu, loadedView.bus()) ==
               ArmProgramStepStatus::kFetchOutOfRange);
        assert(thumbCpu.registers == fetchBefore);
    }

    // Exercise a loaded image's writable data bank through CPU instructions.
    // STR r0, [r1]; LDR r2, [r1].
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        loadedCode = {{0x00U, 0x00U, 0x81U, 0xE5U, 0x00U, 0x20U, 0x91U, 0xE5U}};
        ArmCpuState transferCpu{};
        transferCpu.registers[kArmProgramCounter] = bases.code;
        transferCpu.registers[0] = 0x76543210U;
        transferCpu.registers[1] = bases.data + 4U;
        const auto transfer = runArmA32Program(target, transferCpu, loadedView.bus(), 2U);
        assert(transfer.status == ArmProgramRunStatus::kStepLimitReached);
        assert(transfer.completedSteps == 2U);
        assert(transferCpu.registers[2] == 0x76543210U);
        assert(transferCpu.registers[kArmProgramCounter] == bases.code + 8U);
        assert(loadedView.bus().read32(bases.data + 4U, word) && word == 0x76543210U);

        // A CPU store into the read-only bank must fail without changing it.
        transferCpu.registers[kArmProgramCounter] = bases.code;
        transferCpu.registers[1] = bases.readOnly;
        const auto before = transferCpu.registers;
        std::uint32_t readOnlyBefore = 0U;
        assert(loadedView.bus().read32(bases.readOnly, readOnlyBefore));
        const auto readOnlyFault = executeArmA32ProgramStep(target, transferCpu, loadedView.bus());
        assert(readOnlyFault.status == ArmProgramStepStatus::kDataAbort);
        assert(transferCpu.registers == before);
        assert(loadedView.bus().read32(bases.readOnly, word) && word == readOnlyBefore);
    }

    // Retry a faulting load after repairing its address, without replaying MOV.
    loadedCode = {{0x2AU, 0x00U, 0xA0U, 0xE3U, 0x00U, 0x20U, 0x91U, 0xE5U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState retryCpu{};
        retryCpu.registers[kArmProgramCounter] = bases.code;
        retryCpu.registers[1] = 0x00300000U;
        retryCpu.registers[2] = 0x11223344U;
        const auto stopped = runArmA32Program(target, retryCpu, loadedView.bus(), 2U);
        assert(stopped.status == ArmProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 1U);
        assert(stopped.lastStep.status == ArmProgramStepStatus::kDataAbort);
        assert(retryCpu.registers[kArmProgramCounter] == bases.code + 4U);
        assert(retryCpu.registers[0] == 42U && retryCpu.registers[2] == 0x11223344U);
        retryCpu.registers[1] = bases.data;
        std::uint32_t expectedData = 0U;
        assert(loadedView.bus().read32(bases.data, expectedData));
        const auto resumed = runArmA32Program(target, retryCpu, loadedView.bus(), 1U);
        assert(resumed.status == ArmProgramRunStatus::kStepLimitReached);
        assert(resumed.completedSteps == 1U);
        assert(retryCpu.registers[0] == 42U && retryCpu.registers[2] == expectedData);
        assert(retryCpu.registers[kArmProgramCounter] == bases.code + 8U);
    }

    // Retry a Thumb load after a data abort, preserving the instruction address.
    loadedCode = {{0x08U, 0x68U, 0U, 0U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = 0x12345678U;
        cpu.registers[1] = 0x00300000U;
        const auto before = cpu.registers;
        assert(executeArmThumbProgramStep(target, cpu, loadedView.bus()) ==
               ArmProgramStepStatus::kDataAbort);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
        cpu.registers[1] = bases.data;
        std::uint32_t expected = 0U;
        assert(loadedView.bus().read32(bases.data, expected));
        assert(executeArmThumbProgramStep(target, cpu, loadedView.bus()) ==
               ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[0] == expected);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 2U);
        assert(cpu.cpsr == 0x20U);
    }

    // Recover from an out-of-range Thumb instruction fetch by restoring PC.
    loadedCode = {{0x2AU, 0x20U, 0U, 0U, 0U, 0U, 0U, 0U}}; // MOVS r0, #42
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code + 8U;
        cpu.registers[0] = 0x12345678U;
        const auto before = cpu.registers;
        assert(executeArmThumbProgramStep(target, cpu, loadedView.bus()) ==
               ArmProgramStepStatus::kFetchOutOfRange);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
        cpu.registers[kArmProgramCounter] = bases.code;
        assert(executeArmThumbProgramStep(target, cpu, loadedView.bus()) ==
               ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[0] == 42U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 2U);
        assert((cpu.cpsr & 0x20U) != 0U);
    }

    // Retry an A32 instruction fetch after correcting the program counter.
    loadedCode = {{0x2AU, 0x00U, 0xA0U, 0xE3U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.registers[kArmProgramCounter] = bases.code + 8U;
        cpu.registers[0] = 0x12345678U;
        const auto before = cpu.registers;
        const auto fault = executeArmA32ProgramStep(target, cpu, loadedView.bus());
        assert(fault.status == ArmProgramStepStatus::kFetchOutOfRange);
        assert(cpu.registers == before && cpu.cpsr == 0U);
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto resumed = executeArmA32ProgramStep(target, cpu, loadedView.bus());
        assert(resumed.status == ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[0] == 42U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
    }

    // Run a bounded Thumb sequence, then stop at an unsupported fetch.
    loadedCode = {{0x2AU, 0x20U, 0x01U, 0x30U, 0U, 0U, 0U, 0U}}; // MOVS r0,#42; ADDS r0,#1
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto initial = cpu.registers;
        const auto invalid = runArmThumbProgram(target, cpu, loadedView.bus(), 0U);
        assert(invalid.status == ArmProgramRunStatus::kInvalidStepLimit);
        assert(!invalid.hasLastStep && invalid.completedSteps == 0U);
        assert(cpu.registers == initial);
        const auto first = runArmThumbProgram(target, cpu, loadedView.bus(), 2U);
        assert(first.status == ArmProgramRunStatus::kStepLimitReached);
        assert(first.completedSteps == 2U && first.hasLastStep);
        assert(first.lastStep == ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[0] == 43U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
        cpu.registers[kArmProgramCounter] = bases.code + 8U;
        const auto stopped = runArmThumbProgram(target, cpu, loadedView.bus(), 1U);
        assert(stopped.status == ArmProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 0U && stopped.hasLastStep);
        assert(stopped.lastStep == ArmProgramStepStatus::kFetchOutOfRange);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
    }

    // A self-branch must stop at the requested budget, not hang.
    loadedCode = {{0xFEU, 0xE7U, 0U, 0U, 0U, 0U, 0U, 0U}}; // B .
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto before = cpu.registers;
        const auto run = runArmThumbProgram(target, cpu, loadedView.bus(), 64U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 64U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kExecuted);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
        const auto invalid = runArmThumbProgram(
                target, cpu, loadedView.bus(), kArmMaximumProgramSteps + 1U);
        assert(invalid.status == ArmProgramRunStatus::kInvalidStepLimit);
        assert(!invalid.hasLastStep && invalid.completedSteps == 0U);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
    }

    // Thumb countdown: MOVS r0,#3; SUBS r0,#1; BNE back to SUBS.
    loadedCode = {{0x03U, 0x20U, 0x01U, 0x38U, 0xFDU, 0xD1U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto run = runArmThumbProgram(target, cpu, loadedView.bus(), 7U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 7U && run.hasLastStep);
        assert(cpu.registers[0] == 0U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 6U);
        assert((cpu.cpsr & 0x40000000U) != 0U);
    }

    // Thumb BX switches to A32; resume using the A32 runner.
    loadedCode = {{0x00U, 0x47U, 0x00U, 0x00U, 0x2AU, 0x10U, 0xA0U, 0xE3U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = bases.code + 4U;
        const auto thumb = runArmThumbProgram(target, cpu, loadedView.bus(), 1U);
        assert(thumb.status == ArmProgramRunStatus::kStepLimitReached);
        assert(thumb.completedSteps == 1U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
        assert((cpu.cpsr & 0x20U) == 0U);
        const auto arm = runArmA32Program(target, cpu, loadedView.bus(), 1U);
        assert(arm.status == ArmProgramRunStatus::kStepLimitReached);
        assert(arm.completedSteps == 1U && cpu.registers[1] == 42U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
    }

    // A single budget spans a Thumb BX and the following A32 instruction.
    loadedCode = {{0x00U, 0x47U, 0x00U, 0x00U, 0x2AU, 0x10U, 0xA0U, 0xE3U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = bases.code + 4U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[1] == 42U && cpu.registers[kArmProgramCounter] == bases.code + 8U);
        assert((cpu.cpsr & 0x20U) == 0U);
        const auto invalid = runArmInterworkingProgram(target, cpu, loadedView.bus(), 0U);
        assert(invalid.status == ArmProgramRunStatus::kInvalidStepLimit && !invalid.hasLastStep);
    }

    // A32 BX enters Thumb within the same bounded execution budget.
    loadedCode = {{0x10U, 0xFFU, 0x2FU, 0xE1U, 0x2AU, 0x21U, 0x00U, 0x00U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = (bases.code + 4U) | 1U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U && run.lastStep == ArmProgramStepStatus::kExecuted);
        assert(cpu.registers[1] == 42U && cpu.registers[kArmProgramCounter] == bases.code + 6U);
        assert((cpu.cpsr & 0x20U) != 0U);
    }

    // A rejected Thumb instruction stops the mixed runner without advancing PC.
    loadedCode = {{0x2AU, 0x21U, 0x00U, 0xDEU, 0x00U, 0x00U, 0x00U, 0x00U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 4U);
        assert(run.status == ArmProgramRunStatus::kStoppedOnError);
        assert(run.completedSteps == 1U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kUnsupportedInstruction);
        assert(cpu.registers[1] == 42U && cpu.registers[kArmProgramCounter] == bases.code + 2U);
        assert((cpu.cpsr & 0x20U) != 0U);
        const auto excessive = runArmInterworkingProgram(target, cpu, loadedView.bus(), kArmMaximumProgramSteps + 1U);
        assert(excessive.status == ArmProgramRunStatus::kInvalidStepLimit && !excessive.hasLastStep);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 2U);
    }

    // A mixed run must report an A32 fetch failure after a successful Thumb BX.
    loadedCode = {{0x00U, 0x47U, 0U, 0U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = bases.code + 8U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 3U);
        assert(run.status == ArmProgramRunStatus::kStoppedOnError);
        assert(run.completedSteps == 1U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kFetchOutOfRange);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
        assert((cpu.cpsr & 0x20U) == 0U);
    }

    // A skipped conditional A32 instruction still consumes one mixed-run step.
    loadedCode = {{0x00U, 0x47U, 0U, 0U, 0x2AU, 0x10U, 0xA0U, 0x03U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U; // Thumb, Z clear
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = bases.code + 4U;
        cpu.registers[1] = 7U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kConditionFailed);
        assert(cpu.registers[1] == 7U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
        assert((cpu.cpsr & 0x20U) == 0U);
    }

    // A failed Thumb BNE condition consumes a step and falls through.
    loadedCode = {{0x00U, 0x20U, 0xFEU, 0xD1U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kConditionFailed);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
        assert((cpu.cpsr & 0x40000020U) == 0x40000020U);
    }

    // A Thumb LDR from unmapped memory must stop without changing its destination.
    loadedCode = {{0x08U, 0x68U, 0U, 0U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[0] = 123U;
        cpu.registers[1] = 0U;
        const auto before = cpu.registers;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStoppedOnError);
        assert(run.completedSteps == 0U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kDataAbort);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
    }

    // A failed Thumb PUSH must not update SP or any CPU register.
    loadedCode = {{0x03U, 0xB4U, 0U, 0U, 0U, 0U, 0U, 0U}}; // PUSH {r0,r1}
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[13] = 8U;
        cpu.registers[0] = 11U;
        cpu.registers[1] = 22U;
        const auto before = cpu.registers;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 1U);
        assert(run.status == ArmProgramRunStatus::kStoppedOnError);
        assert(run.completedSteps == 0U && run.hasLastStep);
        assert(run.lastStep == ArmProgramStepStatus::kDataAbort);
        assert(cpu.registers == before && cpu.cpsr == 0x20U);
    }

    // Thumb PUSH/POP round trip through the mapped data region.
    loadedCode = {{0x03U, 0xB4U, 0x0CU, 0xBCU, 0U, 0U, 0U, 0U}}; // PUSH {r0,r1}; POP {r2,r3}
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[13] = bases.data + 8U;
        cpu.registers[0] = 0x12345678U;
        cpu.registers[1] = 0xABCDEF01U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U);
        assert(cpu.registers[2] == 0x12345678U && cpu.registers[3] == 0xABCDEF01U);
        assert(cpu.registers[13] == bases.data + 8U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
        assert((cpu.cpsr & 0x20U) != 0U);
    }

    // POP {pc} can return from Thumb to A32 using a word on the stack.
    loadedCode = {{0x00U, 0xBDU, 0U, 0U, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        assert(loadedView.bus().write32(bases.data, bases.code + 4U));
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[13] = bases.data;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 1U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 1U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 4U);
        assert(cpu.registers[13] == bases.data + 4U);
        assert((cpu.cpsr & 0x20U) == 0U);
    }

    // Thumb PUSH {lr}; POP {pc} preserves Thumb state for an odd return address.
    loadedCode = {{0x00U, 0xB5U, 0x00U, 0xBDU, 0U, 0U, 0U, 0U}};
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        ArmCpuState cpu{};
        cpu.cpsr = 0x20U;
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[13] = bases.data + 4U;
        cpu.registers[14] = (bases.code + 6U) | 1U;
        const auto run = runArmInterworkingProgram(target, cpu, loadedView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 6U);
        assert(cpu.registers[13] == bases.data + 4U);
        assert((cpu.cpsr & 0x20U) != 0U);
    }

    // A partially aliased host bank must be rejected by the bridge.
    ThreeDsxSegmentBuffers partialAlias = buffers;
    partialAlias.readOnly = code.data() + 2U;
    ThreeDsxArmMemoryView partialRejected(info, partialAlias, bases);
    assert(!partialRejected.valid());

    // A page-rounded segment extending beyond 32-bit space is invalid.
    ThreeDsxInfo oversized = info;
    oversized.dataSize = 0x1001U;
    ThreeDsxSegmentBases overflowBases = bases;
    overflowBases.data = 0xFFFFF000U;
    // Capacity is checked first, so provide sufficient backing storage.
    std::vector<std::uint8_t> largeData(
            static_cast<std::size_t>(oversized.dataSize) + oversized.bssSize);
    ThreeDsxSegmentBuffers largeBuffers = buffers;
    largeBuffers.data = largeData.data();
    largeBuffers.dataCapacity = largeData.size();
    ThreeDsxArmMemoryView overflowRejected(oversized, largeBuffers, overflowBases);
    assert(!overflowRejected.valid());

    // Observable synthetic homebrew output: MOV r0,#42; STR r0,[r1].
    // This writes a result to guest RAM, not to a real 3DS display.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        loadedCode = {{0x2AU, 0x00U, 0xA0U, 0xE3U, 0x00U, 0x00U, 0x81U, 0xE5U}};
        assert(loadedView.bus().write32(bases.data, 0U));
        ArmCpuState cpu{};
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[1] = bases.data;
        const auto first = runArmInterworkingProgram(target, cpu, loadedView.bus(), 1U);
        assert(first.status == ArmProgramRunStatus::kStepLimitReached);
        assert(first.completedSteps == 1U);
        assert(loadedView.bus().read32(bases.data, word) && word == 0U);
        const auto second = runArmInterworkingProgram(target, cpu, loadedView.bus(), 1U);
        assert(second.status == ArmProgramRunStatus::kStepLimitReached);
        assert(second.completedSteps == 1U);
        assert(loadedView.bus().read32(bases.data, word) && word == 42U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
    }

    // Load a synthetic 3DSX program from file, then observe its guest RAM output.
    // This is not a GPU or display test.
    auto outputFile = makeExecutableImage();
    put32(outputFile, 60U, 0xE5810000U); // STR r0, [r1]
    std::array<std::uint8_t, 8U> outputCode{};
    std::array<std::uint8_t, 4U> outputRo{};
    std::array<std::uint8_t, 8U> outputData{};
    const ThreeDsxSegmentBuffers outputBuffers{
        outputCode.data(), outputCode.size(), outputRo.data(), outputRo.size(),
        outputData.data(), outputData.size()
    };
    ThreeDsxInfo outputInfo{};
    assert(loadThreeDsxSegments(outputFile.data(), outputFile.size(), outputBuffers,
                               &outputInfo) == ThreeDsxLoadStatus::kLoaded);
    assert(applyThreeDsxRelocations(outputFile.data(), outputFile.size(), outputBuffers,
                                    bases) == ThreeDsxRelocationStatus::kApplied);
    ThreeDsxArmMemoryView outputView(outputInfo, outputBuffers, bases);
    assert(outputView.valid());
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        assert(outputView.bus().write32(bases.data, 0U));
        ArmCpuState cpu{};
        cpu.registers[kArmProgramCounter] = bases.code;
        cpu.registers[1] = bases.data;
        const auto run = runArmInterworkingProgram(target, cpu, outputView.bus(), 2U);
        assert(run.status == ArmProgramRunStatus::kStepLimitReached);
        assert(run.completedSteps == 2U);
        assert(outputView.bus().read32(bases.data, word) && word == 42U);
        assert(cpu.registers[kArmProgramCounter] == bases.code + 8U);
    }

    std::cout << "3DSX ARM memory bridge tests passed\n";
    return 0;
}
