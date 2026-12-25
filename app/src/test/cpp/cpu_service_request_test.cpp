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
    // A valid but unregistered service must not invoke the handler.
    ram[0] = 'x'; ram[1] = 0;
    cpu.registers[0] = 0; cpu.registers[1] = 4; cpu.registers[2] = 2;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kUnknownService);
    assert(calls == 1);
    // Empty payloads do not require a readable payload address.
    ram[0] = 's'; ram[1] = 'v'; ram[2] = 'c'; ram[3] = 0;
    cpu.registers[1] = 0xffffffffU; cpu.registers[2] = 0;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kHandlerRejected);
    assert(calls == 1);
    // Reject address wraparound before reading the payload.
    cpu.registers[2] = 2;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    // Failed requests must leave the architectural CPU state untouched.
    const auto failedRegisters = cpu.registers;
    cpu.cpsr = 0x30U;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(cpu.registers == failedRegisters && cpu.cpsr == 0x30U);
    // A rejected request must not prevent a later valid dispatch.
    cpu.registers[1] = 4; cpu.registers[2] = 2;
    const auto validRegisters = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 2 && cpu.registers == validRegisters && cpu.cpsr == 0x30U);
    // Invalid guest names must be rejected without dispatch or CPU mutation.
    ram[0] = ' ';
    // Use an empty payload so payload validation does not take precedence.
    cpu.registers[2] = 0;
    cpu.registers[1] = 0xffffffffU;
    const auto invalidRegisters = cpu.registers;
    assert(submitCpuServiceRequest(cpu, bus, adapter) == ServiceDispatchStatus::kInvalidName);
    assert(calls == 2 && cpu.registers == invalidRegisters && cpu.cpsr == 0x30U);
    return 0;
}
