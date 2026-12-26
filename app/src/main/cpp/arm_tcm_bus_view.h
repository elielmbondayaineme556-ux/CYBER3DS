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
} // namespace cyber3ds
