#pragma once

#include "arm_exception_plan.h"
#include "arm_instruction_fetch.h"
#include "arm_thumb_fetch.h"

namespace cyber3ds {

// Policy boundary: caller supplies the architectural LR and vector base.
// Alignment and wrong-state errors are not silently converted to bus aborts.
inline bool planArmFetchAbort(ArmInstructionFetchStatus status,
        std::uint32_t vectorBase, std::uint32_t cpsr, std::uint32_t lr,
        ArmExceptionPlan& result) noexcept {
    if (status != ArmInstructionFetchStatus::kMemoryOutOfRange &&
        status != ArmInstructionFetchStatus::kExecuteDenied) return false;
    const auto plan = planArmException(ArmExceptionKind::kPrefetchAbort,
                                       vectorBase, cpsr, lr);
    if (!plan.valid || (plan.vector & 3U) != 0U) return false;
    result = plan;
    return true;
}

inline bool planArmFetchAbort(ArmThumbFetchStatus status,
        std::uint32_t vectorBase, std::uint32_t cpsr, std::uint32_t lr,
        ArmExceptionPlan& result) noexcept {
    if (status != ArmThumbFetchStatus::kMemoryOutOfRange &&
        status != ArmThumbFetchStatus::kExecuteDenied) return false;
    const auto plan = planArmException(ArmExceptionKind::kPrefetchAbort,
                                       vectorBase, cpsr, lr);
    if (!plan.valid || (plan.vector & 3U) != 0U) return false;
    result = plan;
    return true;
}

}  // namespace cyber3ds
