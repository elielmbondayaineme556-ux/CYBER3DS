#include "cpu_service_request.h"
#include <cassert>
using namespace cyber3ds;
static bool handle(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    if (n != 2 || p[0] != 7 || p[1] != 9) return false;
    ++*static_cast<int*>(ctx);
    return true;
}
int main() {
    std::uint8_t ram[16] = {'s','v','c',0,7,9};
    ArmMemoryBus bus(ram, sizeof(ram));
    PrototypeServiceBridge<1, 8> bridge;
    int calls = 0;
    assert(bridge.registry().registerService("svc", handle, &calls) == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1, 8> adapter(bridge);
    ArmCpuState cpu{};
    cpu.registers[0] = 0; cpu.registers[1] = 4; cpu.registers[2] = 2;
    const auto before = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 1 && cpu.registers == before);
    cpu.registers[1] = 15;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    cpu.registers[0] = 15;
    cpu.registers[1] = 4;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidName);
    cpu.registers[0] = 0;
    cpu.registers[2] = 9;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    return 0;
}
