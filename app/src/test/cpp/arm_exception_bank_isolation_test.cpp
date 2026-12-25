#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmExceptionBanks banks{};
    const unsigned modes[] = {0x11U, 0x12U, 0x13U, 0x17U, 0x1BU};
    for (unsigned i = 0; i < 5; ++i) {
        auto* bank = exceptionBank(banks, modes[i]);
        assert(bank);
        bank->sp = 0x1000U + i;
        bank->lr = 0x2000U + i;
        bank->spsr = 0x3000U + i;
    }
    for (unsigned i = 0; i < 5; ++i) {
        auto* bank = exceptionBank(banks, modes[i]);
        assert(bank && bank->sp == 0x1000U + i);
        assert(bank->lr == 0x2000U + i && bank->spsr == 0x3000U + i);
    }
    assert(!exceptionBank(banks, 0x10U));
    assert(!exceptionBank(banks, 0x1FU));
    assert(!exceptionBank(banks, 0U));
    // Full CPSR values retain valid mode bits alongside flags and T state.
    assert(exceptionBankIndex(0x31U) == 0); // FIQ + Thumb state
    assert(exceptionBankIndex(0x92U) == 1); // IRQ + IRQ mask
    // Invalid architectural mode fields remain rejected.
    assert(exceptionBankIndex(0x16U) == -1);
    assert(exceptionBankIndex(0x36U) == -1);
    assert(exceptionBankIndex(0x96U) == -1);
    assert(!exceptionBank(banks, 0x36U));

    // Exhaustively verify all 32 architectural mode-field encodings.
    // Only the five exception modes own a dedicated bank.
    for (std::uint32_t mode = 0U; mode < 32U; ++mode) {
        const int expected = mode == 0x11U ? 0 :
                mode == 0x12U ? 1 :
                mode == 0x13U ? 2 :
                mode == 0x17U ? 3 :
                mode == 0x1BU ? 4 : -1;
        assert(exceptionBankIndex(mode) == expected);
        // CPSR flags and the Thumb bit must not alter bank selection.
        assert(exceptionBankIndex(mode | 0xF00000E0U) == expected);
    }
    // Exercise every exception-mode to exception-mode transition.
    const unsigned transitionModes[] = {
        0x11U, 0x12U, 0x13U, 0x17U, 0x1BU
    };
    for (unsigned sourceIndex = 0; sourceIndex < 5; ++sourceIndex) {
        for (unsigned targetIndex = 0; targetIndex < 5; ++targetIndex) {
            const auto sourceMode = transitionModes[sourceIndex];
            const auto targetMode = transitionModes[targetIndex];
            ArmCpuState cpu{};
            ArmExceptionContext context{};
            cpu.cpsr = 0x1FU; // Start in System mode.
            cpu.registers[13] = 0x100000U + sourceIndex;
            cpu.registers[14] = 0x200000U + sourceIndex;

            const auto sourceKind =
                    sourceMode == 0x11U ? ArmExceptionKind::kFiq :
                    sourceMode == 0x12U ? ArmExceptionKind::kIrq :
                    sourceMode == 0x13U ? ArmExceptionKind::kSoftwareInterrupt :
                    sourceMode == 0x17U ? ArmExceptionKind::kDataAbort :
                                          ArmExceptionKind::kUndefined;
            const auto sourcePlan = planArmException(
                    sourceKind, 0U, cpu.cpsr, 0x300000U);
            assert(enterArmException(cpu, context, sourcePlan));

            const auto activeSp = 0x400000U + sourceIndex;
            const auto activeLr = 0x500000U + sourceIndex;
            cpu.registers[13] = activeSp;
            cpu.registers[14] = activeLr;

            const auto targetSp = 0x600000U + targetIndex;
            if (sourceMode != targetMode) {
                auto* targetBank = exceptionBank(context.banks, targetMode);
                assert(targetBank != nullptr);
                targetBank->sp = targetSp;
                targetBank->lr = 0x700000U + targetIndex;
            }

            const auto transitionReturn = 0x800000U + targetIndex * 4U;
            const auto targetPlan = planArmException(
                    targetMode == 0x11U ? ArmExceptionKind::kFiq :
                    targetMode == 0x12U ? ArmExceptionKind::kIrq :
                    targetMode == 0x13U ? ArmExceptionKind::kSoftwareInterrupt :
                    targetMode == 0x17U ? ArmExceptionKind::kDataAbort :
                                          ArmExceptionKind::kUndefined,
                    0U, cpu.cpsr, transitionReturn);
            auto adjustedTargetPlan = targetPlan;
            adjustedTargetPlan.newCpsr =
                    (adjustedTargetPlan.newCpsr & ~0x1FU) | targetMode;
            assert(enterArmException(cpu, context, adjustedTargetPlan));

            const auto* savedSource = exceptionBank(context.banks, sourceMode);
            assert(savedSource != nullptr);
            assert(savedSource->sp == activeSp);
            if (sourceMode == targetMode) {
                // Same-mode entry reuses the active banked LR, as hardware does.
                assert(savedSource->lr == transitionReturn);
                assert(cpu.registers[13] == activeSp);
            } else {
                assert(savedSource->lr == activeLr);
                assert(cpu.registers[13] == targetSp);
            }
            assert(cpu.registers[14] == transitionReturn);

            assert(returnFromArmException(cpu, context, 0x900003U));
            assert((cpu.cpsr & 0x1FU) == sourceMode);
            assert(cpu.registers[13] == activeSp);
            assert(cpu.registers[14] ==
                    (sourceMode == targetMode ? transitionReturn : activeLr));
        }
    }

    // Mode-aware access to active, FIQ, exception, and User/System banks.
    ArmCpuState bankedCpu{};
    ArmExceptionContext bankedContext{};
    bankedCpu.cpsr = 0x13U;
    bankedCpu.registers[8] = 0x8888U;
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x11U, 8U, 0xF008U));
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x11U, 13U, 0xF013U));
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x12U, 13U, 0x1200U));
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x10U, 14U, 0x100EU));
    std::uint32_t bankedValue = 0U;
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x13U, 8U, bankedValue) && bankedValue == 0x8888U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x10U, 8U, bankedValue) && bankedValue == 0x8888U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x11U, 8U, bankedValue) && bankedValue == 0xF008U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x11U, 13U, bankedValue) && bankedValue == 0xF013U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x12U, 13U, bankedValue) && bankedValue == 0x1200U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x10U, 14U, bankedValue) && bankedValue == 0x100EU);
    assert(!readArmBankedRegister(bankedCpu, bankedContext, 0x16U, 13U, bankedValue));
    assert(!writeArmBankedRegister(bankedCpu, bankedContext, 0x13U, 15U, 0U));
    assert(!writeArmBankedRegister(bankedCpu, bankedContext, 0x16U, 13U, 0U));
    // User and System modes share their R13/R14 bank in both directions.
    bankedCpu.cpsr = 0x1FU;
    bankedCpu.registers[13] = 0x5151U;
    bankedCpu.registers[14] = 0x6161U;
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x10U, 13U, bankedValue) && bankedValue == 0x5151U);
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x10U, 14U, bankedValue) && bankedValue == 0x6161U);
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x10U, 13U, 0x7171U));
    assert(bankedCpu.registers[13] == 0x7171U);
    bankedCpu.cpsr = 0x10U;
    assert(readArmBankedRegister(bankedCpu, bankedContext, 0x1FU, 13U, bankedValue) && bankedValue == 0x7171U);
    assert(writeArmBankedRegister(bankedCpu, bankedContext, 0x1FU, 14U, 0x8181U));
    assert(bankedCpu.registers[14] == 0x8181U);


    // Exception return must exchange R8-R12 only when crossing FIQ.
    ArmCpuState returnCpu{};
    ArmExceptionContext returnContext{};
    returnCpu.cpsr = 0x12U; // IRQ, non-FIQ bank active.
    auto* irqBank = exceptionBank(returnContext.banks, 0x12U);
    auto* fiqBank = exceptionBank(returnContext.banks, 0x11U);
    assert(irqBank && fiqBank);
    irqBank->spsr = 0x11U; // Return to FIQ.
    fiqBank->sp = 0xF013U;
    fiqBank->lr = 0xF014U;
    for (unsigned i = 0; i < 5; ++i) {
        returnCpu.registers[8U + i] = 0xA000U + i;
        returnContext.fiqR8R12[i] = 0xB000U + i;
    }
    assert(returnFromArmException(returnCpu, returnContext, 0x100U));
    assert((returnCpu.cpsr & 0x1FU) == 0x11U);
    assert(returnCpu.registers[13] == 0xF013U && returnCpu.registers[14] == 0xF014U);
    for (unsigned i = 0; i < 5; ++i) {
        assert(returnContext.sharedR8R12[i] == 0xA000U + i);
        assert(returnCpu.registers[8U + i] == 0xB000U + i);
    }

    // Returning from FIQ to System restores the saved shared R8-R12 bank.
    fiqBank->spsr = 0xA000003FU; // System + Thumb, preserving N/C flags.
    returnContext.userSystem.sp = 0x5100U;
    returnContext.userSystem.lr = 0x5200U;
    for (unsigned i = 0; i < 5; ++i) returnCpu.registers[8U + i] = 0xC000U + i;
    assert(returnFromArmException(returnCpu, returnContext, 0x203U));
    assert(returnCpu.cpsr == 0xA000003FU);
    assert(returnCpu.registers[15] == 0x202U); // Thumb return aligns to 2 bytes.
    assert(returnCpu.registers[13] == 0x5100U && returnCpu.registers[14] == 0x5200U);
    for (unsigned i = 0; i < 5; ++i) {
        assert(returnContext.fiqR8R12[i] == 0xC000U + i);
        assert(returnCpu.registers[8U + i] == 0xA000U + i);
    }

}
