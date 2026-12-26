#pragma once
#include "arm_fetch_abort_plan.h"
#include "arm_exception_entry.h"

namespace cyber3ds {
// The caller supplies the architectural return address and vector base.
// Non-fault fetch statuses leave CPU and bank context untouched.
template<class FetchStatus>
inline bool enterArmFetchAbort(FetchStatus status, std::uint32_t vectorBase,
        std::uint32_t returnAddress, ArmCpuState& cpu,
        ArmExceptionContext& context) noexcept {
    ArmExceptionPlan plan{};
    if (!planArmFetchAbort(status, vectorBase, cpu.cpsr, returnAddress, plan))
        return false;
    return enterArmException(cpu, context, plan);
}
} // namespace cyber3ds
