#include "prototype_service_bridge.h"
#include <cassert>
#include <cstdint>
#include <cstddef>

namespace {
bool echo(const std::uint8_t* p, std::size_t n, void* ctx) noexcept {
    if (n != 1U) return false;
    *static_cast<std::uint8_t*>(ctx) = p[0];
    return true;
}
}
int main() {
    using namespace cyber3ds;
    PrototypeServiceBridge<1U, 4U> bridge;
    std::uint8_t value = 0U;
    assert(bridge.registry().registerService("test", echo, &value) ==
           ServiceDispatchStatus::kDispatched);
    const std::uint8_t input = 42U;
    assert(bridge.submit("test", &input, 1U) == ServiceDispatchStatus::kDispatched);
    assert(value == 42U);
    assert(bridge.submit("test", nullptr, 0U) == ServiceDispatchStatus::kHandlerRejected);
    assert(bridge.submit("other", nullptr, 0U) == ServiceDispatchStatus::kUnknownService);
    assert(bridge.submit("test", nullptr, 1U) == ServiceDispatchStatus::kInvalidPayload);
    assert(value == 42U);
}
