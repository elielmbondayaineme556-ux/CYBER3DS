#include "dual_cpu_ipc_fifo.h"
#include "ipc_notification.h"
#include "ipc_interrupt_lines.h"
#include "dual_cpu_ipc_registers.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    DualCpuIpcFifo fifo{};
    std::uint32_t value = 0xFFFFFFFFU;

    assert(fifo.emptyFor(CpuId::Arm9));
    assert(fifo.emptyFor(CpuId::Arm11));
    assert(!fifo.receive(CpuId::Arm9, value));
    assert(value == 0xFFFFFFFFU);

    // Peek must not consume data or change the output on an empty queue.
    assert(!fifo.peek(CpuId::Arm11, value));
    assert(value == 0xFFFFFFFFU);
    assert(fifo.send(CpuId::Arm9, 0x12345678U));
    assert(fifo.peek(CpuId::Arm11, value));
    assert(value == 0x12345678U);
    assert(fifo.peek(CpuId::Arm11, value));
    assert(fifo.sizeFor(CpuId::Arm11) == 1U);
    assert(fifo.receive(CpuId::Arm11, value));
    assert(value == 0x12345678U);
    assert(fifo.emptyFor(CpuId::Arm11));

    // ARM9 -> ARM11 preserves FIFO order.
    assert(fifo.send(CpuId::Arm9, 0x11223344U));
    assert(fifo.send(CpuId::Arm9, 0xAABBCCDDU));
    assert(fifo.sizeFor(CpuId::Arm11) == 2U);
    assert(fifo.receive(CpuId::Arm11, value));
    assert(value == 0x11223344U);
    assert(fifo.receive(CpuId::Arm11, value));
    assert(value == 0xAABBCCDDU);
    assert(fifo.emptyFor(CpuId::Arm11));

    // Reverse direction is independent.
    assert(fifo.send(CpuId::Arm11, 0x55667788U));
    assert(fifo.emptyFor(CpuId::Arm11));
    assert(fifo.receive(CpuId::Arm9, value));
    assert(value == 0x55667788U);

    // Full FIFO rejects overflow without overwriting queued data.
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i)
        assert(fifo.send(CpuId::Arm9, static_cast<std::uint32_t>(i + 1U)));
    assert(fifo.fullFor(CpuId::Arm11));
    assert(!fifo.send(CpuId::Arm9, 0xDEADBEEFU));
    assert(fifo.sizeFor(CpuId::Arm11) == DualCpuIpcFifo::kCapacity);
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(fifo.receive(CpuId::Arm11, value));
        assert(value == i + 1U);
    }
    assert(fifo.emptyFor(CpuId::Arm11));

    // Ring-buffer wraparound: pop part of the queue, append across the
    // physical end, then verify logical FIFO order is preserved.
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i)
        assert(fifo.send(CpuId::Arm9, static_cast<std::uint32_t>(100U + i)));
    for (std::size_t i = 0U; i < 7U; ++i) {
        assert(fifo.receive(CpuId::Arm11, value));
        assert(value == 100U + i);
    }
    for (std::size_t i = 0U; i < 7U; ++i)
        assert(fifo.send(CpuId::Arm9, static_cast<std::uint32_t>(200U + i)));
    assert(fifo.fullFor(CpuId::Arm11));
    for (std::size_t i = 7U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(fifo.receive(CpuId::Arm11, value));
        assert(value == 100U + i);
    }
    for (std::size_t i = 0U; i < 7U; ++i) {
        assert(fifo.receive(CpuId::Arm11, value));
        assert(value == 200U + i);
    }
    assert(fifo.emptyFor(CpuId::Arm11));

    // Saturating one direction must not block or corrupt the other.
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i)
        assert(fifo.send(CpuId::Arm9, static_cast<std::uint32_t>(300U + i)));
    assert(fifo.fullFor(CpuId::Arm11));
    assert(fifo.emptyFor(CpuId::Arm9));
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i)
        assert(fifo.send(CpuId::Arm11, static_cast<std::uint32_t>(400U + i)));
    assert(fifo.fullFor(CpuId::Arm9));
    assert(!fifo.send(CpuId::Arm11, 0U));
    assert(!fifo.send(CpuId::Arm9, 0U));
    for (std::size_t i = 0U; i < DualCpuIpcFifo::kCapacity; ++i) {
        assert(fifo.receive(CpuId::Arm9, value));
        assert(value == 400U + i);
        assert(fifo.receive(CpuId::Arm11, value));
        assert(value == 300U + i);
    }
    assert(fifo.emptyFor(CpuId::Arm9));
    assert(fifo.emptyFor(CpuId::Arm11));

    // Prototype register adapter: status, direction, and invalid access.
    DualCpuIpcRegisters regs(fifo);
    assert(regs.read32(CpuId::Arm9, regs.kStatus, value));
    assert(value == regs.kReceiveEmpty);
    assert(regs.write32(CpuId::Arm9, regs.kSend, 0xCAFEBABEU));
    assert(regs.read32(CpuId::Arm11, regs.kStatus, value));
    assert(value == 0U);
    assert(!regs.write32(CpuId::Arm11, regs.kReceive, 0U));
    assert(!regs.read32(CpuId::Arm11, regs.kSend, value));
    assert(regs.read32(CpuId::Arm11, regs.kReceive, value));
    assert(value == 0xCAFEBABEU);
    assert(!regs.read32(CpuId::Arm11, regs.kReceive, value));
    assert(value == 0xCAFEBABEU);

    // Reset clears both directions and permits fresh traffic.
    assert(fifo.send(CpuId::Arm9, 7U));
    assert(fifo.send(CpuId::Arm11, 9U));
    fifo.reset();
    assert(fifo.emptyFor(CpuId::Arm9));
    assert(fifo.emptyFor(CpuId::Arm11));
    assert(!fifo.receive(CpuId::Arm9, value));
    assert(!fifo.receive(CpuId::Arm11, value));
    // Level-sensitive receive notification prototype.
    IpcNotification irq(fifo);
    assert(!irq.receivePending(CpuId::Arm11));
    assert(fifo.send(CpuId::Arm9, 11U));
    assert(!irq.receivePending(CpuId::Arm11));
    irq.setReceiveEnabled(CpuId::Arm11, true);
    assert(irq.receivePending(CpuId::Arm11));
    assert(!irq.receivePending(CpuId::Arm9));
    assert(fifo.receive(CpuId::Arm11, value));
    assert(!irq.receivePending(CpuId::Arm11));
    assert(fifo.send(CpuId::Arm9, 12U));
    irq.reset();
    assert(!irq.receivePending(CpuId::Arm11));
    // Interrupt lines reflect notification level independently for each CPU.
    IpcInterruptLines lines(irq);
    assert(!lines.asserted(CpuId::Arm11));
    irq.setReceiveEnabled(CpuId::Arm11, true);
    assert(lines.asserted(CpuId::Arm11)); // queued message survives IRQ reset
    assert(!lines.asserted(CpuId::Arm9));
    assert(fifo.receive(CpuId::Arm11, value));
    assert(!lines.asserted(CpuId::Arm11));
    assert(fifo.send(CpuId::Arm11, 42U));
    irq.setReceiveEnabled(CpuId::Arm9, true);
    assert(lines.asserted(CpuId::Arm9));
    irq.setReceiveEnabled(CpuId::Arm9, false);
    assert(!lines.asserted(CpuId::Arm9));
    assert(!fifo.emptyFor(CpuId::Arm9)); // masking does not discard data
    return 0;
}
