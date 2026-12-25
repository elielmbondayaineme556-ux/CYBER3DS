#pragma once
#include "service_registry.h"
#include <cstdint>

namespace cyber3ds {
// Internal prototype bridge, NOT the 3DS kernel IPC ABI. The caller must
// decode and validate guest requests before passing a host-owned buffer.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
class PrototypeServiceBridge final {
public:
    using Registry = ServiceRegistry<Capacity, MaxPayloadBytes>;
    Registry& registry() noexcept { return registry_; }
    ServiceDispatchStatus submit(const char* service,
                                 const std::uint8_t* payload,
                                 std::size_t size) const noexcept {
        return registry_.dispatch(service, payload, size);
    }
private:
    Registry registry_;
};
} // namespace cyber3ds
