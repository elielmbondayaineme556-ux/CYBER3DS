#pragma once

#include "cpu_service_request.h"
#include "cxi_arm_run.h"

namespace cyber3ds {

// Explicit host-side prototype gate. The selected SVC immediate is configured
// by the caller; it is not claimed to match the Nintendo 3DS SVC ABI.
enum class CxiArmSvcServiceStatus : std::uint8_t {
    kNotSoftwareInterrupt = 0,
    kProcessNotReady = 1,
    kUnexpectedImmediate = 2,
    kWrongProcessorMode = 3,
    kServiceRequestRejected = 4,
    kServiceRequestDispatched = 5
};

struct CxiArmSvcServiceResult {
    CxiArmSvcServiceStatus status{CxiArmSvcServiceStatus::kNotSoftwareInterrupt};
    ServiceDispatchStatus serviceStatus{ServiceDispatchStatus::kInvalidHandler};
};

// Dispatch only after the bounded runner has yielded on an actual SVC entry.
// The service request still uses the documented prototype R0/R1/R2 convention.
// This function does not perform exception return or resume guest execution.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
inline CxiArmSvcServiceResult dispatchCxiArmSvcService(
        const CxiArmInterruptRunResult& run,
        const CxiArmProcessContext& process,
        const ArmMemoryBus& bus,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter,
        std::uint32_t configuredServiceSvcImmediate) noexcept {
    if (run.execution.status != ArmInterruptRunStatus::kSoftwareInterrupt ||
        run.execution.lastStepStatus != ArmInterruptStepStatus::kSoftwareInterruptTaken)
        return {CxiArmSvcServiceStatus::kNotSoftwareInterrupt,
                ServiceDispatchStatus::kInvalidHandler};
    if (!process.ready || run.contextStatus != CxiArmProcessContextStatus::kReady)
        return {CxiArmSvcServiceStatus::kProcessNotReady,
                ServiceDispatchStatus::kInvalidHandler};
    if (run.execution.lastSoftwareInterruptImmediate != configuredServiceSvcImmediate)
        return {CxiArmSvcServiceStatus::kUnexpectedImmediate,
                ServiceDispatchStatus::kInvalidHandler};
    // ARM Supervisor mode is 0x13. Do not dispatch from a context whose
    // exception entry did not leave the CPU in the expected privileged mode.
    if ((process.cpu.cpsr & 0x1FU) != 0x13U)
        return {CxiArmSvcServiceStatus::kWrongProcessorMode,
                ServiceDispatchStatus::kInvalidHandler};

    const auto serviceStatus = submitCpuServiceRequest(process.cpu, bus, adapter);
    if (serviceStatus != ServiceDispatchStatus::kDispatched)
        return {CxiArmSvcServiceStatus::kServiceRequestRejected, serviceStatus};
    return {CxiArmSvcServiceStatus::kServiceRequestDispatched, serviceStatus};
}

} // namespace cyber3ds
