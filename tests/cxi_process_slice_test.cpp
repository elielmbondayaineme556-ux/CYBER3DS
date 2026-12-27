#include "../app/src/main/cpp/cxi_process_step.h"
#include <cassert>

static bool handleSvc(const cyber3ds::ArmSvcRequest& request,
                      std::uint32_t& result, void* data) {
    if (request.immediate != 1U) return false;
    ++*static_cast<int*>(data);
    result = 42U;
    return true;
}

int main() {
    using namespace cyber3ds;
    CxiLoadedProcessImage image{};
    CxiArmMemoryView memory(image, nullptr, 0);
    CxiProcessControlBlock process{};
    ArmExceptionContext exceptions{};
    ArmInterruptLines lines[1]{};
    auto result = runCxiProcessSlice(process, memory, exceptions, lines, 1, 1, 0);
    assert(result.status == CxiProcessRunStatus::kInvalidState);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kEmpty);
    process.context.ready = true;
    assert(adoptCxiProcessContext(process.context, process) == CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    result = runCxiProcessSlice(process, memory, exceptions, lines, 1, 1, 0);
    assert(result.status == CxiProcessRunStatus::kInvalidArguments);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.completedCycles == 0);
    assert(process.lifecycle.dispatchedServices == 0);

    // Synthetic A32 program: MOV r0,#1; SVC #1; MOV r1,#2.
    CxiLoadedProcessImage program{};
    program.segments[0] = {0x1000U, 12U, 0U};
    program.codeBytes = program.bssOffsetBytes = 12U;
    program.segments[1].imageOffsetBytes = 12U;
    program.segments[2].imageOffsetBytes = 12U;
    program.hasProcessPlan = true;
    program.processPlan.segments[0] = {0x1000U, 0x1000U, 12U, 0x1000U};
    program.processPlan.stackSizeBytes = 0x1000U;
    std::uint8_t code[] = {1,0,0xA0,0xE3, 1,0,0,0xEF, 2,0x10,0xA0,0xE3};
    std::uint8_t stack[0x1000]{};
    CxiArmMemoryView mapped(program, code, sizeof(code), stack, sizeof(stack), 0x8000U);
    assert(mapped.valid() && mapped.accessPolicy().valid());
    CxiArmProcessContext context{};
    assert(initializeCxiArmProcessContext(program, mapped, 0x1000U,
        ArmInstructionSetState::kA32, context) == CxiArmProcessContextStatus::kReady);
    CxiProcessControlBlock active{};
    ArmExceptionContext banks{};
    ArmInterruptLines quiet[4]{};
    assert(adoptCxiProcessContext(context, active) == CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(active) == CxiProcessLifecycleResult::kOk);
    // End-to-end synthetic SVC ExitProcess: no host handler is needed.
    {
        std::uint8_t exitCode[] = {3,0,0,0xEF, 2,0x10,0xA0,0xE3, 0,0,0,0};
        std::uint8_t exitStack[0x1000]{};
        CxiArmMemoryView exitMemory(program, exitCode, sizeof(exitCode),
                                   exitStack, sizeof(exitStack), 0x8000U);
        CxiArmProcessContext exitContext{};
        assert(exitMemory.valid());
        assert(initializeCxiArmProcessContext(program, exitMemory, 0x1000U,
            ArmInstructionSetState::kA32, exitContext) == CxiArmProcessContextStatus::kReady);
        CxiProcessControlBlock exiting{};
        ArmExceptionContext exitBanks{};
        assert(adoptCxiProcessContext(exitContext, exiting) == CxiProcessLifecycleResult::kOk);
        assert(startCxiProcess(exiting) == CxiProcessLifecycleResult::kOk);
        auto exitStep = stepCxiProcess(exiting, exitMemory, exitBanks, quiet, 4, 4, 0,
                                       nullptr, nullptr);
        assert(exitStep.run.status == CxiProcessRunStatus::kYieldedForSvc);
        assert(exitStep.dispatchAttempted && exitStep.dispatch == CxiSvcDispatchStatus::kOk);
        assert(exiting.lifecycle.state == CxiProcessLifecycleState::kExited);
        assert(exiting.lifecycle.dispatchedServices == 1U);
        assert(exiting.context.cpu.registers[1] == 0U);
        auto afterExit = stepCxiProcess(exiting, exitMemory, exitBanks, quiet, 4, 1, 0,
                                        nullptr, nullptr);
        assert(afterExit.run.status == CxiProcessRunStatus::kInvalidState);
        assert(!afterExit.dispatchAttempted);
        assert(exiting.lifecycle.dispatchedServices == 1U);
    }
    // An unhandled service must leave the process yielded, not execute past SVC.
    {
        int calls = 0;
        auto pending = active;
        auto pendingBanks = banks;
        auto pendingStep = stepCxiProcess(pending, mapped, pendingBanks, quiet, 4, 4, 0,
                                          nullptr, nullptr);
        assert(pendingStep.run.status == CxiProcessRunStatus::kYieldedForSvc);
        assert(pendingStep.dispatchAttempted && pendingStep.dispatch == CxiSvcDispatchStatus::kNoHandler);
        assert(pending.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
        assert(pending.lifecycle.dispatchedServices == 0U);
        assert(pending.context.cpu.registers[1] == 0U);
        auto blocked = stepCxiProcess(pending, mapped, pendingBanks, quiet, 4, 1, 0,
                                      handleSvc, &calls);
        assert(blocked.run.status == CxiProcessRunStatus::kInvalidState);
        assert(!blocked.dispatchAttempted && calls == 0);
        // The original yielded request can be dispatched explicitly once a handler exists.
        assert(dispatchCxiSvc(pending, pendingBanks, pendingStep.run, handleSvc, &calls) ==
               CxiSvcDispatchStatus::kOk);
        assert(calls == 1 && pending.context.cpu.registers[0] == 42U);
        assert(pending.lifecycle.state == CxiProcessLifecycleState::kRunning);
        assert(pending.lifecycle.dispatchedServices == 1U);
        auto resumed = stepCxiProcess(pending, mapped, pendingBanks, quiet, 4, 1, 0,
                                     handleSvc, &calls);
        assert(resumed.run.status == CxiProcessRunStatus::kBudgetReached);
        assert(!resumed.dispatchAttempted && calls == 1);
        assert(pending.context.cpu.registers[1] == 2U);
        calls = 0;
    }
    // Exercise the integrated step on a separate process and memory image.
    auto stepped = active;
    auto stepBanks = banks;
    int calls = 0;
    auto step = stepCxiProcess(stepped, mapped, stepBanks, quiet, 4, 4, 0,
                               handleSvc, &calls);
    assert(step.run.status == CxiProcessRunStatus::kYieldedForSvc);
    assert(step.dispatchAttempted && step.dispatch == CxiSvcDispatchStatus::kOk);
    assert(calls == 1 && stepped.context.cpu.registers[0] == 42U);
    assert(stepped.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(stepped.lifecycle.dispatchedServices == 1U);
    step = stepCxiProcess(stepped, mapped, stepBanks, quiet, 4, 1, 0,
                          handleSvc, &calls);
    assert(step.run.status == CxiProcessRunStatus::kBudgetReached);
    assert(!step.dispatchAttempted && calls == 1);
    assert(stepped.context.cpu.registers[1] == 2U);
    // Invalid budgets must not advance the running process.
    const auto before = active.context.cpu;
    assert(runCxiProcessSlice(active, mapped, banks, quiet, 4, 0, 0).status ==
           CxiProcessRunStatus::kInvalidArguments);
    assert(runCxiProcessSlice(active, mapped, banks, quiet, 1, 2, 0).status ==
           CxiProcessRunStatus::kInvalidArguments);
    assert(active.lifecycle.completedCycles == 0U);
    assert(active.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(active.context.cpu.cpsr == before.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(active.context.cpu.registers[i] == before.registers[i]);
    // Reject a cycle budget that would overflow the lifecycle counter.
    active.lifecycle.completedCycles = UINT32_MAX;
    assert(runCxiProcessSlice(active, mapped, banks, quiet, 4, 1, 0).status ==
           CxiProcessRunStatus::kInvalidArguments);
    assert(active.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(active.lifecycle.completedCycles == UINT32_MAX);
    assert(active.lifecycle.dispatchedServices == 0U);
    assert(active.context.cpu.cpsr == before.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(active.context.cpu.registers[i] == before.registers[i]);
    active.lifecycle.completedCycles = 0U;
    auto slice = runCxiProcessSlice(active, mapped, banks, quiet, 4, 4, 0);
    assert(slice.status == CxiProcessRunStatus::kYieldedForSvc);
    assert(active.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(active.lifecycle.completedCycles == 2U);
    assert(slice.execution.lastSvcRequest.immediate == 1U);
    assert(runCxiProcessSlice(active, mapped, banks, quiet, 4, 1, 0).status ==
           CxiProcessRunStatus::kInvalidState);
    // A full service counter must reject resumption without changing CPU state.
    const auto yieldedCpu = active.context.cpu;
    active.lifecycle.dispatchedServices = UINT32_MAX;
    assert(completeCxiSvc(active, banks, slice.execution.lastSvcRequest, 42U) ==
           CxiSvcResumeStatus::kInvalidState);
    assert(active.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(active.lifecycle.dispatchedServices == UINT32_MAX);
    assert(active.lifecycle.completedCycles == 2U);
    assert(active.context.cpu.cpsr == yieldedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(active.context.cpu.registers[i] == yieldedCpu.registers[i]);
    active.lifecycle.dispatchedServices = 0U;
    assert(completeCxiSvc(active, banks, slice.execution.lastSvcRequest, 42U) ==
           CxiSvcResumeStatus::kOk);
    assert(active.context.cpu.registers[0] == 42U);
    auto next = runCxiProcessSlice(active, mapped, banks, quiet, 4, 1, 0);
    assert(next.status == CxiProcessRunStatus::kBudgetReached);
    assert(active.context.cpu.registers[1] == 2U);
    assert(active.lifecycle.completedCycles == 3U);
    assert(active.lifecycle.dispatchedServices == 1U);
    // Faulted processes cannot be scheduled again either.
    auto faulted = active;
    assert(faultCxiProcess(faulted) == CxiProcessLifecycleResult::kOk);
    const auto faultedCpu = faulted.context.cpu;
    assert(runCxiProcessSlice(faulted, mapped, banks, quiet, 4, 1, 0).status ==
           CxiProcessRunStatus::kInvalidState);
    assert(faulted.lifecycle.state == CxiProcessLifecycleState::kFaulted);
    assert(faulted.lifecycle.completedCycles == 3U);
    assert(faulted.lifecycle.dispatchedServices == 1U);
    assert(faulted.context.cpu.cpsr == faultedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(faulted.context.cpu.registers[i] == faultedCpu.registers[i]);
    // A terminated process must never execute another slice.
    assert(exitCxiProcess(active) == CxiProcessLifecycleResult::kOk);
    const auto exitedCpu = active.context.cpu;
    assert(runCxiProcessSlice(active, mapped, banks, quiet, 4, 1, 0).status ==
           CxiProcessRunStatus::kInvalidState);
    assert(active.lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(active.lifecycle.completedCycles == 3U);
    assert(active.lifecycle.dispatchedServices == 1U);
    assert(active.context.cpu.cpsr == exitedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(active.context.cpu.registers[i] == exitedCpu.registers[i]);
}
