#pragma once

#include "dual_cpu_scheduler.h"

namespace cyber3ds {

// Host-side event latch for bounded ARM9/ARM11 coordination tests.
// This is deliberately not a hardware IPCSYNC/FIFO register implementation.
class DualCpuEventMailbox final {
public:
    // Signal the opposite CPU. Repeated signals coalesce until consumed.
    void signalOther(CpuId sender) noexcept {
        if (sender == CpuId::Arm9) arm11Pending_ = true;
        else arm9Pending_ = true;
    }

    bool pendingFor(CpuId receiver) const noexcept {
        return receiver == CpuId::Arm9 ? arm9Pending_ : arm11Pending_;
    }

    // Consume exactly one latched event for the receiving CPU.
    bool consume(CpuId receiver) noexcept {
        bool& pending = receiver == CpuId::Arm9 ? arm9Pending_ : arm11Pending_;
        if (!pending) return false;
        pending = false;
        return true;
    }

    void reset() noexcept {
        arm9Pending_ = false;
        arm11Pending_ = false;
    }

private:
    bool arm9Pending_{false};
    bool arm11Pending_{false};
};

} // namespace cyber3ds
