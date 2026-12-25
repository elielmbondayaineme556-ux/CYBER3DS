#pragma once
#include "arm_memory_bus.h"
#include "prototype_service_bridge.h"
#include <array>
#include <limits>

namespace cyber3ds {
// Prototype only: guest addresses point to a NUL-terminated service name
// and a byte payload. This is NOT the 3DS kernel IPC ABI.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
class GuestServiceAdapter final {
public:
    explicit GuestServiceAdapter(PrototypeServiceBridge<Capacity, MaxPayloadBytes>& bridge) noexcept
        : bridge_(bridge) {}

    ServiceDispatchStatus submit(const ArmMemoryBus& bus, std::uint32_t nameAddress,
                                 std::uint32_t payloadAddress, std::size_t size) const noexcept {
        if (size > MaxPayloadBytes ||
            (size != 0U && size - 1U > std::numeric_limits<std::uint32_t>::max() - payloadAddress))
            return ServiceDispatchStatus::kInvalidPayload;
        std::array<char, 9U> name{};
        bool terminated = false;
        for (std::size_t i = 0; i < name.size(); ++i) {
            if (i > std::numeric_limits<std::uint32_t>::max() - nameAddress)
                return ServiceDispatchStatus::kInvalidName;
            std::uint8_t ch = 0U;
            if (!bus.read8(nameAddress + static_cast<std::uint32_t>(i), ch))
                return ServiceDispatchStatus::kInvalidName;
            if (ch == 0U) { terminated = true; break; }
            // Match the registry's printable, non-space service-name policy
            // before reading any payload from guest memory.
            if (ch < 0x21U || ch > 0x7EU) return ServiceDispatchStatus::kInvalidName;
            name[i] = static_cast<char>(ch);
        }
        if (!terminated || name[0] == '\0') return ServiceDispatchStatus::kInvalidName;
        std::array<std::uint8_t, MaxPayloadBytes> payload{};
        for (std::size_t i = 0; i < size; ++i) {
            if (!bus.read8(payloadAddress + static_cast<std::uint32_t>(i), payload[i]))
                return ServiceDispatchStatus::kInvalidPayload;
        }
        return bridge_.submit(name.data(), payload.data(), size);
    }
private:
    PrototypeServiceBridge<Capacity, MaxPayloadBytes>& bridge_;
};
} // namespace cyber3ds
