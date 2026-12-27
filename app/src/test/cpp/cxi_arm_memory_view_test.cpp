#include "cxi_arm_memory_view.h"
#include "arm_stack_init.h"
#include "cxi_arm_run.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 12> bytes{{1,2,3,4,5,6,7,8,0,0,0,0}};
    CxiLoadedProcessImage image{};
    image.segments[0] = {0x100000, 4, 0};
    image.segments[1] = {0x101000, 2, 4};
    image.segments[2] = {0x102000, 2, 6};
    image.codeBytes = 8;
    image.bssOffsetBytes = 8;
    image.bssBytes = 4;
    image.bssVirtualAddress = 0x102002;
    CxiArmMemoryView view(image, bytes.data(), bytes.size());
    assert(view.valid());
    std::uint8_t value = 0;
    assert(view.bus().read8(0x100000, value) && value == 1);
    // Instruction fetch is permitted only from the executable text segment.
    std::uint32_t fetchedInstruction = 0U;
    assert(view.bus().fetch32(0x100000U, fetchedInstruction));
    assert(fetchedInstruction == 0x04030201U);
    // A multi-byte access must remain inside one mapped segment; it cannot
    // spill from executable text into the unmapped gap after that segment.
    std::uint16_t boundaryHalfword = 0U;
    assert(!view.bus().fetch16(0x100003U, boundaryHalfword));
    assert(!view.bus().read16(0x100003U, boundaryHalfword));
    std::uint16_t fetchedHalfword = 0U;
    assert(!view.bus().fetch16(0x101000U, fetchedHalfword));
    assert(!view.bus().fetch32(0x102000U, fetchedInstruction));
    assert(!view.bus().write8(0x100000, 9));
    assert(!view.bus().write8(0x101000, 9));
    assert(view.bus().write8(0x102000, 9) && bytes[6] == 9);
    assert(view.bus().write8(0x102005, 7) && bytes[11] == 7);
    assert(!view.bus().write8(0x102006, 7));
    CxiArmMemoryView shortView(image, bytes.data(), 11);
    assert(!shortView.valid());
    std::array<std::uint8_t, 32> stack{};
    CxiArmMemoryView stackedView(image, bytes.data(), bytes.size(),
                                 stack.data(), stack.size(), 0x200000);
    assert(stackedView.valid() && stackedView.hasStack());
    assert(stackedView.stackTop() == 0x200020U);
    ArmCpuState state{};
    assert(initializeArmStack(state, stackedView.bus(), stackedView.stackTop()) ==
           ArmStackInitStatus::kReady);
    assert(state.registers[kArmStackPointer] == 0x200020U);
    assert(stackedView.bus().write32(0x20001CU, 0x53544143U));
    // Stack memory is writable but never an instruction source.
    std::uint32_t stackInstruction = 0U;
    assert(!stackedView.bus().fetch32(0x20001CU, stackInstruction));
    std::uint32_t stackWord = 0U;
    assert(stackedView.bus().read32(0x20001CU, stackWord) &&
           stackWord == 0x53544143U);
    CxiArmMemoryView overlappingStack(image, bytes.data(), bytes.size(),
                                      stack.data(), stack.size(), 0x100000);
    assert(!overlappingStack.valid());
    CxiArmMemoryView overflowingStack(image, bytes.data(), bytes.size(),
                                      stack.data(), stack.size(), 0xFFFFFFF0U);
    assert(!overflowingStack.valid());
    std::array<std::uint8_t, 24> misalignedStackSize{};
    CxiArmMemoryView invalidStackAlignment(image, bytes.data(), bytes.size(),
        misalignedStackSize.data(), misalignedStackSize.size(), 0x210000U);
    assert(!invalidStackAlignment.valid());

    // Exercise the actual bounded CXI entry path with a mapped stack.
    std::array<std::uint8_t, 4> code{{0x00U, 0x00U, 0xA0U, 0xE1U}}; // MOV R0,R0
    CxiLoadedProcessImage runnable{};
    runnable.segments[0] = {0x300000U, 4U, 0U};
    // Empty segments still carry the cumulative image offset expected by
    // CxiArmMemoryView's contiguous-layout validation.
    runnable.segments[1].imageOffsetBytes = 4U;
    runnable.segments[2].imageOffsetBytes = 4U;
    runnable.codeBytes = code.size();
    runnable.bssOffsetBytes = code.size();
    runnable.hasProcessPlan = true;
    runnable.processPlan.segments[0] = {0x300000U, 1U, 4U, 0x1000U};
    runnable.processPlan.stackSizeBytes = 32U;
    runnable.processPlan.totalReservedBytes = 0x1020U;
    std::array<std::uint8_t, 32> runStack{};
    CxiArmMemoryView runnableView(runnable, code.data(), code.size(),
                                  runStack.data(), runStack.size(), 0x400000U);
    assert(runnableView.valid());
    assert(runnableView.accessPolicy().valid());
    assert(runnableView.accessPolicy().allows(0x300000U, 4U, CxiGuestAccess::kExecute));
    assert(!runnableView.accessPolicy().allows(0x300000U, 1U, CxiGuestAccess::kWrite));
    assert(runnableView.accessPolicy().allows(0x40001CU, 4U, CxiGuestAccess::kWrite));
    CxiArmProcessContext processContext{};
    assert(initializeCxiArmProcessContext(runnable, runnableView, 0x300000U,
        ArmInstructionSetState::kA32, processContext) ==
        CxiArmProcessContextStatus::kReady);
    assert(processContext.ready);
    assert(processContext.cpu.registers[kArmProgramCounter] == 0x300000U);
    assert(processContext.cpu.registers[kArmStackPointer] == 0x400020U);
    ArmCpuState runState{};
    const auto runResult = runCxiArmEntry(runnable, runnableView, 0x300000U,
        ArmInstructionSetState::kA32, runState, 1U);
    assert(runResult.entryStatus == CxiArmEntryStatus::kReady);
    assert(runResult.contextStatus == CxiArmProcessContextStatus::kReady);
    assert(runResult.stackInitialized && runResult.ran);
    assert(runState.registers[kArmStackPointer] == 0x400020U);

    // A32 STR targeting executable TEXT must be denied by the process runner.
    std::array<std::uint8_t, 4> forbiddenStoreCode{{0x00U, 0x00U, 0x81U, 0xE5U}}; // STR R0,[R1]
    CxiLoadedProcessImage storeImage = runnable;
    std::array<std::uint8_t, 32> storeStack{};
    CxiArmMemoryView storeView(storeImage, forbiddenStoreCode.data(),
        forbiddenStoreCode.size(), storeStack.data(), storeStack.size(), 0x400000U);
    assert(storeView.valid() && storeView.accessPolicy().valid());
    ArmCpuState storeState{};
    storeState.registers[0] = 0xDEADBEEFU;
    storeState.registers[1] = 0x300000U;
    const auto deniedStore = runCxiArmEntry(storeImage, storeView, 0x300000U,
        ArmInstructionSetState::kA32, storeState, 1U);
    assert(deniedStore.contextStatus == CxiArmProcessContextStatus::kReady);
    assert(deniedStore.execution.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(deniedStore.execution.completedSteps == 0U);
    assert(deniedStore.execution.a32Status == ArmProgramStepStatus::kDataAbort);
    assert(deniedStore.execution.hasLastStep);
    assert(deniedStore.execution.lastInstructionSet == ArmInstructionSetState::kA32);
    assert(deniedStore.execution.pcBefore == 0x300000U);
    // Thumb STR to executable TEXT must also fault through the same CXI runner.
    std::array<std::uint8_t, 4> thumbForbiddenStore{{0x08U, 0x60U, 0xFEU, 0xE7U}};
    CxiArmMemoryView thumbStoreView(storeImage, thumbForbiddenStore.data(),
        thumbForbiddenStore.size(), storeStack.data(), storeStack.size(), 0x400000U);
    assert(thumbStoreView.valid() && thumbStoreView.accessPolicy().valid());
    ArmCpuState thumbStoreState{};
    thumbStoreState.registers[0] = 0xA5A5A5A5U;
    thumbStoreState.registers[1] = 0x300000U;
    const auto deniedThumbStore = runCxiArmEntry(storeImage, thumbStoreView,
        0x300000U, ArmInstructionSetState::kThumb, thumbStoreState, 1U);
    assert(deniedThumbStore.contextStatus == CxiArmProcessContextStatus::kReady);
    assert(deniedThumbStore.execution.status == ArmMixedProgramRunStatus::kStoppedOnError);
    assert(deniedThumbStore.execution.completedSteps == 0U);
    assert(deniedThumbStore.execution.thumbFetchStatus == ArmThumbFetchStatus::kReady);
    assert(deniedThumbStore.execution.thumbExecuteStatus == ArmThumbExecuteStatus::kDataAbort);

    // Thumb PUSH/POP must remain usable on the writable, non-executable stack.
    std::array<std::uint8_t, 4> thumbStackCode{{0x01U, 0xB4U, 0x01U, 0xBCU}};
    CxiArmMemoryView thumbStackView(runnable, thumbStackCode.data(),
        thumbStackCode.size(), storeStack.data(), storeStack.size(), 0x400000U);
    assert(thumbStackView.valid() && thumbStackView.accessPolicy().valid());
    CxiArmProcessContext thumbStackContext{};
    assert(initializeCxiArmProcessContext(runnable, thumbStackView,
        0x300000U, ArmInstructionSetState::kThumb, thumbStackContext) ==
        CxiArmProcessContextStatus::kReady);
    // Seed R0 after process initialization: runCxiArmEntry deliberately
    // creates a fresh CPU context and does not accept caller register seeds.
    thumbStackContext.cpu.registers[0] = 0x1234ABCDU;
    const auto thumbStackRun = runArmMixedProgram(CpuTarget::kArm11,
        thumbStackContext.cpu, thumbStackView.bus(), 2U,
        thumbStackView.accessPolicy());
    assert(thumbStackRun.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(thumbStackRun.completedSteps == 2U);
    assert(thumbStackContext.cpu.registers[0] == 0x1234ABCDU);
    assert(thumbStackContext.cpu.registers[kArmStackPointer] == 0x400020U);

    CxiArmMemoryView noStackView(runnable, code.data(), code.size());
    ArmCpuState noStackState{};
    const auto noStackResult = runCxiArmEntry(runnable, noStackView,
        0x300000U, ArmInstructionSetState::kA32, noStackState, 1U);
    assert(noStackResult.entryStatus == CxiArmEntryStatus::kReady);
    assert(noStackResult.contextStatus == CxiArmProcessContextStatus::kStackNotProvided);
    assert(noStackResult.stackStatus == ArmStackInitStatus::kNotProvided);
    assert(!noStackResult.stackInitialized && !noStackResult.ran);
    assert(noStackState.registers[kArmProgramCounter] == 0U);

    // The CXI process context can also enter the interrupt-aware bounded runner.
    CxiArmProcessContext interruptProcess{};
    ArmExceptionContext interruptExceptions{};
    const ArmInterruptLines quietLine{};
    const auto interruptRun = runCxiArmEntryWithInterrupts(
        runnable, runnableView, 0x300000U, ArmInstructionSetState::kA32,
        interruptProcess, interruptExceptions, &quietLine, 1U, 1U, 0x800000U);
    assert(interruptRun.contextStatus == CxiArmProcessContextStatus::kReady);
    assert(interruptProcess.ready);
    assert(interruptRun.execution.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(interruptRun.execution.completedCycles == 1U);
    assert(interruptRun.execution.executedInstructions == 1U);
    assert(interruptProcess.cpu.registers[kArmProgramCounter] == 0x300004U);

    // Interrupt execution must reject a PC outside the process executable map.
    ArmCpuState outOfPolicyCpu{};
    outOfPolicyCpu.registers[kArmProgramCounter] = 0x500000U;
    ArmExceptionContext outOfPolicyExceptions{};
    const auto deniedInterruptFetch = runArmWithInterrupts(
        CpuTarget::kArm11, outOfPolicyCpu, runnableView.bus(),
        outOfPolicyExceptions, &quietLine, 1U, 1U, 0x800000U, false,
        &runnableView.accessPolicy());
    assert(deniedInterruptFetch.status == ArmInterruptRunStatus::kStoppedOnError);
    assert(deniedInterruptFetch.completedCycles == 0U);
    assert(outOfPolicyCpu.registers[kArmProgramCounter] == 0x500000U);

    // Invalid budgets or missing line samples must not mutate a live context.
    CxiArmProcessContext preservedProcess{};
    preservedProcess.ready = true;
    preservedProcess.cpu.registers[0] = 0x12345678U;
    preservedProcess.cpu.registers[kArmProgramCounter] = 0x87654320U;
    const ArmCpuState preservedCpu = preservedProcess.cpu;
    const auto invalidInterruptRun = runCxiArmEntryWithInterrupts(
        runnable, runnableView, 0x300000U, ArmInstructionSetState::kA32,
        preservedProcess, interruptExceptions, nullptr, 0U, 1U, 0x800000U);
    assert(invalidInterruptRun.contextStatus ==
           CxiArmProcessContextStatus::kInvalidRunArguments);
    assert(invalidInterruptRun.execution.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(!preservedProcess.ready || preservedProcess.cpu.registers[0] == 0x12345678U);
    assert(preservedProcess.cpu.registers == preservedCpu.registers);
    assert(preservedProcess.cpu.cpsr == preservedCpu.cpsr);

    const auto invalidBudgetRun = runCxiArmEntryWithInterrupts(
        runnable, runnableView, 0x300000U, ArmInstructionSetState::kA32,
        preservedProcess, interruptExceptions, &quietLine, 1U, 0U, 0x800000U);
    assert(invalidBudgetRun.contextStatus ==
           CxiArmProcessContextStatus::kInvalidRunArguments);
    assert(preservedProcess.cpu.registers == preservedCpu.registers);
    image.segments[1].virtualAddress = 0x100000;
    CxiArmMemoryView overlap(image, bytes.data(), bytes.size());
    assert(!overlap.valid());
    return 0;
}
