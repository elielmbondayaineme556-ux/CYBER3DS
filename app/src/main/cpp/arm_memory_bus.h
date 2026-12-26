#pragma once
#include "input_port.h"
#include "arm9_protection_region.h"
#include <array>
#include <cstddef>
#include <cstdint>
namespace cyber3ds {
// Non-owning bounded test memory. The optional input window is private to
// CYBER3DS and is not a Nintendo 3DS hardware address map.
class ArmMemoryBus final {
public:
    ArmMemoryBus(std::uint8_t* data, std::size_t sizeBytes, const InputPort* inputPort = nullptr, std::uint32_t inputPortBase = 0U, std::uint32_t ramBase = 0U, bool writable = true) noexcept;
    // Maps up to three additional non-overlapping guest banks. Backing storage
    // remains caller-owned; all host and guest ranges are checked.
    bool mapBank(std::uint8_t* data, std::size_t sizeBytes,
                 std::uint32_t base, bool writable) noexcept;
    struct BankMapping {
        std::uint8_t* data;
        std::size_t sizeBytes;
        std::uint32_t base;
        bool writable;
    };
    // All mappings succeed together, or the bus remains unchanged.
    bool mapBanksAtomically(const std::array<BankMapping, 2U>& mappings,
                            std::size_t count) noexcept;
    // Optional normalized ARM9 policy; disabled by default. Caller owns no storage.
    void setArm9Protection(Arm9ProtectionRegion region, Arm9Permissions permissions) noexcept {
        arm9Region_ = region;
        arm9Permissions_ = permissions;
        arm9ProtectionEnabled_ = true;
    }
    void clearArm9Protection() noexcept { arm9ProtectionEnabled_ = false; }
    // Instruction fetch requires a complete mapped backing range.
    bool hasFetchBacking(std::uint32_t address, std::uint32_t width) const noexcept {
        return resolve(address, width, false) != nullptr;
    }
    bool canExecute(std::uint32_t address, std::uint32_t width) const noexcept {
        return (!arm9ProtectionEnabled_ || arm9RegionAllows(arm9Region_, arm9Permissions_, address, width, Arm9Access::Execute)) &&
               resolve(address, width, false) != nullptr;
    }
    bool read8(std::uint32_t address, std::uint8_t& value) const noexcept;
    bool read16(std::uint32_t address, std::uint16_t& value) const noexcept;
    bool read32(std::uint32_t address, std::uint32_t& value) const noexcept;
    bool write8(std::uint32_t address, std::uint8_t value) noexcept;
    bool write16(std::uint32_t address, std::uint16_t value) noexcept;
    bool write32(std::uint32_t address, std::uint32_t value) noexcept;
    bool canWrite32(std::uint32_t address) const noexcept;
    std::size_t sizeBytes() const noexcept;
private:
    struct Bank {
        std::uint8_t* data = nullptr;
        std::size_t size = 0U;
        std::uint32_t base = 0U;
        bool writable = false;
    };
    std::uint8_t* resolve(std::uint32_t address, std::size_t width, bool write) const noexcept;
    bool contains(std::uint32_t address, std::size_t width) const noexcept;
    bool isInputPortWindow(std::uint32_t address, std::size_t width) const noexcept;
    std::uint8_t* data_; std::size_t sizeBytes_;
    const InputPort* inputPort_; std::uint32_t inputPortBase_;
    std::uint32_t ramBase_;
    bool writable_;
    std::array<Bank, 3U> banks_{};
    Arm9ProtectionRegion arm9Region_{};
    Arm9Permissions arm9Permissions_{};
    bool arm9ProtectionEnabled_{false};
};
}
