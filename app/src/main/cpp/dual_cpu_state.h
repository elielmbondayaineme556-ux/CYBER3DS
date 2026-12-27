#pragma once
#include "arm_exception_entry.h"
#include "dual_cpu_scheduler.h"
#include "dual_cpu_event_mailbox.h"
#include "dual_cpu_ipc_fifo.h"

namespace cyber3ds {
// Independent ARM9/ARM11 architectural and exception state. Memory buses are
// supplied to the execution layer; callers may provide shared backing RAM.
// Hardware address maps, bus arbitration and cycle timing are not modeled.
struct DualInterruptPending {
    bool irq{false};
    bool fiq{false};
    bool interCpuIrq{false};
};
struct DualCpuState {
    ArmCpuState arm9{};
    ArmCpuState arm11{};
    ArmExceptionContext arm9Exceptions{};
    ArmExceptionContext arm11Exceptions{};
    DualInterruptPending arm9Pending{};
    DualInterruptPending arm11Pending{};
    DualCpuEventMailbox interCpuEvents{};
    DualCpuIpcFifo ipcFifo{};
    DualInterruptPending& pending(CpuId id) noexcept {
        return id == CpuId::Arm9 ? arm9Pending : arm11Pending;
    }
    ArmCpuState& cpu(CpuId id) noexcept {
        return id == CpuId::Arm9 ? arm9 : arm11;
    }
    ArmExceptionContext& exceptions(CpuId id) noexcept {
        return id == CpuId::Arm9 ? arm9Exceptions : arm11Exceptions;
    }
};

enum class DualInterruptDispatch {
    kNoPending,
    kDelivered,
    kMasked,
    kInvalidState
};

// Dispatch at an instruction boundary. FIQ has priority when unmasked;
// pending lines are cleared only after successful exception entry.
inline DualInterruptDispatch dispatchPendingArmInterrupt(
        DualCpuState& state, CpuId id, std::uint32_t vectorBase,
        std::uint32_t returnAddress) noexcept {
    auto& pending = state.pending(id);
    auto& cpu = state.cpu(id);
    auto& exceptions = state.exceptions(id);

    if (pending.fiq && (cpu.cpsr & 0x40U) == 0U) {
        const auto result = deliverArmInterrupt(
            cpu, exceptions, ArmExceptionKind::kFiq, vectorBase, returnAddress);
        if (result == ArmInterruptDelivery::kDelivered) {
            pending.fiq = false;
            return DualInterruptDispatch::kDelivered;
        }
        return DualInterruptDispatch::kInvalidState;
    }

    if (pending.irq || pending.interCpuIrq) {
        const auto result = deliverArmInterrupt(
            cpu, exceptions, ArmExceptionKind::kIrq, vectorBase, returnAddress);
        if (result == ArmInterruptDelivery::kDelivered) {
            pending.irq = false;
            return DualInterruptDispatch::kDelivered;
        }
        if (result == ArmInterruptDelivery::kMasked)
            return DualInterruptDispatch::kMasked;
        return DualInterruptDispatch::kInvalidState;
    }

    if (pending.fiq) return DualInterruptDispatch::kMasked;
    return DualInterruptDispatch::kNoPending;
}

// Convert a mailbox notification into a distinct pending IRQ source for the
// receiving CPU. This is a prototype host-side interrupt route, not a claim
// about the retail 3DS IPCSYNC register encoding.
inline void signalInterCpuEvent(DualCpuState& state, CpuId sender) noexcept {
    state.interCpuEvents.signalOther(sender);
    const CpuId receiver = sender == CpuId::Arm9 ? CpuId::Arm11 : CpuId::Arm9;
    state.pending(receiver).interCpuIrq = true;
}

// Guest-side acknowledgement consumes the mailbox event. It does not clear
// unrelated IRQ sources and does not bypass the CPU's interrupt mask.
inline bool acknowledgeInterCpuEvent(DualCpuState& state, CpuId receiver) noexcept {
    const bool consumed = state.interCpuEvents.consume(receiver);
    if (consumed) state.pending(receiver).interCpuIrq = false;
    return consumed;
}
// Queue one word for the opposite CPU and raise its coalesced event IRQ.
// A full FIFO rejects the write and does not generate a notification.
inline bool sendInterCpuMessage(
        DualCpuState& state, CpuId sender, std::uint32_t value) noexcept {
    if (!state.ipcFifo.send(sender, value)) return false;
    signalInterCpuEvent(state, sender);
    return true;
}

// Drain one word. Keep the event asserted while more words remain queued;
// acknowledge the event only after the receiver has drained its inbox.
inline bool receiveInterCpuMessage(
        DualCpuState& state, CpuId receiver, std::uint32_t& value) noexcept {
    if (!state.ipcFifo.receive(receiver, value)) return false;
    if (state.ipcFifo.emptyFor(receiver))
        acknowledgeInterCpuEvent(state, receiver);
    return true;
}

} // namespace cyber3ds
