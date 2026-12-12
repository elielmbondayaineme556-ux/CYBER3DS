#pragma once

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Non-owning, bounded little-endian memory view for isolated CPU tests.
// The caller owns the buffer and must keep it alive while this object is used.
// This is not a Nintendo 3DS physical/virtual memory map.
class ArmMemoryBus final {
public:
    ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes) noexcept;

    bool read8(std::uint32_t address, std::uint8_t& value) const noexcept;
    bool read16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool read32(std::uint32_t address, std::uint32_t& value) const noexcept;

    bool write8(std::uint32_t address, std::uint8_t value) noexcept;
    bool write16(std::uint32_t address, std::uint16_t value) noexcept;
    bool write32(std::uint32_t address, std::uint32_t value) noexcept;

    std::size_t sizeBytes() const noexcept;

private:
    bool contains(std::uint32_t address, std::size_t width) const noexcept;

    std::uint8_t* data_;
    std::size_t sizeBytes_;
};

}  // namespace cyber3ds
