#pragma once
#include "input_port.h"
#include <array>
#include <cstddef>
#include <cstdint>
namespace cyber3ds {
// Non-owning bounded test memory. The optional input window is private to
// CYBER3DS and is not a Nintendo 3DS hardware address map.
class ArmMemoryBus final {
public:
    ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes, const InputPort* inputPort = nullptr, std::uint32_t inputPortBase = 0U, std::uint32_t ramBase = 0U, bool writable = true,
                 bool executable = true) noexcept;
    // Maps up to three additional non-overlapping guest banks. Backing storage
    // remains caller-owned; all host and guest ranges are checked.
    bool mapBank(std::uint8_t* data, std::size_t sizeBytes,
                 std::uint32_t base, bool writable,
                 bool executable = true) noexcept;
    struct BankMapping {
        std::uint8_t* data;
        std::size_t sizeBytes;
        std::uint32_t base;
        bool writable;
        bool executable{true};
    };
    // All mappings succeed together, or the bus remains unchanged.
    bool mapBanksAtomically(const std::array<BankMapping, 2U>& mappings,
                            std::size_t count) noexcept;
    bool read8(std::uint32_t address, std::uint8_t& value) const noexcept;
    bool read16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool read32(std::uint32_t address, std::uint32_t& value) const noexcept;
    bool write8(std::uint32_t address, std::uint8_t value) noexcept;
    bool write16(std::uint32_t address, std::uint16_t value) noexcept;
    bool write32(std::uint32_t address, std::uint32_t value) noexcept;
    bool canWrite32(std::uint32_t address) const noexcept;
    bool fetch16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool fetch32(std::uint32_t address, std::uint32_t& value) const noexcept;
    std::size_t sizeBytes() const noexcept;
private:
    struct Bank {
        std::uint8_t* data = nullptr;
        std::size_t size = 0U;
        std::uint32_t base = 0U;
        bool writable = false;
        bool executable = true;
    };
    std::uint8_t* resolve(std::uint32_t address, std::size_t width, bool write, bool execute = false) const noexcept;
    bool contains(std::uint32_t address, std::size_t width) const noexcept;
    bool isInputPortWindow(std::uint32_t address, std::size_t width) const noexcept;
    std::uint8_t* data_; std::size_t sizeBytes_;
    const InputPort* inputPort_; std::uint32_t inputPortBase_;
    std::uint32_t ramBase_;
    bool writable_;
    bool executable_;
    std::array<Bank, 3U> banks_{};
};
}
