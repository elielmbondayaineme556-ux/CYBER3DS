#pragma once
#include "arm_exception_stage.h"

namespace cyber3ds {
// Exception entry with separate FIQ R8-R12 and shared non-FIQ registers.
struct ArmExceptionContext {
    ArmExceptionBanks banks{};
    ArmExceptionBank userSystem{};
    std::array<std::uint32_t, 5> fiqR8R12{};
    std::array<std::uint32_t, 5> sharedR8R12{};
};
inline bool enterArmException(ArmCpuState& cpu, ArmExceptionContext& context,
                              const ArmExceptionPlan& plan) noexcept {
    const auto oldMode = cpu.cpsr & 0x1FU;
    const auto newMode = plan.newCpsr & 0x1FU;
    // ARM exception vectors execute in ARM state with IRQ masked. FIQ
    // entry additionally masks FIQ; reject malformed plans before any bank
    // or CPU register is changed.
    const std::uint32_t expectedCpsr = (cpu.cpsr & ~0x3FU) | newMode | 0x80U |
            (newMode == 0x11U ? 0x40U : 0U);
    if (!plan.valid || plan.savedCpsr != cpu.cpsr || !exceptionBank(context.banks, newMode) ||
        (plan.vector & 0x3U) != 0U || plan.newCpsr != expectedCpsr)
        return false;
    ArmExceptionBank* outgoing = exceptionBank(context.banks, oldMode);
    if (!outgoing) {
        if (oldMode != 0x10U && oldMode != 0x1FU) return false;
        outgoing = &context.userSystem;
    }
    if ((oldMode == 0x11U) != (newMode == 0x11U)) {
        auto& outgoingHigh = oldMode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        const auto& incomingHigh = newMode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        for (unsigned i = 0; i < 5; ++i) outgoingHigh[i] = cpu.registers[8 + i];
        for (unsigned i = 0; i < 5; ++i) cpu.registers[8 + i] = incomingHigh[i];
    }
    outgoing->sp = cpu.registers[13];
    outgoing->lr = cpu.registers[14];
    if (!stageExceptionBank(context.banks, plan)) return false;
    const auto* incoming = exceptionBank(context.banks, newMode);
    cpu.registers[13] = incoming->sp;
    cpu.registers[14] = incoming->lr;
    cpu.registers[15] = plan.vector;
    cpu.cpsr = plan.newCpsr;
    return true;
}
// Mode-aware access to architecturally banked general-purpose registers.
// R8-R12 are shared by every non-FIQ mode and banked for FIQ; R13-R14
// use the exception bank or the shared User/System bank. The active mode
// always reads/writes the live CPU registers.
inline bool isSupportedArmRegisterMode(std::uint32_t mode) noexcept {
    return mode == 0x10U || mode == 0x1FU || exceptionBankIndex(mode) >= 0;
}
inline bool readArmBankedRegister(const ArmCpuState& cpu,
        const ArmExceptionContext& context, std::uint32_t mode,
        std::uint8_t index, std::uint32_t& value) noexcept {
    if (index < 8U || index > 14U || !isSupportedArmRegisterMode(mode)) return false;
    const auto activeMode = cpu.cpsr & 0x1FU;
    const bool userSystemAlias = (mode == 0x10U || mode == 0x1FU) &&
            (activeMode == 0x10U || activeMode == 0x1FU);
    if (activeMode == mode || (index >= 13U && userSystemAlias)) {
        value = cpu.registers[index]; return true;
    }
    if (index <= 12U) {
        const bool activeFiq = (cpu.cpsr & 0x1FU) == 0x11U;
        if (mode != 0x11U && !activeFiq) {
            value = cpu.registers[index]; // All non-FIQ modes share R8-R12.
            return true;
        }
        const auto& bank = mode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        value = bank[index - 8U]; return true;
    }
    const int slot = exceptionBankIndex(mode);
    const ArmExceptionBank* bank = slot < 0 ? &context.userSystem : &context.banks.banks[static_cast<unsigned>(slot)];
    value = index == 13U ? bank->sp : bank->lr; return true;
}
inline bool writeArmBankedRegister(ArmCpuState& cpu,
        ArmExceptionContext& context, std::uint32_t mode,
        std::uint8_t index, std::uint32_t value) noexcept {
    if (index < 8U || index > 14U || !isSupportedArmRegisterMode(mode)) return false;
    const auto activeMode = cpu.cpsr & 0x1FU;
    const bool userSystemAlias = (mode == 0x10U || mode == 0x1FU) &&
            (activeMode == 0x10U || activeMode == 0x1FU);
    if (activeMode == mode || (index >= 13U && userSystemAlias)) {
        cpu.registers[index] = value; return true;
    }
    if (index <= 12U) {
        const bool activeFiq = (cpu.cpsr & 0x1FU) == 0x11U;
        if (mode != 0x11U && !activeFiq) {
            cpu.registers[index] = value; // All non-FIQ modes share R8-R12.
            return true;
        }
        auto& bank = mode == 0x11U ? context.fiqR8R12 : context.sharedR8R12;
        bank[index - 8U] = value; return true;
    }
    const int slot = exceptionBankIndex(mode);
    ArmExceptionBank* bank = slot < 0 ? &context.userSystem : &context.banks.banks[static_cast<unsigned>(slot)];
    if (index == 13U) bank->sp = value; else bank->lr = value;
    return true;
}
// External interrupt delivery at an instruction boundary. The caller supplies
// the architecture-specific return address and vector base. Masked interrupts
// are not consumed; pending interrupt controller state belongs to the caller.
enum class ArmInterruptDelivery { kDelivered, kMasked, kInvalidKind, kInvalidState };
inline ArmInterruptDelivery deliverArmInterrupt(ArmCpuState& cpu,
        ArmExceptionContext& context, ArmExceptionKind kind,
        std::uint32_t vectorBase, std::uint32_t returnAddress) noexcept {
    if (kind != ArmExceptionKind::kIrq && kind != ArmExceptionKind::kFiq)
        return ArmInterruptDelivery::kInvalidKind;
    const auto mask = kind == ArmExceptionKind::kIrq ? 0x80U : 0x40U;
    if ((cpu.cpsr & mask) != 0U) return ArmInterruptDelivery::kMasked;
    const auto plan = planArmException(kind, vectorBase, cpu.cpsr, returnAddress);
    return enterArmException(cpu, context, plan)
        ? ArmInterruptDelivery::kDelivered : ArmInterruptDelivery::kInvalidState;
}
} // namespace cyber3ds
