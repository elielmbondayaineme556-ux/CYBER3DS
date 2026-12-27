// Host regression test for the SVC dispatch adapter.
#include "cxi_svc_dispatch.h"
#include <cassert>

using namespace cyber3ds;

static bool handler(const ArmSvcRequest& request, std::uint32_t& result, void* data) {
    ++*static_cast<int*>(data);
    result = request.arguments[0] + 1U;
    return true;
}

static bool decline(const ArmSvcRequest&, std::uint32_t&, void* data) {
    ++*static_cast<int*>(data);
    return false;
}

int main() {
    CxiProcessControlBlock process{};
    ArmExceptionContext exceptions{};
    CxiProcessRunResult run{};
    int calls = 0;
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRun);
    assert(calls == 0);

    run.status = CxiProcessRunStatus::kYieldedForSvc;
    run.execution.status = ArmInterruptRunStatus::kSoftwareInterrupt;
    run.execution.svcCaptureStatus = ArmSvcCaptureStatus::kOk;
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidState);
    assert(calls == 0);

    process.context.ready = true;
    process.lifecycle.state = CxiProcessLifecycleState::kYieldedForSvc;
    process.context.cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    process.context.cpu.registers[14] = 0x1000U;
    process.context.cpu.registers[0] = 41U;
    assert(captureArmSvcRequest(process.context.cpu, 1U, run.execution.lastSvcRequest)
           == ArmSvcCaptureStatus::kOk);
    assert(dispatchCxiSvc(process, exceptions, run, nullptr, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    // A valid supervisor exception return to user mode.
    const auto slot = exceptionBankIndex(static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor));
    assert(slot >= 0);
    // An invalid saved processor mode must not reach the host handler.
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0U;
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0x10U;
    assert(dispatchCxiSvc(process, exceptions, run, nullptr, &calls) ==
           CxiSvcDispatchStatus::kNoHandler);
    assert(calls == 0);
    // A saturated service counter must not wrap or call the handler.
    process.lifecycle.dispatchedServices = UINT32_MAX;
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidState);
    assert(calls == 0);
    assert(process.lifecycle.dispatchedServices == UINT32_MAX);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    process.lifecycle.dispatchedServices = 0U;
    // Reject a stale request before invoking a side-effecting handler.
    auto stale = run;
    stale.execution.lastSvcRequest.arguments[0] ^= 1U;
    assert(dispatchCxiSvc(process, exceptions, stale, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    assert(process.context.cpu.registers[0] == 41U);
    // A stale return address must not reach the handler either.
    auto wrongReturn = run;
    wrongReturn.execution.lastSvcRequest.returnAddress ^= 4U;
    assert(dispatchCxiSvc(process, exceptions, wrongReturn, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    assert(process.context.cpu.registers[0] == 41U);
    // An unsuccessful SVC capture must not invoke the handler.
    auto failedCapture = run;
    failedCapture.execution.svcCaptureStatus = ArmSvcCaptureStatus::kNotInSupervisorMode;
    assert(dispatchCxiSvc(process, exceptions, failedCapture, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRun);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    assert(process.context.cpu.registers[0] == 41U);
    // A cycle-budget stop is not a service yield.
    auto budget = run;
    budget.status = CxiProcessRunStatus::kBudgetReached;
    assert(dispatchCxiSvc(process, exceptions, budget, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRun);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    // An ARM return to a halfword-only address must be rejected before dispatch.
    auto misaligned = run;
    process.context.cpu.registers[14] = 0x1002U;
    misaligned.execution.lastSvcRequest.returnAddress = 0x1002U;
    assert(dispatchCxiSvc(process, exceptions, misaligned, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(calls == 0);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    process.context.cpu.registers[14] = 0x1000U;
    // A declined service must leave the yielded process unchanged.
    assert(dispatchCxiSvc(process, exceptions, run, decline, &calls) ==
           CxiSvcDispatchStatus::kUnhandled);
    assert(calls == 1);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    assert(process.context.cpu.registers[0] == 41U);
    calls = 0;
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kOk);
    assert(calls == 1);
    assert(process.context.cpu.registers[0] == 42U);
    assert(process.context.cpu.registers[15] == 0x1000U);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.dispatchedServices == 1U);
    assert(dispatchCxiSvc(process, exceptions, run, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidState);
    assert(calls == 1);
    // Thumb exception returns may be halfword-aligned (unlike ARM returns).
    process.lifecycle.state = CxiProcessLifecycleState::kYieldedForSvc;
    process.context.cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    process.context.cpu.registers[14] = 0x1002U;
    process.context.cpu.registers[0] = 7U;
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0x30U;
    auto thumb = run;
    assert(captureArmSvcRequest(process.context.cpu, 1U, thumb.execution.lastSvcRequest)
           == ArmSvcCaptureStatus::kOk);
    assert(dispatchCxiSvc(process, exceptions, thumb, handler, &calls) ==
           CxiSvcDispatchStatus::kOk);
    assert(calls == 2);
    assert(process.context.cpu.registers[0] == 8U);
    assert(process.context.cpu.registers[15] == 0x1002U);
    assert((process.context.cpu.cpsr & 0x20U) != 0U);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.dispatchedServices == 2U);
    // ExitProcess must terminate without returning to the guest.
    process.lifecycle.state = CxiProcessLifecycleState::kYieldedForSvc;
    process.context.cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    process.context.cpu.registers[14] = 0x1000U;
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0x10U;
    auto exiting = run;
    assert(captureArmSvcRequest(process.context.cpu, 0x03U, exiting.execution.lastSvcRequest)
           == ArmSvcCaptureStatus::kOk);
    const auto oldCount = process.lifecycle.dispatchedServices;
    const auto oldPc = process.context.cpu.registers[15];
    assert(dispatchCxiExitProcess(process, exceptions, exiting) == CxiSvcDispatchStatus::kOk);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(process.lifecycle.dispatchedServices == oldCount + 1U);
    assert(process.context.cpu.registers[15] == oldPc);
    assert(dispatchCxiExitProcess(process, exceptions, exiting) == CxiSvcDispatchStatus::kInvalidState);
    // The generic dispatcher must route ExitProcess without a host callback.
    process.lifecycle.state = CxiProcessLifecycleState::kYieldedForSvc;
    process.context.cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    process.context.cpu.registers[14] = 0x1000U;
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0x10U;
    auto exitRun = run;
    assert(captureArmSvcRequest(process.context.cpu, 0x03U, exitRun.execution.lastSvcRequest)
           == ArmSvcCaptureStatus::kOk);
    const auto countBeforeExit = process.lifecycle.dispatchedServices;
    const auto callsBeforeExit = calls;
    const auto pcBeforeExit = process.context.cpu.registers[15];
    // A stale ExitProcess request must not terminate the process.
    auto staleExit = exitRun;
    staleExit.execution.lastSvcRequest.arguments[0] ^= 1U;
    assert(dispatchCxiSvc(process, exceptions, staleExit, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == countBeforeExit);
    assert(calls == callsBeforeExit);
    // Invalid exception state must not terminate the process.
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0U;
    assert(dispatchCxiSvc(process, exceptions, exitRun, nullptr, nullptr) ==
           CxiSvcDispatchStatus::kInvalidRequest);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == countBeforeExit);
    assert(process.context.cpu.registers[15] == pcBeforeExit);
    assert(calls == callsBeforeExit);
    exceptions.banks.banks[static_cast<unsigned>(slot)].spsr = 0x10U;
    // A saturated counter must also reject ExitProcess without terminating.
    process.lifecycle.dispatchedServices = UINT32_MAX;
    assert(dispatchCxiSvc(process, exceptions, exitRun, nullptr, nullptr) ==
           CxiSvcDispatchStatus::kInvalidState);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == UINT32_MAX);
    assert(process.context.cpu.registers[15] == pcBeforeExit);
    assert(calls == callsBeforeExit);
    process.lifecycle.dispatchedServices = countBeforeExit;
    // ExitProcess does not require a host callback.
    assert(dispatchCxiSvc(process, exceptions, exitRun, nullptr, nullptr) == CxiSvcDispatchStatus::kOk);
    assert(calls == callsBeforeExit);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(process.lifecycle.dispatchedServices == countBeforeExit + 1U);
    assert(process.context.cpu.registers[15] == pcBeforeExit);
    // A repeated generic dispatch must not exit the process twice.
    assert(dispatchCxiSvc(process, exceptions, exitRun, handler, &calls) ==
           CxiSvcDispatchStatus::kInvalidState);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(process.lifecycle.dispatchedServices == countBeforeExit + 1U);
    assert(process.context.cpu.registers[15] == pcBeforeExit);
    assert(calls == callsBeforeExit);
    return 0;
}
