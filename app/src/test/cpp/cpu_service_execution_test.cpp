#include "cpu_service_request.h"
#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
static bool receive(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    if (n != 2 || p[0] != 7 || p[1] != 9) return false;
    ++*static_cast<int*>(ctx);
    return true;
}
int main() {
    std::uint8_t ram[256]{}, other[256]{};
    ArmMemoryBus bus(ram, sizeof ram), otherBus(other, sizeof other);
    DualCpuState state{};
    state.arm11.cpsr = state.arm9.cpsr = 0x1fU;
    state.arm11.registers[15] = 64;
    state.arm9.registers[0] = 123;
    // A32 MOV r0,#0; MOV r1,#16; MOV r2,#2.
    assert(bus.write32(64, 0xe3a00000U));
    assert(bus.write32(68, 0xe3a01010U));
    assert(bus.write32(72, 0xe3a02002U));
    assert(bus.write8(0, 's') && bus.write8(1, 'v') && bus.write8(2, 'c') && bus.write8(3, 0));
    assert(bus.write8(16, 7) && bus.write8(17, 9));
    PrototypeServiceBridge<1, 8> bridge;
    int calls = 0;
    assert(bridge.registry().registerService("svc", receive, &calls) == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1, 8> adapter(bridge);
    for (int i = 0; i < 3; ++i)
        assert(stepDualCpu(CpuId::Arm11, state, bus, {}).status == ArmInterruptStepStatus::kInstructionExecuted);
    const auto before = state.arm11.registers;
    // Explicit host invocation, not a 3DS SVC or IPC ABI.
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 1 && state.arm11.registers == before && state.arm11.cpsr == 0x1fU);
    assert(state.arm9.registers[0] == 123 && state.arm9.registers[15] == 0);
    assert(submitCpuServiceRequest(state.arm11, otherBus, adapter) == ServiceDispatchStatus::kInvalidName);
    assert(calls == 1);
    // Reject oversized and out-of-bounds payloads without invoking the service.
    state.arm11.registers[2] = 9;
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    state.arm11.registers[1] = 255;
    state.arm11.registers[2] = 2;
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    state.arm11.registers[1] = 0xffffffffU;
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kInvalidPayload);
    assert(calls == 1);
    // A valid payload must not dispatch when the service name is invalid.
    state.arm11.registers[0] = 255;
    state.arm11.registers[1] = 16;
    state.arm11.registers[2] = 2;
    assert(bus.write8(255, 'x'));
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kInvalidName);
    state.arm11.registers[0] = 32;
    assert(bus.write8(32, 'x') && bus.write8(33, 0));
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kUnknownService);
    assert(calls == 1);
    // The registered handler rejects an unexpected payload.
    state.arm11.registers[0] = 0;
    state.arm11.registers[2] = 1;
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kHandlerRejected);
    assert(calls == 1);
    // A rejected request must not prevent a later valid request.
    state.arm11.registers[1] = 16;
    state.arm11.registers[2] = 2;
    assert(submitCpuServiceRequest(state.arm11, bus, adapter) == ServiceDispatchStatus::kDispatched);
    assert(calls == 2);
    assert(state.arm11.registers[15] == before[15]);
    assert(state.arm11.cpsr == 0x1fU && state.arm9.registers[0] == 123);
    return 0;
}
