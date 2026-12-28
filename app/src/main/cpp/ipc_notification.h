#pragma once
#include "dual_cpu_ipc_fifo.h"

namespace cyber3ds {
// Experimental level-sensitive notification model, not hardware IRQ semantics.
// The caller must refresh after FIFO changes; no interrupt controller is wired.
class IpcNotification final {
public:
    explicit IpcNotification(const DualCpuIpcFifo& fifo) noexcept : fifo_(fifo) {}
    void setReceiveEnabled(CpuId cpu, bool enabled) noexcept {
        enabled_[index(cpu)] = enabled;
    }
    bool receivePending(CpuId cpu) const noexcept {
        return enabled_[index(cpu)] && !fifo_.emptyFor(cpu);
    }
    void reset() noexcept { enabled_[0] = false; enabled_[1] = false; }
private:
    static unsigned index(CpuId cpu) noexcept { return cpu == CpuId::Arm9 ? 0U : 1U; }
    const DualCpuIpcFifo& fifo_;
    bool enabled_[2]{false, false};
};
} // namespace cyber3ds
