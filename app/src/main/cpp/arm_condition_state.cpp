#include "arm_condition_state.h"

namespace cyber3ds {

ArmConditionFlags readArmConditionFlags(const ArmCpuState& state) noexcept {
    return {
        readArmStatusFlag(state, ArmStatusFlag::Negative),
        readArmStatusFlag(state, ArmStatusFlag::Zero),
        readArmStatusFlag(state, ArmStatusFlag::Carry),
        readArmStatusFlag(state, ArmStatusFlag::Overflow)
    };
}

bool evaluateArmConditionForState(std::uint8_t condition,
                                 const ArmCpuState& state) noexcept {
    return evaluateArmCondition(condition, readArmConditionFlags(state));
}

}  // namespace cyber3ds
