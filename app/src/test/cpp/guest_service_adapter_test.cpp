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
int main() {
    std::uint8_t ram[32] = {'t','e','s','t',0,1,2,3};
    ArmMemoryBus bus(ram, sizeof(ram));
    PrototypeServiceBridge<2, 8> bridge;
    Counter counter;
    assert(bridge.registry().registerService("test", handle, &counter) == ServiceDispatchStatus::kDispatched);
    GuestServiceAdapter<2, 8> adapter(bridge);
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
    return 0;
}
