#pragma once
#include "arm_cpu_state.h"
#include "guest_service_adapter.h"

namespace cyber3ds {
// Host-invoked prototype convention only, NOT a 3DS SVC implementation:
// r0 = name address, r1 = payload address, r2 = payload size.
// No CPU registers are modified; the caller handles the returned status.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
ServiceDispatchStatus submitCpuServiceRequest(
        const ArmCpuState& cpu, const ArmMemoryBus& bus,
        const GuestServiceAdapter<Capacity, MaxPayloadBytes>& adapter) noexcept {
    return adapter.submit(bus, cpu.registers[0], cpu.registers[1],
                          cpu.registers[2]);
}
} // namespace cyber3ds
