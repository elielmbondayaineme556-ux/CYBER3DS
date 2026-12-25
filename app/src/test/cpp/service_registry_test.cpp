#include "service_registry.h"

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {
struct Counter { std::size_t calls = 0U; std::uint32_t sum = 0U; };
bool accumulate(const std::uint8_t* payload, std::size_t size,
                void* context) noexcept {
    auto* counter = static_cast<Counter*>(context);
    ++counter->calls;
    for (std::size_t i = 0; i < size; ++i) counter->sum += payload[i];
    return true;
}
bool reject(const std::uint8_t*, std::size_t, void*) noexcept { return false; }
}

int main() {
    using cyber3ds::ServiceDispatchStatus;
    cyber3ds::ServiceRegistry<2U, 16U> registry;
    Counter counter;
    assert(registry.size() == 0U);
    assert(registry.registerService("null", nullptr) ==
           ServiceDispatchStatus::kInvalidHandler);
    assert(registry.size() == 0U);
    assert(registry.registerService("fs:USER", accumulate, &counter) ==
           ServiceDispatchStatus::kDispatched);
    assert(registry.registerService("fs:USER", accumulate, &counter) ==
           ServiceDispatchStatus::kDuplicateService);
    assert(registry.registerService("gsp", reject) ==
           ServiceDispatchStatus::kDispatched);
    assert(registry.registerService("am", reject) ==
           ServiceDispatchStatus::kRegistryFull);
    const std::uint8_t bytes[] = {1U, 2U, 3U};
    assert(registry.dispatch("fs:USER", bytes, sizeof(bytes)) ==
           ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 1U && counter.sum == 6U);
    // Empty payloads are valid and must still reach the registered handler.
    assert(registry.dispatch("fs:USER", nullptr, 0U) ==
           ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 2U && counter.sum == 6U);
    // The configured payload boundary is inclusive.
    const std::uint8_t maxPayload[16U] = {
        1U, 1U, 1U, 1U, 1U, 1U, 1U, 1U,
        1U, 1U, 1U, 1U, 1U, 1U, 1U, 1U};
    assert(registry.dispatch("fs:USER", maxPayload, sizeof(maxPayload)) ==
           ServiceDispatchStatus::kDispatched);
    assert(counter.calls == 3U && counter.sum == 22U);
    assert(registry.dispatch("missing", nullptr, 0U) ==
           ServiceDispatchStatus::kUnknownService);
    assert(registry.dispatch("gsp", nullptr, 0U) ==
           ServiceDispatchStatus::kHandlerRejected);
    assert(registry.dispatch("fs:USER", nullptr, 1U) ==
           ServiceDispatchStatus::kInvalidPayload);
    assert(registry.dispatch("fs:USER", bytes, 17U) ==
           ServiceDispatchStatus::kInvalidPayload);
    assert(registry.dispatch("bad name", bytes, sizeof(bytes)) ==
           ServiceDispatchStatus::kInvalidName);
    assert(registry.dispatch(nullptr, bytes, sizeof(bytes)) ==
           ServiceDispatchStatus::kInvalidName);
    assert(registry.registerService(nullptr, accumulate, &counter) ==
           ServiceDispatchStatus::kInvalidName);
    const char controlName[] = {'x', '\\x01', '\\0'};
    assert(registry.registerService(controlName, accumulate, &counter) ==
           ServiceDispatchStatus::kInvalidName);
    assert(registry.registerService("123456789", accumulate, &counter) ==
           ServiceDispatchStatus::kInvalidName);
    assert(registry.registerService("", accumulate, &counter) ==
           ServiceDispatchStatus::kInvalidName);
    assert(registry.size() == 2U);
    return 0;
}
