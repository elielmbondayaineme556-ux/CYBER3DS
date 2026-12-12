#include "arm_memory_bus.h"

namespace cyber3ds {

ArmMemoryBus::ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes) noexcept
    : data_(data), sizeBytes_(data == nullptr ? 0U : sizeBytes) {}

bool ArmMemoryBus::contains(std::uint32_t address,
                            std::size_t width) const noexcept {
    const std::size_t offset = static_cast<std::size_t>(address);
    return data_ != nullptr && offset <= sizeBytes_ &&
            width <= sizeBytes_ - offset;
}

bool ArmMemoryBus::read8(std::uint32_t address,
                         std::uint8_t& value) const noexcept {
    if (!contains(address, 1U)) return false;
    value = data_[static_cast<std::size_t>(address)];
    return true;
}

bool ArmMemoryBus::read16(std::uint32_t address,
                          std::uint16_t& value) const noexcept {
    if (!contains(address, 2U)) return false;
    const std::size_t offset = static_cast<std::size_t>(address);
    value = static_cast<std::uint16_t>(data_[offset]) |
            static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(data_[offset + 1U]) << 8U);
    return true;
}

bool ArmMemoryBus::read32(std::uint32_t address,
                          std::uint32_t& value) const noexcept {
    if (!contains(address, 4U)) return false;
    const std::size_t offset = static_cast<std::size_t>(address);
    value = static_cast<std::uint32_t>(data_[offset]) |
            (static_cast<std::uint32_t>(data_[offset + 1U]) << 8U) |
            (static_cast<std::uint32_t>(data_[offset + 2U]) << 16U) |
            (static_cast<std::uint32_t>(data_[offset + 3U]) << 24U);
    return true;
}

bool ArmMemoryBus::write8(std::uint32_t address,
                          std::uint8_t value) noexcept {
    if (!contains(address, 1U)) return false;
    data_[static_cast<std::size_t>(address)] = value;
    return true;
}

bool ArmMemoryBus::write16(std::uint32_t address,
                           std::uint16_t value) noexcept {
    if (!contains(address, 2U)) return false;
    const std::size_t offset = static_cast<std::size_t>(address);
    data_[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    data_[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    return true;
}

bool ArmMemoryBus::write32(std::uint32_t address,
                           std::uint32_t value) noexcept {
    if (!contains(address, 4U)) return false;
    const std::size_t offset = static_cast<std::size_t>(address);
    data_[offset] = static_cast<std::uint8_t>(value & 0xFFU);
    data_[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data_[offset + 2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data_[offset + 3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
    return true;
}

std::size_t ArmMemoryBus::sizeBytes() const noexcept {
    return sizeBytes_;
}

}  // namespace cyber3ds
