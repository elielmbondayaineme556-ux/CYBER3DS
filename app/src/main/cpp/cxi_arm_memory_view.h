#pragma once
#include "arm_memory_bus.h"
#include "cxi_process_image_loader.h"

namespace cyber3ds {

// Bounded test bridge for a staged CXI image. No guest MMU or kernel is
// implemented here. The caller retains ownership of the image backing.
class CxiArmMemoryView final {
public:
    CxiArmMemoryView(const CxiLoadedProcessImage& image,
                     std::uint8_t* bytes, std::size_t capacity) noexcept
        : bus_(nullptr, 0U) {
        if (!bytes || image.codeBytes == 0U || image.codeBytes > capacity ||
            image.bssOffsetBytes != image.codeBytes ||
            image.bssBytes > capacity - image.codeBytes) return;
        const auto start = reinterpret_cast<std::uintptr_t>(bytes);
        const std::size_t total = image.codeBytes + image.bssBytes;
        if (total > UINTPTR_MAX - start) return;
        std::size_t offset = 0U;
        std::array<ArmMemoryBus::BankMapping, 2U> banks{};
        std::size_t count = 0U;
        // Validate every segment before publishing any mapping.
        for (std::size_t i = 0U; i < image.segments.size(); ++i) {
            const auto& s = image.segments[i];
            if (s.imageOffsetBytes != offset || s.byteSize > image.codeBytes - offset)
                return;
            offset += s.byteSize;
            if (s.byteSize == 0U) continue;
            if ((s.virtualAddress & 0xFFFU) != 0U || s.virtualAddress == 0U ||
                static_cast<std::uint64_t>(s.virtualAddress) + s.byteSize > 0x100000000ULL)
                return;
            for (std::size_t j = 0U; j < i; ++j) {
                const auto& p = image.segments[j];
                if (p.byteSize && s.virtualAddress < static_cast<std::uint64_t>(p.virtualAddress) + p.byteSize &&
                    p.virtualAddress < static_cast<std::uint64_t>(s.virtualAddress) + s.byteSize)
                    return;
            }
        }
        if (offset != image.codeBytes) return;
        const auto& data = image.segments[2U];
        if (image.bssBytes &&
            (data.byteSize == 0U ||
             static_cast<std::uint64_t>(data.virtualAddress) + data.byteSize != image.bssVirtualAddress ||
             static_cast<std::uint64_t>(image.bssVirtualAddress) + image.bssBytes > 0x100000000ULL))
            return;
        // The bus has three optional banks; use the first segment as its
        // read-only base, then map the other two. Reconstruct only after checks.
        const auto& text = image.segments[0U];
        if (!text.byteSize) return;
        if (image.bssBytes) {
            for (std::size_t i = 0U; i < 2U; ++i) {
                const auto& s = image.segments[i];
                if (s.byteSize && s.virtualAddress < static_cast<std::uint64_t>(image.bssVirtualAddress) + image.bssBytes &&
                    image.bssVirtualAddress < static_cast<std::uint64_t>(s.virtualAddress) + s.byteSize)
                    return;
            }
        }
        for (std::size_t i = 1U; i < 3U; ++i) {
            const auto& s = image.segments[i];
            if (!s.byteSize) continue;
            banks[count++] = {bytes + s.imageOffsetBytes,
                static_cast<std::size_t>(s.byteSize) + (i == 2U ? image.bssBytes : 0U),
                s.virtualAddress, i == 2U};
        }
        // ArmMemoryBus is non-owning; assign a fully validated candidate.
        ArmMemoryBus candidate(bytes, text.byteSize, nullptr, 0U, text.virtualAddress, false);
        if (!candidate.mapBanksAtomically(banks, count)) return;
        bus_ = candidate;
        valid_ = true;
    }
    bool valid() const noexcept { return valid_; }
    ArmMemoryBus& bus() noexcept { return bus_; }
private:
    ArmMemoryBus bus_;
    bool valid_{false};
};
} // namespace cyber3ds
