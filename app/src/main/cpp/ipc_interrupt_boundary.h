#pragma once
#include "ipc_interrupt_lines.h"
#include "dual_cpu_step.h"

namespace cyber3ds {
// Combine an external interrupt sample with the IPC receive level.
// The caller must supply the architecture-correct return address and vector.
// This adapter does not install a hardware interrupt controller.
inline DualCpuBoundary withIpcInterrupt(
        DualCpuBoundary boundary, CpuId cpu,
        const IpcInterruptLines& ipc) noexcept {
    boundary.lines.irq = boundary.lines.irq || ipc.asserted(cpu);
    return boundary;
}
} // namespace cyber3ds
