#pragma once

#include "arm_condition.h"
#include "arm_cpu_state.h"

namespace cyber3ds {

// Copies only CPSR N/Z/C/V into the condition evaluator's input.
ArmConditionFlags readArmConditionFlags(const ArmCpuState& state) noexcept;

// Evaluates a condition against the current CPSR flags; no CPU state is changed.
bool evaluateArmConditionForState(std::uint8_t condition,
                                 const ArmCpuState& state) noexcept;

}  // namespace cyber3ds
