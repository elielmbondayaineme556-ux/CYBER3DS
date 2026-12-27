#include "cxi_process_lifecycle.h"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace cyber3ds;

int main() {
    CxiArmProcessContext context{};
    CxiProcessLifecycle lifecycle{};

    assert(markCxiProcessReady(context, lifecycle) ==
           CxiProcessLifecycleResult::kContextNotReady);
    assert(lifecycle.state == CxiProcessLifecycleState::kEmpty);

    context.ready = true;
    assert(markCxiProcessReady(context, lifecycle) == CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(lifecycle) == CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(lifecycle) == CxiProcessLifecycleResult::kInvalidTransition);

    assert(yieldCxiProcessForSvc(lifecycle, 0U) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(yieldCxiProcessForSvc(lifecycle, 12U) == CxiProcessLifecycleResult::kOk);
    assert(lifecycle.completedCycles == 12U);
    assert(resumeCxiProcessAfterSvc(lifecycle) == CxiProcessLifecycleResult::kOk);
    assert(lifecycle.dispatchedServices == 1U);

    assert(yieldCxiProcessForSvc(lifecycle, 3U) == CxiProcessLifecycleResult::kOk);
    assert(exitCxiProcess(lifecycle) == CxiProcessLifecycleResult::kOk);
    assert(lifecycle.state == CxiProcessLifecycleState::kExited);
    assert(startCxiProcess(lifecycle) == CxiProcessLifecycleResult::kInvalidTransition);
    assert(faultCxiProcess(lifecycle) == CxiProcessLifecycleResult::kInvalidTransition);

    CxiProcessLifecycle overflow{};
    overflow.state = CxiProcessLifecycleState::kRunning;
    overflow.completedCycles = UINT32_MAX;
    assert(yieldCxiProcessForSvc(overflow, 1U) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(overflow.state == CxiProcessLifecycleState::kRunning);
    assert(overflow.completedCycles == UINT32_MAX);

    CxiProcessLifecycle serviceOverflow{};
    serviceOverflow.state = CxiProcessLifecycleState::kYieldedForSvc;
    serviceOverflow.dispatchedServices = UINT32_MAX;
    assert(resumeCxiProcessAfterSvc(serviceOverflow) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(serviceOverflow.state == CxiProcessLifecycleState::kYieldedForSvc);

    CxiProcessControlBlock process{};
    CxiArmProcessContext invalidContext{};
    assert(adoptCxiProcessContext(invalidContext, process) ==
           CxiProcessLifecycleResult::kContextNotReady);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kEmpty);
    CxiArmProcessContext validContext{};
    validContext.ready = true;
    validContext.cpu.registers[15] = 0x1000U;
    assert(adoptCxiProcessContext(validContext, process) ==
           CxiProcessLifecycleResult::kOk);
    assert(process.context.cpu.registers[15] == 0x1000U);
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    assert(yieldCxiProcessForSvc(process, 5U) == CxiProcessLifecycleResult::kOk);
    assert(resumeCxiProcessAfterSvc(process) == CxiProcessLifecycleResult::kOk);
    assert(process.lifecycle.completedCycles == 5U);
    assert(process.lifecycle.dispatchedServices == 1U);
    assert(exitCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kExited);

    CxiProcessLifecycle faulted{};
    faulted.state = CxiProcessLifecycleState::kReady;
    assert(faultCxiProcess(faulted) == CxiProcessLifecycleResult::kOk);
    assert(faulted.state == CxiProcessLifecycleState::kFaulted);
    return 0;
}
