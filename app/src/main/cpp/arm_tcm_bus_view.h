#pragma once
#include "arm_memory_bus.h"
#include "arm_tcm_access.h"

namespace cyber3ds {
// Experimental read routing adapter. The caller supplies CP15 enable
// state and keeps the bus and TCM views alive. Not yet wired into the CPU.
class ArmTcmBusReadView final {
public:
    ArmTcmBusReadView(const ArmMemoryBus& bus, const Arm946TcmMemory* instruction,
                      const Arm946TcmMemory* data, bool instructionEnabled,
                      bool dataEnabled) noexcept
        : bus_(bus), instruction_(instruction), data_(data),
          instructionEnabled_(instructionEnabled), dataEnabled_(dataEnabled) {}

    // Fetch helpers enforce instruction alignment and never modify the output
    // on failure. Instruction-set state remains the caller's responsibility.
    bool fetchA32(std::uint32_t address, std::uint32_t& value) const noexcept {
        return (address & 3U) == 0U &&
               read32(ArmTcmAccessKind::kInstruction, address, value);
    }
    bool fetchThumb(std::uint32_t address, std::uint16_t& value) const noexcept {
        return (address & 1U) == 0U &&
               read16(ArmTcmAccessKind::kInstruction, address, value);
    }

    bool read8(ArmTcmAccessKind kind, std::uint32_t address,
               std::uint8_t& value) const noexcept {
        if (kind != ArmTcmAccessKind::kInstruction && kind != ArmTcmAccessKind::kData) return false;
        const auto* tcm = selectArmTcmRead(kind, instructionEnabled_, dataEnabled_,
                                           instruction_, data_, address, 1U);
        return tcm ? tcm->read(address, &value, 1U) : bus_.read8(address, value);
    }
    bool read16(ArmTcmAccessKind kind, std::uint32_t address,
                std::uint16_t& value) const noexcept {
        if (kind != ArmTcmAccessKind::kInstruction && kind != ArmTcmAccessKind::kData) return false;
        const auto* tcm = selectArmTcmRead(kind, instructionEnabled_, dataEnabled_,
                                           instruction_, data_, address, 2U);
        if (!tcm) return bus_.read16(address, value);
        std::uint8_t bytes[2]{};
        if (!tcm->read(address, bytes, 2U)) return false;
        value = static_cast<std::uint16_t>(bytes[0] | (static_cast<std::uint16_t>(bytes[1]) << 8U));
        return true;
    }

    bool read32(ArmTcmAccessKind kind, std::uint32_t address,
                std::uint32_t& value) const noexcept {
        if (kind != ArmTcmAccessKind::kInstruction &&
            kind != ArmTcmAccessKind::kData) return false;
        const auto* tcm = selectArmTcmRead(kind, instructionEnabled_, dataEnabled_,
                                           instruction_, data_, address, 4U);
        if (!tcm) return bus_.read32(address, value);
        std::uint8_t bytes[4]{};
        if (!tcm->read(address, bytes, 4U)) return false;
        value = static_cast<std::uint32_t>(bytes[0]) |
                (static_cast<std::uint32_t>(bytes[1]) << 8U) |
                (static_cast<std::uint32_t>(bytes[2]) << 16U) |
                (static_cast<std::uint32_t>(bytes[3]) << 24U);
        return true;
    }
private:
    const ArmMemoryBus& bus_;
    const Arm946TcmMemory* instruction_;
    const Arm946TcmMemory* data_;
    bool instructionEnabled_;
    bool dataEnabled_;
};
// Experimental data-write routing. Instruction TCM is never selected for
// data writes. CP15 load-mode and CPU integration remain the caller's job.
class ArmTcmBusWriteView final {
public:
    ArmTcmBusWriteView(ArmMemoryBus& bus, Arm946TcmMemory* data,
                       bool dataEnabled) noexcept
        : bus_(bus), data_(data), dataEnabled_(dataEnabled) {}

    bool canWrite32(std::uint32_t address) const noexcept {
        const auto* selected = selectArmTcmRead(ArmTcmAccessKind::kData,
                false, dataEnabled_, nullptr, data_, address, 4U);
        return selected ? selected->contains(address, 4U) : bus_.canWrite32(address);
    }
    bool write8(std::uint32_t address, std::uint8_t value) noexcept {
        const auto* selected = selectArmTcmRead(ArmTcmAccessKind::kData,
                false, dataEnabled_, nullptr, data_, address, 1U);
        return selected ? data_->write(address, &value, 1U) : bus_.write8(address, value);
    }
    bool write16(std::uint32_t address, std::uint16_t value) noexcept {
        const auto* selected = selectArmTcmRead(ArmTcmAccessKind::kData,
                false, dataEnabled_, nullptr, data_, address, 2U);
        if (!selected) return bus_.write16(address, value);
        const std::uint8_t bytes[] = {static_cast<std::uint8_t>(value),
            static_cast<std::uint8_t>(value >> 8U)};
        return data_->write(address, bytes, 2U);
    }
    bool write32(std::uint32_t address, std::uint32_t value) noexcept {
        const auto* selected = selectArmTcmRead(ArmTcmAccessKind::kData,
                false, dataEnabled_, nullptr, data_, address, 4U);
        if (!selected) return bus_.write32(address, value);
        const std::uint8_t bytes[] = {
            static_cast<std::uint8_t>(value),
            static_cast<std::uint8_t>(value >> 8U),
            static_cast<std::uint8_t>(value >> 16U),
            static_cast<std::uint8_t>(value >> 24U)};
        return data_->write(address, bytes, 4U);
    }
private:
    ArmMemoryBus& bus_;
    Arm946TcmMemory* data_;
    bool dataEnabled_;
};
} // namespace cyber3ds
