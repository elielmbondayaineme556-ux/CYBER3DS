#pragma once
#include "three_dsx_arm_memory.h"
#include "cpu_service_request.h"

namespace cyber3ds {
// Host-invoked prototype only; not the 3DS kernel IPC ABI.
// Rebuild the validated guest memory view for each request. Invalid mappings
// must not reach a service handler.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
ServiceDispatchStatus submitThreeDsxServiceRequest(
        const ThreeDsxInfo& info, const ThreeDsxSegmentBuffers& buffers,
        const ThreeDsxSegmentBases& bases, const ThreeDsxStack* stack,
        const ArmCpuState& cpu,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    ThreeDsxArmMemoryView memory(info, buffers, bases, stack);
    if (!memory.valid()) return ServiceDispatchStatus::kInvalidPayload;
    return submitCpuServiceRequest(cpu, memory.bus(), adapter);
}
} // namespace cyber3ds
