#include "cxi_arm_run.h"
#include "cxi_process_lifecycle.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    // One synthetic A32 MOV R0,R0 instruction; this is a CPU integration
    // fixture, not a commercial game or a complete 3DS launch.
    std::array<std::uint8_t, 4U> code{{0x00U, 0x00U, 0xA0U, 0xE1U}};
    CxiLoadedProcessImage image{};
    image.segments[0] = CxiLoadedSegment{0x00100000U, 4U, 0U};
    image.segments[1].imageOffsetBytes = 4U;
    image.segments[2].imageOffsetBytes = 4U;
    image.codeBytes = 4U;
    image.bssOffsetBytes = 4U;
    // Supply the validated synthetic plan required by the guest access policy.
    // The test image has one executable text page and a separate 4 KiB stack.
    image.processPlan.segments[0] = CxiCodeSegment{
        0x00100000U, 1U, 4U, 0x1000U};
    image.processPlan.stackSizeBytes = 0x1000U;
    image.processPlan.totalReservedBytes = 0x2000U;
    image.processPlan.expandedCodeBytes = 4U;
    image.hasProcessPlan = true;

    std::array<std::uint8_t, 0x1000U> stack{};
    CxiArmMemoryView memory(image, code.data(), code.size(),
                            stack.data(), stack.size(), 0x00200000U);
    assert(memory.valid());
    assert(memory.hasStack());
    assert(memory.stackTop() == 0x00201000U);

    ArmCpuState state{};
    const CxiArmRunResult run = runCxiArmEntry(
        image, memory, 0x00100000U, ArmInstructionSetState::kA32, state, 1U);
    assert(run.contextStatus == CxiArmProcessContextStatus::kReady);
    assert(run.ran && run.stackInitialized);
    assert(run.execution.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(run.execution.completedSteps == 1U);
    assert(state.registers[0U] == 0U);
    assert(state.registers[kArmProgramCounter] == 0x00100004U);
    assert(state.registers[kArmStackPointer] == 0x00201000U);

    // The validated CPU/stack context can enter the host-side lifecycle.
    CxiArmProcessContext context{};
    assert(initializeCxiArmProcessContext(
        image, memory, 0x00100000U, ArmInstructionSetState::kA32, context) ==
        CxiArmProcessContextStatus::kReady);
    assert(context.cpu.registers[kArmProgramCounter] == 0x00100000U);
    assert(context.cpu.registers[kArmStackPointer] == 0x00201000U);
    assert(context.cpu.cpsr == 0x10U);
    assert(!memory.bus().write32(0x00100000U, 0U));
    assert(memory.bus().write32(0x00200FFCU, 0x53544143U));
    std::uint32_t stackWord = 0U;
    assert(memory.bus().read32(0x00200FFCU, stackWord));
    assert(stackWord == 0x53544143U);
    CxiProcessControlBlock process{};
    assert(adoptCxiProcessContext(context, process) ==
           CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    assert(yieldCxiProcessForSvc(process, 1U) == CxiProcessLifecycleResult::kOk);
    assert(resumeCxiProcessAfterSvc(process) == CxiProcessLifecycleResult::kOk);
    assert(exitCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kExited);
    return 0;
}
