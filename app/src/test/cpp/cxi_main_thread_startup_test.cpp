#include "cxi_main_thread_startup.h"
#include "cxi_process_lifecycle.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

using namespace cyber3ds;

int main() {
    static_assert(sizeof(CxiMainThreadStartupInfo) == 20U);
    static_assert(offsetof(CxiMainThreadStartupInfo, priority) == 0U);
    static_assert(offsetof(CxiMainThreadStartupInfo, stackSizeBytes) == 4U);
    static_assert(offsetof(CxiMainThreadStartupInfo, argc) == 8U);
    static_assert(offsetof(CxiMainThreadStartupInfo, argvAddress) == 12U);
    static_assert(offsetof(CxiMainThreadStartupInfo, envpAddress) == 16U);

    CxiGuestProcessDescriptor process{};
    process.stackBytes = 0x4000U;

    CxiMainThreadStartupInfo info{};
    info.priority = 7;
    info.stackSizeBytes = 99U;
    info.argvAddress = 0x12345678U;
    info.envpAddress = 0x87654321U;

    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kReady);
    assert(info.priority == 0x30);
    assert(info.stackSizeBytes == 0x4000U);
    assert(info.argc == 0);
    assert(info.argvAddress == 0U);
    assert(info.envpAddress == 0U);

    assert(makeCxiMainThreadStartupInfo(process, 0x17, info) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(info.priority == 0x30);
    assert(info.stackSizeBytes == 0x4000U);

    assert(makeCxiMainThreadStartupInfo(process, 0x40, info) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(info.priority == 0x30);

    process.stackBytes = 0U;
    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kInvalidStack);
    assert(info.stackSizeBytes == 0x4000U);

    process.stackBytes = 0x4001U;
    assert(makeCxiMainThreadStartupInfo(process, 0x30, info) ==
           CxiMainThreadStartupStatus::kInvalidStack);
    assert(info.stackSizeBytes == 0x4000U);

    // Restore a valid process stack after the invalid-stack test above.
    process.stackBytes = 0x4000U;

    // ACI local-system-capabilities priority is byte 0x0F.
    std::array<std::uint8_t, 0x200U> aci{};
    aci[0x0FU] = 0x2AU;
    MemoryByteSource source(aci.data(), aci.size());
    ExHeaderViews exHeader{};
    exHeader.accessControlInfo = BoundedReader(source, 0U, aci.size());

    std::int32_t priority = -1;
    assert(readCxiMainThreadPriority(exHeader, priority) ==
           CxiMainThreadStartupStatus::kReady);
    assert(priority == 0x2A);

    assert(makeCxiMainThreadStartupInfo(process, exHeader, info) ==
           CxiMainThreadStartupStatus::kReady);
    assert(info.priority == 0x2A);
    assert(info.stackSizeBytes == 0x4000U);

    // Validate stack alignment through the metadata path without publishing partial output.
    process.stackBytes = 0x4001U;
    assert(makeCxiMainThreadStartupInfo(process, exHeader, info) ==
           CxiMainThreadStartupStatus::kInvalidStack);
    assert(info.priority == 0x2A);
    assert(info.stackSizeBytes == 0x4000U);
    process.stackBytes = 0x4000U;

    // The priority byte is readable at the exact minimum ACI length.
    ExHeaderViews minimumAccess{};
    minimumAccess.accessControlInfo = BoundedReader(source, 0U, 0x10U);
    priority = -1;
    assert(readCxiMainThreadPriority(minimumAccess, priority) ==
           CxiMainThreadStartupStatus::kReady);
    assert(priority == 0x2A);

    // Both endpoints of the accepted priority range must remain valid.
    aci[0x0FU] = 0x18U;
    assert(readCxiMainThreadPriority(exHeader, priority) ==
           CxiMainThreadStartupStatus::kReady);
    assert(priority == 0x18);
    aci[0x0FU] = 0x3FU;
    assert(readCxiMainThreadPriority(exHeader, priority) ==
           CxiMainThreadStartupStatus::kReady);
    assert(priority == 0x3F);

    // Reject the upper out-of-range value without changing the output.
    aci[0x0FU] = 0x40U;
    priority = -1;
    assert(readCxiMainThreadPriority(exHeader, priority) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(priority == -1);
    assert(makeCxiMainThreadStartupInfo(process, exHeader, info) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(info.priority == 0x2A);
    assert(info.stackSizeBytes == 0x4000U);

    // A truncated ACI must not publish a priority.
    ExHeaderViews truncated{};
    truncated.accessControlInfo = BoundedReader(source, 0U, 0x0FU);
    priority = -1;
    assert(readCxiMainThreadPriority(truncated, priority) ==
           CxiMainThreadStartupStatus::kInvalidAccessControlInfo);
    assert(priority == -1);

    aci[0x0FU] = 0x17U;
    priority = -1;
    assert(readCxiMainThreadPriority(exHeader, priority) ==
           CxiMainThreadStartupStatus::kInvalidPriority);
    assert(priority == -1);

    ExHeaderViews missingAccess{};
    assert(readCxiMainThreadPriority(missingAccess, priority) ==
           CxiMainThreadStartupStatus::kInvalidAccessControlInfo);
    assert(makeCxiMainThreadStartupInfo(process, missingAccess, info) ==
           CxiMainThreadStartupStatus::kInvalidAccessControlInfo);
    assert(info.priority == 0x2A);

    // Host-side lifecycle regression: this is not a 3DS kernel scheduler.
    CxiProcessControlBlock lifecycleProcess{};
    assert(startCxiProcess(lifecycleProcess) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    CxiArmProcessContext lifecycleContext{};
    assert(adoptCxiProcessContext(lifecycleContext, lifecycleProcess) ==
           CxiProcessLifecycleResult::kContextNotReady);
    lifecycleContext.ready = true;
    assert(adoptCxiProcessContext(lifecycleContext, lifecycleProcess) ==
           CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(lifecycleProcess) ==
           CxiProcessLifecycleResult::kOk);
    assert(yieldCxiProcessForSvc(lifecycleProcess, 0U) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(yieldCxiProcessForSvc(lifecycleProcess, 12U) ==
           CxiProcessLifecycleResult::kOk);
    assert(lifecycleProcess.lifecycle.completedCycles == 12U);
    assert(resumeCxiProcessAfterSvc(lifecycleProcess) ==
           CxiProcessLifecycleResult::kOk);
    assert(lifecycleProcess.lifecycle.dispatchedServices == 1U);
    assert(exitCxiProcess(lifecycleProcess) ==
           CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(lifecycleProcess) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    // Counters must not wrap or change lifecycle state on overflow.
    CxiProcessLifecycle counters{};
    assert(markCxiProcessReady(lifecycleContext, counters) ==
           CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(counters) == CxiProcessLifecycleResult::kOk);
    counters.completedCycles = UINT32_MAX - 1U;
    assert(yieldCxiProcessForSvc(counters, 2U) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(counters.completedCycles == UINT32_MAX - 1U);
    assert(counters.state == CxiProcessLifecycleState::kRunning);
    assert(yieldCxiProcessForSvc(counters, 1U) ==
           CxiProcessLifecycleResult::kOk);
    counters.dispatchedServices = UINT32_MAX;
    assert(resumeCxiProcessAfterSvc(counters) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    assert(counters.state == CxiProcessLifecycleState::kYieldedForSvc);
    assert(counters.dispatchedServices == UINT32_MAX);
    assert(faultCxiProcess(counters) == CxiProcessLifecycleResult::kOk);
    assert(resumeCxiProcessAfterSvc(counters) ==
           CxiProcessLifecycleResult::kInvalidTransition);
    return 0;
}
