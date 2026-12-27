#include "../app/src/main/cpp/cxi_svc_resume.h"
#include <cassert>

int main() {
    using namespace cyber3ds;
    CxiProcessControlBlock process{};
    ArmExceptionContext exceptions{};
    ArmSvcRequest request{};
    process.context.ready = true;
    process.context.cpu.cpsr = 0x13U;
    process.context.cpu.registers[14] = 0x1004U;
    exceptions.banks.banks[exceptionBankIndex(0x13U)].spsr = 0x10U;
    request.returnAddress = 0x1004U;
    assert(adoptCxiProcessContext(process.context, process) ==
           CxiProcessLifecycleResult::kOk);
    // A control block whose context was invalidated must not start.
    process.context.ready = false;
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kContextNotReady);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kReady);
    process.context.ready = true;
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    process.context.ready = false;
    assert(yieldCxiProcessForSvc(process, 1U) == CxiProcessLifecycleResult::kContextNotReady);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.completedCycles == 0U);
    process.context.ready = true;
    assert(yieldCxiProcessForSvc(process, 1U) == CxiProcessLifecycleResult::kOk);
    auto bad = request;
    bad.returnAddress = 0x1005U;
    assert(completeCxiSvc(process, exceptions, bad, 7U) ==
           CxiSvcResumeStatus::kInvalidRequest);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    // ARM return addresses must be word aligned, without partial mutation.
    auto misaligned = request;
    misaligned.returnAddress = 0x1006U;
    process.context.cpu.registers[14] = misaligned.returnAddress;
    assert(completeCxiSvc(process, exceptions, misaligned, 7U) ==
           CxiSvcResumeStatus::kInvalidRequest);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    process.context.cpu.registers[14] = request.returnAddress;
    // An invalid saved processor mode must not partially resume the process.
    const auto bank = exceptionBankIndex(0x13U);
    exceptions.banks.banks[bank].spsr = 0U;
    const auto savedCpu = process.context.cpu;
    assert(completeCxiSvc(process, exceptions, request, 7U) ==
           CxiSvcResumeStatus::kInvalidExceptionContext);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == 0U);
    assert(process.context.cpu.cpsr == savedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(process.context.cpu.registers[i] == savedCpu.registers[i]);
    assert(exceptions.banks.banks[bank].spsr == 0U);
    exceptions.banks.banks[bank].spsr = 0x10U;
    // A saturated service counter must leave the yielded process untouched.
    process.lifecycle.dispatchedServices = UINT32_MAX;
    assert(completeCxiSvc(process, exceptions, request, 7U) ==
           CxiSvcResumeStatus::kInvalidState);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(process.lifecycle.dispatchedServices == UINT32_MAX);
    assert(process.context.cpu.cpsr == savedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(process.context.cpu.registers[i] == savedCpu.registers[i]);
    assert(exceptions.banks.banks[bank].spsr == 0x10U);
    process.lifecycle.dispatchedServices = 0U;
    assert(completeCxiSvc(process, exceptions, request, 7U) == CxiSvcResumeStatus::kOk);
    assert(process.context.cpu.registers[0] == 7U);
    assert(process.context.cpu.registers[15] == 0x1004U);
    assert((process.context.cpu.cpsr & 0x1FU) == 0x10U);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.dispatchedServices == 1U);
    assert(completeCxiSvc(process, exceptions, request, 7U) ==
           CxiSvcResumeStatus::kInvalidState);
    // Exiting while waiting for a service must prevent a late completion.
    auto exited = process;
    assert(yieldCxiProcessForSvc(exited, 1U) == CxiProcessLifecycleResult::kOk);
    assert(exitCxiProcess(exited) == CxiProcessLifecycleResult::kOk);
    const auto exitedCpu = exited.context.cpu;
    assert(completeCxiSvc(exited, exceptions, request, 99U) ==
           CxiSvcResumeStatus::kInvalidState);
    assert(exited.lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(exited.lifecycle.dispatchedServices == 1U);
    assert(exited.context.cpu.cpsr == exitedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(exited.context.cpu.registers[i] == exitedCpu.registers[i]);
    // A fault while waiting must also reject a late service completion.
    auto faulted = process;
    assert(yieldCxiProcessForSvc(faulted, 1U) == CxiProcessLifecycleResult::kOk);
    assert(faultCxiProcess(faulted) == CxiProcessLifecycleResult::kOk);
    const auto faultedCpu = faulted.context.cpu;
    assert(completeCxiSvc(faulted, exceptions, request, 99U) ==
           CxiSvcResumeStatus::kInvalidState);
    assert(faulted.lifecycle.state == CxiProcessLifecycleState::kFaulted);
    assert(faulted.lifecycle.dispatchedServices == 1U);
    assert(faulted.context.cpu.cpsr == faultedCpu.cpsr);
    for (unsigned i = 0; i < 16; ++i)
        assert(faulted.context.cpu.registers[i] == faultedCpu.registers[i]);
    // Thumb return permits halfword alignment (unlike ARM).
    auto thumb = process;
    auto thumbExceptions = exceptions;
    auto thumbRequest = request;
    assert(yieldCxiProcessForSvc(thumb, 1U) == CxiProcessLifecycleResult::kOk);
    thumb.context.cpu.cpsr = 0x13U;
    thumb.context.cpu.registers[14] = 0x3002U;
    thumbRequest.returnAddress = 0x3002U;
    thumbExceptions.banks.banks[bank].spsr = 0x30U;
    assert(completeCxiSvc(thumb, thumbExceptions, thumbRequest, 17U) ==
           CxiSvcResumeStatus::kOk);
    assert(thumb.context.cpu.registers[15] == 0x3002U);
    assert((thumb.context.cpu.cpsr & 0x20U) != 0U);
    assert(thumb.context.cpu.registers[0] == 17U);
    // A second service can resume the same process with a new result.
    assert(yieldCxiProcessForSvc(process, 2U) == CxiProcessLifecycleResult::kOk);
    process.context.cpu.cpsr = 0x13U;
    process.context.cpu.registers[14] = 0x2000U;
    exceptions.banks.banks[bank].spsr = 0x10U;
    request.returnAddress = 0x2000U;
    assert(completeCxiSvc(process, exceptions, request, 42U) == CxiSvcResumeStatus::kOk);
    assert(process.context.cpu.registers[0] == 42U);
    assert(process.context.cpu.registers[15] == 0x2000U);
    assert(process.lifecycle.dispatchedServices == 2U);
    assert(process.lifecycle.completedCycles == 3U);
}
