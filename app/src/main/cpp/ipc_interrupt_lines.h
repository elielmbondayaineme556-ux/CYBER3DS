#pragma once
#include "ipc_notification.h"

namespace cyber3ds {
// Experimental level-sensitive lines. Not a hardware interrupt controller.
// The CPU scheduler must sample these lines; no CPU state is modified here.
class IpcInterruptLines final {
public:
    explicit IpcInterruptLines(const IpcNotification& notification) noexcept
        : notification_(notification) {}
    bool asserted(CpuId cpu) const noexcept {
        return notification_.receivePending(cpu);
    }
private:
    const IpcNotification& notification_;
};
} // namespace cyber3ds
