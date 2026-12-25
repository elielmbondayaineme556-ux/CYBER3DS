#include "guest_service_adapter.h"
#include <cassert>
#include <cstdint>
#include <limits>
using namespace cyber3ds;
struct Counter { unsigned calls = 0; unsigned sum = 0; };
static bool handle(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    auto& c = *static_cast<Counter*>(ctx);
    ++c.calls;
    for (std::size_t i = 0; i < n; ++i) c.sum += p[i];
    return true;
}
static bool reject(const std::uint8_t*, std::size_t, void*) noexcept { return false; }
struct SnapshotContext { std::uint8_t* guest; unsigned calls = 0; };
static bool snapshot(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    auto& c = *static_cast<SnapshotContext*>(ctx);
    ++c.calls;
    if (n != 3 || p == c.guest) return false;
    c.guest[0] = 99;
    return p[0] == 1 && p[1] == 2 && p[2] == 3;
}
int main() {
    std::uint8_t ram[32] = {'t','e','s','t',0,1,2,3};
    ArmMemoryBus bus(ram, sizeof(ram));
    PrototypeServiceBridge<3, 8> bridge;
    Counter counter;
    assert(bridge.registry().registerService("test", handle, &counter) == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<3, 8> adapter(bridge);
    assert(adapter.submit(bus, 0, 5, 3) == ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 1 && counter.sum == 6);
    assert(adapter.submit(bus, 0, 0, 0) == ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 2);
    assert(adapter.submit(bus, 0, 31, 2) == ServiceDispatchStatus::kInvalidPayload);
    assert(adapter.submit(bus, 0, 0, 9) == ServiceDispatchStatus::kInvalidPayload);
    assert(adapter.submit(bus, 32, 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(adapter.submit(bus, 0, std::numeric_limits<std::uint32_t>::max(), 2) == ServiceDispatchStatus::kInvalidPayload);
    assert(adapter.submit(bus, std::numeric_limits<std::uint32_t>::max(), 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(counter.calls == 2);
    // Eight-character names are valid; nine without a terminator are not.
    const std::uint8_t eight[] = {'1','2','3','4','5','6','7','8',0};
    for (unsigned i = 0; i < sizeof eight; ++i) assert(bus.write8(8+i, eight[i]));
    assert(bridge.registry().registerService("12345678", handle, &counter) == ServiceDispatchStatus::kDispatched);
    assert(adapter.submit(bus, 8, 0, 0) == ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 3);
    assert(bus.write8(16, '9'));
    assert(adapter.submit(bus, 8, 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(bus.write8(8, 0));
    assert(adapter.submit(bus, 8, 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(bus.write8(8, 0x20));
    assert(adapter.submit(bus, 8, 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(counter.calls == 3);
    // Read-only guest banks may supply requests; unmapped bytes must fail.
    std::uint8_t bank[] = {'t','e','s','t',0,4,5};
    assert(bus.mapBank(bank, sizeof bank, 64, false));
    assert(adapter.submit(bus, 64, 69, 2) == ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 4 && counter.sum == 15);
    assert(adapter.submit(bus, 64, 70, 2) == ServiceDispatchStatus::kInvalidPayload);
    assert(!bus.write8(69, 0));
    assert(counter.calls == 4 && counter.sum == 15);
    // Exact payload limit is accepted; one byte beyond is rejected.
    for (unsigned i = 0; i < 8; ++i) assert(bus.write8(16+i, 1));
    assert(adapter.submit(bus, 0, 16, 8) == ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 5 && counter.sum == 23);
    assert(adapter.submit(bus, 0, 16, 9) == ServiceDispatchStatus::kInvalidPayload);
    assert(counter.calls == 5 && counter.sum == 23);
    // Propagate unknown services and handler rejection without invoking the counter.
    assert(bus.write8(20, 'n'));
    assert(bus.write8(21, 'o'));
    assert(bus.write8(22, 0));
    assert(adapter.submit(bus, 20, 0, 0) == ServiceDispatchStatus::kUnknownService);
    assert(bridge.registry().registerService("no", reject) == ServiceDispatchStatus::kDispatched);
    assert(adapter.submit(bus, 20, 0, 0) == ServiceDispatchStatus::kHandlerRejected);
    assert(counter.calls == 5 && counter.sum == 23);
    // A service name crossing into an unmapped region must not dispatch.
    assert(bus.write8(30, 't'));
    assert(bus.write8(31, 'e'));
    assert(adapter.submit(bus, 30, 0, 0) == ServiceDispatchStatus::kInvalidName);
    assert(counter.calls == 5 && counter.sum == 23);
    // Invalid names are rejected before any payload read, even if both are invalid.
    assert(bus.write8(24, ' '));
    assert(bus.write8(25, 0));
    assert(adapter.submit(bus, 24, 32, 1) == ServiceDispatchStatus::kInvalidName);
    assert(bus.write8(24, 0));
    assert(adapter.submit(bus, 24, 32, 1) == ServiceDispatchStatus::kInvalidName);
    assert(counter.calls == 5 && counter.sum == 23);
    // The handler receives a snapshot, not a pointer into guest memory.
    PrototypeServiceBridge<1, 8> snapshotBridge;
    SnapshotContext snapshotContext{ram + 5};
    assert(snapshotBridge.registry().registerService("test", snapshot, &snapshotContext)
        == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1, 8> snapshotAdapter(snapshotBridge);
    assert(snapshotAdapter.submit(bus, 0, 5, 3) == ServiceDispatchStatus::kDispatched);
    assert(snapshotContext.calls == 1 && ram[5] == 99);
    // A payload crossing two adjacent banks is copied only if every byte
    // is mapped; a gap must reject the request without invoking the handler.
    std::uint8_t splitA[] = {'t','e','s','t',0,10};
    std::uint8_t splitB[] = {11,12};
    std::uint8_t mainBank[4]{};
    ArmMemoryBus splitBus(mainBank, sizeof mainBank);
    assert(splitBus.mapBank(splitA, sizeof splitA, 64, false));
    assert(splitBus.mapBank(splitB, sizeof splitB, 70, false));
    PrototypeServiceBridge<1, 8> splitBridge;
    Counter splitCounter;
    assert(splitBridge.registry().registerService("test", handle, &splitCounter)
        == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<1, 8> splitAdapter(splitBridge);
    assert(splitAdapter.submit(splitBus, 64, 69, 3) == ServiceDispatchStatus::kDispatched);
    assert(splitCounter.calls == 1 && splitCounter.sum == 33);
    assert(splitAdapter.submit(splitBus, 64, 69, 4) == ServiceDispatchStatus::kInvalidPayload);
    assert(splitCounter.calls == 1 && splitCounter.sum == 33);
    return 0;
}
