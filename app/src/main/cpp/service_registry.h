#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cyber3ds {

enum class ServiceDispatchStatus : std::uint8_t {
    kDispatched,
    kInvalidName,
    kInvalidPayload,
    kInvalidHandler,
    kDuplicateService,
    kRegistryFull,
    kUnknownService,
    kHandlerRejected,
};

using ServiceHandler = bool (*)(const std::uint8_t* payload,
                                std::size_t payloadSize,
                                void* context) noexcept;

// Allocation-free IPC service-name registry foundation. This does not
// implement the Nintendo 3DS service manager or any individual service.
template <std::size_t Capacity, std::size_t MaxPayloadBytes>
class ServiceRegistry final {
public:
    static_assert(Capacity > 0U, "registry capacity must be nonzero");
    static_assert(MaxPayloadBytes > 0U, "payload limit must be nonzero");

    ServiceDispatchStatus registerService(const char* name,
                                          ServiceHandler handler,
                                          void* context = nullptr) noexcept {
        std::array<char, 9U> normalized{};
        if (!normalizeName(name, normalized))
            return ServiceDispatchStatus::kInvalidName;
        if (handler == nullptr) return ServiceDispatchStatus::kInvalidHandler;
        for (std::size_t i = 0; i < count_; ++i) {
            if (std::strcmp(entries_[i].name.data(), normalized.data()) == 0)
                return ServiceDispatchStatus::kDuplicateService;
        }
        if (count_ == Capacity) return ServiceDispatchStatus::kRegistryFull;
        entries_[count_++] = Entry{normalized, handler, context};
        return ServiceDispatchStatus::kDispatched;
    }

    ServiceDispatchStatus dispatch(const char* name,
                                   const std::uint8_t* payload,
                                   std::size_t payloadSize) const noexcept {
        std::array<char, 9U> normalized{};
        if (!normalizeName(name, normalized))
            return ServiceDispatchStatus::kInvalidName;
        if (payloadSize > MaxPayloadBytes ||
            (payloadSize != 0U && payload == nullptr))
            return ServiceDispatchStatus::kInvalidPayload;
        for (std::size_t i = 0; i < count_; ++i) {
            if (std::strcmp(entries_[i].name.data(), normalized.data()) == 0)
                return entries_[i].handler(payload, payloadSize,
                        entries_[i].context)
                    ? ServiceDispatchStatus::kDispatched
                    : ServiceDispatchStatus::kHandlerRejected;
        }
        return ServiceDispatchStatus::kUnknownService;
    }

    std::size_t size() const noexcept { return count_; }

private:
    struct Entry {
        std::array<char, 9U> name{};
        ServiceHandler handler = nullptr;
        void* context = nullptr;
    };

    static bool normalizeName(const char* name,
                              std::array<char, 9U>& out) noexcept {
        if (name == nullptr) return false;
        std::size_t length = 0U;
        while (length < 9U && name[length] != '\0') {
            const unsigned char ch = static_cast<unsigned char>(name[length]);
            if (ch < 0x21U || ch > 0x7EU) return false;
            ++length;
        }
        if (length == 0U || length > 8U || name[length] != '\0')
            return false;
        for (std::size_t i = 0; i < length; ++i) out[i] = name[i];
        return true;
    }

    std::array<Entry, Capacity> entries_{};
    std::size_t count_ = 0U;
};

}  // namespace cyber3ds
