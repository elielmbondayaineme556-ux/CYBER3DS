#pragma once
#include "arm_exception_banks.h"
#include "arm_exception_plan.h"

namespace cyber3ds {
// Prepare an exception destination bank without modifying the active CPU.
// The caller must later save the outgoing bank and restore the destination.
inline bool stageExceptionBank(ArmExceptionBanks& banks,
                               const ArmExceptionPlan& plan) noexcept {
    auto* bank = exceptionBank(banks, plan.newCpsr);
    if (!bank) return false;
    bank->lr = plan.returnAddress;
    bank->spsr = plan.savedCpsr;
    return true;
}
} // namespace cyber3ds
