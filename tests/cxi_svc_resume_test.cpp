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
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    assert(yieldCxiProcessForSvc(process, 1U) == CxiProcessLifecycleResult::kOk);
    auto bad = request;
    bad.returnAddress = 0x1005U;
    assert(completeCxiSvc(process, exceptions, bad, 7U) ==
           CxiSvcResumeStatus::kInvalidRequest);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(completeCxiSvc(process, exceptions, request, 7U) == CxiSvcResumeStatus::kOk);
    assert(process.context.cpu.registers[0] == 7U);
    assert(process.context.cpu.registers[15] == 0x1004U);
    assert((process.context.cpu.cpsr & 0x1FU) == 0x10U);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.dispatchedServices == 1U);
    assert(completeCxiSvc(process, exceptions, request, 7U) ==
           CxiSvcResumeStatus::kInvalidState);
}
