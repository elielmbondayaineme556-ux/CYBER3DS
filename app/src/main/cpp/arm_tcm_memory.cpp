#include "arm_tcm_memory.h"

namespace cyber3ds {

Arm946TcmMemory::Arm946TcmMemory(
        std::uint8_t* backing, std::size_t backingSize,
        const Arm946TcmRegion& region) noexcept
    : backing_(backing), backingSize_(backingSize), region_(region) {}

bool Arm946TcmMemory::valid() const noexcept {
    Arm946TcmRegion canonical{};
    if (configureArm946TcmRegion(region_.registerValue, region_.physicalSizeBytes,
                                region_.kind, canonical) != Arm946TcmRegionStatus::kConfigured ||
        canonical.baseAddress != region_.baseAddress ||
        canonical.visibleSizeBytes != region_.visibleSizeBytes) return false;
    // Reject a backing range whose host address arithmetic would wrap.
    if (backing_ == nullptr || backingSize_ == 0U ||
        backingSize_ - 1U > UINTPTR_MAX - reinterpret_cast<std::uintptr_t>(backing_))
        return false;
    return backing_ != nullptr && backingSize_ != 0U &&
           static_cast<std::uint64_t>(backingSize_) ==
               region_.physicalSizeBytes &&
           region_.physicalSizeBytes != 0U &&
           region_.visibleSizeBytes != 0U;
}

bool Arm946TcmMemory::read(std::uint32_t address, std::uint8_t* output,
                           std::size_t width) const noexcept {
    if (!valid() || output == nullptr ||
        !region_.contains(address, width)) return false;

    const std::uint64_t relative =
        static_cast<std::uint64_t>(address) - region_.baseAddress;
    for (std::size_t i = 0U; i < width; ++i) {
        const std::uint64_t physicalOffset =
            (relative + i) % region_.physicalSizeBytes;
        output[i] = backing_[static_cast<std::size_t>(physicalOffset)];
    }
    return true;
}

bool Arm946TcmMemory::write(std::uint32_t address, const std::uint8_t* input,
                            std::size_t width) noexcept {
    if (!valid() || input == nullptr ||
        !region_.contains(address, width)) return false;

    const std::uint64_t relative =
        static_cast<std::uint64_t>(address) - region_.baseAddress;
    for (std::size_t i = 0U; i < width; ++i) {
        const std::uint64_t physicalOffset =
            (relative + i) % region_.physicalSizeBytes;
        backing_[static_cast<std::size_t>(physicalOffset)] = input[i];
    }
    return true;
}

} // namespace cyber3ds
