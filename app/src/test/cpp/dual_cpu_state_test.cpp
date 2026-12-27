#include "dual_cpu_state.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuState state{};
    state.cpu(CpuId::Arm9).cpsr = 0x10U;
    state.cpu(CpuId::Arm11).cpsr = 0x30U;
    state.cpu(CpuId::Arm9).registers[13] = 0x100U;
    state.cpu(CpuId::Arm11).registers[13] = 0x200U;
    auto plan = planArmException(ArmExceptionKind::kIrq, 0U,
                                 state.cpu(CpuId::Arm9).cpsr, 0x104U);
    assert(enterArmException(state.cpu(CpuId::Arm9), state.exceptions(CpuId::Arm9), plan));
    assert(state.cpu(CpuId::Arm11).cpsr == 0x30U);
    assert(state.cpu(CpuId::Arm11).registers[13] == 0x200U);
    assert(state.exceptions(CpuId::Arm9).userSystem.sp == 0x100U);
    assert(state.exceptions(CpuId::Arm11).userSystem.sp == 0U);
    auto other = planArmException(ArmExceptionKind::kFiq, 0U,
                                  state.cpu(CpuId::Arm11).cpsr, 0x204U);
    assert(enterArmException(state.cpu(CpuId::Arm11), state.exceptions(CpuId::Arm11), other));
    assert(state.cpu(CpuId::Arm9).registers[14] == 0x104U);
    assert(state.exceptions(CpuId::Arm11).userSystem.sp == 0x200U);

    // Pending interrupt lines are independent: changing one CPU's IRQ/FIQ
    // state must never leak into the other CPU's interrupt state.
    state.pending(CpuId::Arm9).irq = true;
    state.pending(CpuId::Arm9).fiq = false;
    state.pending(CpuId::Arm11).irq = false;
    state.pending(CpuId::Arm11).fiq = true;
    assert(state.pending(CpuId::Arm9).irq);
    assert(!state.pending(CpuId::Arm9).fiq);
    assert(!state.pending(CpuId::Arm11).irq);
    assert(state.pending(CpuId::Arm11).fiq);

    state.pending(CpuId::Arm9).irq = false;
    state.pending(CpuId::Arm11).fiq = false;
    assert(!state.pending(CpuId::Arm9).irq);
    assert(!state.pending(CpuId::Arm11).fiq);

    // Deliver IRQ and FIQ through their own CPU/exception contexts.
    DualCpuState delivery{};
    delivery.cpu(CpuId::Arm9).cpsr = 0x10U;  // User mode, IRQ/FIQ unmasked.
    delivery.cpu(CpuId::Arm11).cpsr = 0x10U;
    delivery.cpu(CpuId::Arm9).registers[15] = 0x1000U;
    delivery.cpu(CpuId::Arm11).registers[15] = 0x2000U;
    assert(deliverArmInterrupt(delivery.cpu(CpuId::Arm9),
        delivery.exceptions(CpuId::Arm9), ArmExceptionKind::kIrq,
        0U, 0x1004U) == ArmInterruptDelivery::kDelivered);
    assert(delivery.cpu(CpuId::Arm9).registers[15] == 0x18U);
    assert((delivery.cpu(CpuId::Arm9).cpsr & 0x1FU) == 0x12U);
    assert(delivery.cpu(CpuId::Arm11).registers[15] == 0x2000U);
    assert(delivery.cpu(CpuId::Arm11).cpsr == 0x10U);

    assert(deliverArmInterrupt(delivery.cpu(CpuId::Arm11),
        delivery.exceptions(CpuId::Arm11), ArmExceptionKind::kFiq,
        0U, 0x2004U) == ArmInterruptDelivery::kDelivered);
    assert(delivery.cpu(CpuId::Arm11).registers[15] == 0x1CU);
    assert((delivery.cpu(CpuId::Arm11).cpsr & 0x1FU) == 0x11U);
    assert(delivery.cpu(CpuId::Arm9).registers[15] == 0x18U);
    assert((delivery.cpu(CpuId::Arm9).cpsr & 0x1FU) == 0x12U);

    // A masked IRQ is deferred without changing that CPU's registers.
    DualCpuState masked{};
    masked.cpu(CpuId::Arm9).cpsr = 0x90U; // IRQ mask set.
    masked.cpu(CpuId::Arm9).registers[15] = 0x3000U;
    assert(deliverArmInterrupt(masked.cpu(CpuId::Arm9),
        masked.exceptions(CpuId::Arm9), ArmExceptionKind::kIrq,
        0U, 0x3004U) == ArmInterruptDelivery::kMasked);
    assert(masked.cpu(CpuId::Arm9).registers[15] == 0x3000U);
    assert(masked.cpu(CpuId::Arm9).cpsr == 0x90U);

    // The dispatcher prioritizes an unmasked FIQ and preserves the IRQ line.
    DualCpuState dispatch{};
    dispatch.cpu(CpuId::Arm9).cpsr = 0x10U;
    dispatch.pending(CpuId::Arm9).irq = true;
    dispatch.pending(CpuId::Arm9).fiq = true;
    assert(dispatchPendingArmInterrupt(dispatch, CpuId::Arm9, 0U, 0x4004U)
        == DualInterruptDispatch::kDelivered);
    assert(!dispatch.pending(CpuId::Arm9).fiq);
    assert(dispatch.pending(CpuId::Arm9).irq);
    assert(dispatch.cpu(CpuId::Arm9).registers[15] == 0x1CU);

    // After returning to an unmasked state, the retained IRQ can be delivered.
    dispatch.cpu(CpuId::Arm9).cpsr = 0x10U;
    assert(dispatchPendingArmInterrupt(dispatch, CpuId::Arm9, 0U, 0x4008U)
        == DualInterruptDispatch::kDelivered);
    assert(!dispatch.pending(CpuId::Arm9).irq);
    assert(dispatch.cpu(CpuId::Arm9).registers[15] == 0x18U);

    // A masked FIQ does not block an unmasked IRQ.
    dispatch.cpu(CpuId::Arm11).cpsr = 0x50U; // FIQ masked, IRQ unmasked.
    dispatch.pending(CpuId::Arm11).fiq = true;
    dispatch.pending(CpuId::Arm11).irq = true;
    assert(dispatchPendingArmInterrupt(dispatch, CpuId::Arm11, 0U, 0x5004U)
        == DualInterruptDispatch::kDelivered);
    assert(dispatch.pending(CpuId::Arm11).fiq);
    assert(!dispatch.pending(CpuId::Arm11).irq);
    assert(dispatch.cpu(CpuId::Arm11).registers[15] == 0x18U);

    // A masked IRQ remains pending and leaves the target CPU untouched.
    DualCpuState deferred{};
    deferred.cpu(CpuId::Arm9).cpsr = 0x90U;
    deferred.cpu(CpuId::Arm9).registers[15] = 0x8000U;
    deferred.pending(CpuId::Arm9).irq = true;
    assert(dispatchPendingArmInterrupt(deferred, CpuId::Arm9, 0U, 0x8004U)
        == DualInterruptDispatch::kMasked);
    assert(deferred.pending(CpuId::Arm9).irq);
    assert(deferred.cpu(CpuId::Arm9).registers[15] == 0x8000U);
    assert(deferred.cpu(CpuId::Arm9).cpsr == 0x90U);

    // The dual-CPU state owns an independent host-side event mailbox.
    deferred.interCpuEvents.signalOther(CpuId::Arm9);
    assert(deferred.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(!deferred.interCpuEvents.pendingFor(CpuId::Arm9));
    assert(deferred.interCpuEvents.consume(CpuId::Arm11));
    assert(!deferred.interCpuEvents.pendingFor(CpuId::Arm11));

    // An ARM9 event raises a distinct IRQ source on ARM11. The IRQ source
    // remains level-pending until the receiver acknowledges the mailbox.
    DualCpuState ipc{};
    ipc.cpu(CpuId::Arm9).cpsr = 0x10U;
    ipc.cpu(CpuId::Arm11).cpsr = 0x10U;
    ipc.cpu(CpuId::Arm11).registers[15] = 0x6000U;
    signalInterCpuEvent(ipc, CpuId::Arm9);
    assert(ipc.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(ipc.pending(CpuId::Arm11).interCpuIrq);
    assert(!ipc.pending(CpuId::Arm9).interCpuIrq);
    assert(dispatchPendingArmInterrupt(ipc, CpuId::Arm11, 0U, 0x6004U)
        == DualInterruptDispatch::kDelivered);
    assert(ipc.cpu(CpuId::Arm11).registers[15] == 0x18U);
    assert(ipc.pending(CpuId::Arm11).interCpuIrq);
    assert(ipc.interCpuEvents.pendingFor(CpuId::Arm11));
    // An unrelated IRQ remains pending when the mailbox event is acknowledged.
    ipc.pending(CpuId::Arm11).irq = true;
    assert(acknowledgeInterCpuEvent(ipc, CpuId::Arm11));
    assert(!ipc.pending(CpuId::Arm11).interCpuIrq);
    assert(ipc.pending(CpuId::Arm11).irq);
    assert(!ipc.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(!acknowledgeInterCpuEvent(ipc, CpuId::Arm11));

    // FIFO writes and event IRQs are connected in both directions. The
    // notification remains asserted until the receiver drains its inbox.
    DualCpuState messageBus{};
    std::uint32_t message = 0U;
    assert(sendInterCpuMessage(messageBus, CpuId::Arm9, 0x12345678U));
    assert(sendInterCpuMessage(messageBus, CpuId::Arm9, 0x90ABCDEFU));
    assert(messageBus.pending(CpuId::Arm11).interCpuIrq);
    assert(messageBus.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(receiveInterCpuMessage(messageBus, CpuId::Arm11, message));
    assert(message == 0x12345678U);
    assert(messageBus.pending(CpuId::Arm11).interCpuIrq);
    assert(receiveInterCpuMessage(messageBus, CpuId::Arm11, message));
    assert(message == 0x90ABCDEFU);
    assert(!messageBus.pending(CpuId::Arm11).interCpuIrq);
    assert(!messageBus.interCpuEvents.pendingFor(CpuId::Arm11));
    assert(!receiveInterCpuMessage(messageBus, CpuId::Arm11, message));

    assert(sendInterCpuMessage(messageBus, CpuId::Arm11, 0xCAFEBABEU));
    assert(messageBus.pending(CpuId::Arm9).interCpuIrq);
    assert(receiveInterCpuMessage(messageBus, CpuId::Arm9, message));
    assert(message == 0xCAFEBABEU);
    assert(!messageBus.pending(CpuId::Arm9).interCpuIrq);
}
