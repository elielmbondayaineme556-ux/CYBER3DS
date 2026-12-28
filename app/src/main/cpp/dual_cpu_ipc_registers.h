#pragma once
#include "dual_cpu_ipc_fifo.h"

namespace cyber3ds {
// Prototype register adapter, not the hardware IPC register map.
// The caller owns the FIFO and supplies the identity of the accessing CPU.
class DualCpuIpcRegisters final {
public:
    static constexpr std::uint32_t kStatus = 0U;
    static constexpr std::uint32_t kReceive = 4U;
    static constexpr std::uint32_t kSend = 8U;
    static constexpr std::uint32_t kReceiveEmpty = 1U;
    static constexpr std::uint32_t kSendFull = 2U;

    explicit DualCpuIpcRegisters(DualCpuIpcFifo& fifo) noexcept : fifo_(fifo) {}

    bool read32(CpuId cpu, std::uint32_t offset, std::uint32_t& value) noexcept {
        if (offset == kStatus) {
            value = (fifo_.emptyFor(cpu) ? kReceiveEmpty : 0U) |
                    (fifo_.fullFor(other(cpu)) ? kSendFull : 0U);
            return true;
        }
        if (offset == kReceive) return fifo_.receive(cpu, value);
        return false;
    }

    bool write32(CpuId cpu, std::uint32_t offset, std::uint32_t value) noexcept {
        return offset == kSend && fifo_.send(cpu, value);
    }

private:
    static constexpr CpuId other(CpuId cpu) noexcept {
        return cpu == CpuId::Arm9 ? CpuId::Arm11 : CpuId::Arm9;
    }
    DualCpuIpcFifo& fifo_;
};
} // namespace cyber3ds
