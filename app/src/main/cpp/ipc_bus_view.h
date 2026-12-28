#pragma once
#include "arm_memory_bus.h"
#include "dual_cpu_ipc_registers.h"

namespace cyber3ds {
// Experimental CPU-specific data-access view. This is not the 3DS MMIO map.
// Only aligned 32-bit IPC accesses are supported; instruction fetch stays on RAM.
class IpcBusView final {
public:
    IpcBusView(ArmMemoryBus& memory, DualCpuIpcRegisters& ipc,
               CpuId cpu, std::uint32_t base) noexcept
        : memory_(memory), ipc_(ipc), cpu_(cpu), base_(base) {}

    bool read32(std::uint32_t address, std::uint32_t& value) noexcept {
        if (inWindow(address)) {
            if ((address & 3U) != 0U || (base_ & 3U) != 0U) return false;
            return ipc_.read32(cpu_, address - base_, value);
        }
        return memory_.read32(address, value);
    }
    bool write32(std::uint32_t address, std::uint32_t value) noexcept {
        if (inWindow(address)) {
            if ((address & 3U) != 0U || (base_ & 3U) != 0U) return false;
            return ipc_.write32(cpu_, address - base_, value);
        }
        return memory_.write32(address, value);
    }
private:
    bool inWindow(std::uint32_t address) const noexcept {
        return address >= base_ && address - base_ < 12U;
    }
    ArmMemoryBus& memory_;
    DualCpuIpcRegisters& ipc_;
    CpuId cpu_;
    std::uint32_t base_;
};
} // namespace cyber3ds
