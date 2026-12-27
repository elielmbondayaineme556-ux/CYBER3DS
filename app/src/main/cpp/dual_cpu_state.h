#pragma once
#include "arm_exception_entry.h"
#include "dual_cpu_scheduler.h"
#include "dual_cpu_event_mailbox.h"

namespace cyber3ds {
// Independent ARM9/ARM11 architectural and exception state. Memory buses are
// supplied to the execution layer; callers may provide shared backing RAM.
// Hardware address maps, bus arbitration and cycle timing are not modeled.
struct DualInterruptPending {
    bool irq{false};
    bool fiq{false};
};
struct DualCpuState {
    ArmCpuState arm9{};
    ArmCpuState arm11{};
    ArmExceptionContext arm9Exceptions{};
    ArmExceptionContext arm11Exceptions{};
    DualInterruptPending arm9Pending{};
    DualInterruptPending arm11Pending{};
    DualCpuEventMailbox interCpuEvents{};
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

    if (pending.irq) {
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
} // namespace cyber3ds
