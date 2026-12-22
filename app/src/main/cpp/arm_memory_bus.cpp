#include "arm_memory_bus.h"

namespace cyber3ds {

ArmMemoryBus::ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes,
                           const InputPort* inputPort,
                           std::uint32_t inputPortBase, std::uint32_t ramBase, bool writable) noexcept
    : data_(data),
      sizeBytes_(data == nullptr ? 0U : sizeBytes),
      inputPort_(inputPort),
      inputPortBase_(inputPortBase), ramBase_(ramBase), writable_(writable) {}

bool ArmMemoryBus::contains(std::uint32_t address,
                            std::size_t width) const noexcept {
    // Reject accesses crossing the 32-bit guest address boundary, even on
    // hosts with a wider size_t. The input registers are a separate,
    // read-only window: partial or overlapping accesses must not alias RAM.
    if (width == 0U || width - 1U > 0xFFFFFFFFU - address) return false;
    if (inputPort_ != nullptr) {
        const std::uint64_t start = address;
        const std::uint64_t end = start + width;
        const std::uint64_t base = inputPortBase_;
        if (start < base + 12U && end > base) return false;
    }
    if (address < ramBase_) return false;
    const std::size_t offset = static_cast<std::size_t>(address - ramBase_);
    return data_ != nullptr && offset <= sizeBytes_ &&
           width <= sizeBytes_ - offset;
}

bool ArmMemoryBus::isInputPortWindow(std::uint32_t address,
                                     std::size_t width) const noexcept {
    if (inputPort_ == nullptr || width != 4U ||
        address < inputPortBase_ || (address & 3U) != 0U) {
        return false;
    }

    const std::uint32_t offset = address - inputPortBase_;
    return offset == InputPort::kButtonsOffset ||
           offset == InputPort::kTouchCoordinatesOffset ||
           offset == InputPort::kTouchStatusOffset;
}

bool ArmMemoryBus::read8(std::uint32_t address,
                         std::uint8_t& value) const noexcept {
    if (!contains(address, 1U)) {
        return false;
    }
    value = data_[static_cast<std::size_t>(address - ramBase_)];
    return true;
}

bool ArmMemoryBus::read16(std::uint32_t address,
                          std::uint16_t& value) const noexcept {
    if (!contains(address, 2U)) {
        return false;
    }
    const std::size_t offset = static_cast<std::size_t>(address - ramBase_);
    value = static_cast<std::uint16_t>(data_[offset]) |
            static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(data_[offset + 1U]) << 8U);
    return true;
}

bool ArmMemoryBus::read32(std::uint32_t address,
                          std::uint32_t& value) const noexcept {
    if (isInputPortWindow(address, 4U)) {
        return inputPort_->read32(address - inputPortBase_, value);
    }
    if (!contains(address, 4U)) {
        return false;
    }

    const std::size_t offset = static_cast<std::size_t>(address - ramBase_);
    value = static_cast<std::uint32_t>(data_[offset]) |
            (static_cast<std::uint32_t>(data_[offset + 1U]) << 8U) |
            (static_cast<std::uint32_t>(data_[offset + 2U]) << 16U) |
            (static_cast<std::uint32_t>(data_[offset + 3U]) << 24U);
    return true;
}

bool ArmMemoryBus::write8(std::uint32_t address,
                          std::uint8_t value) noexcept {
    if (!writable_ || !contains(address, 1U)) {
        return false;
    }
    data_[static_cast<std::size_t>(address - ramBase_)] = value;
    return true;
}

bool ArmMemoryBus::write16(std::uint32_t address,
                           std::uint16_t value) noexcept {
    if (!writable_ || !contains(address, 2U)) {
        return false;
    }
    const std::size_t offset = static_cast<std::size_t>(address - ramBase_);
    data_[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    data_[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    return true;
}

bool ArmMemoryBus::write32(std::uint32_t address,
                           std::uint32_t value) noexcept {
    if (!writable_ || isInputPortWindow(address, 4U) || !contains(address, 4U)) {
        return false;
    }

    const std::size_t offset = static_cast<std::size_t>(address - ramBase_);
    data_[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    data_[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data_[offset + 2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data_[offset + 3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
    return true;
}

bool ArmMemoryBus::canWrite32(std::uint32_t address) const noexcept {
    return writable_ && !isInputPortWindow(address, 4U) && contains(address, 4U);
}

std::size_t ArmMemoryBus::sizeBytes() const noexcept {
    return sizeBytes_;
}

}  // namespace cyber3ds
