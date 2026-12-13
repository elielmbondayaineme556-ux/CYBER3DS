#include "arm_cpu_state.h"

namespace cyber3ds {

bool readArmRegister(const ArmCpuState& state, std::uint8_t index,
                     std::uint32_t& value) noexcept {
    if (index >= kArmRegisterCount) {
        return false;
    }
    value = state.registers[index];
    return true;
}

bool writeArmRegister(ArmCpuState& state, std::uint8_t index,
                      std::uint32_t value) noexcept {
    if (index >= kArmRegisterCount) {
        return false;
    }
    state.registers[index] = value;
    return true;
}

bool readArmStatusFlag(const ArmCpuState& state, ArmStatusFlag flag) noexcept {
    const auto mask = static_cast<std::uint32_t>(flag);
    return (state.cpsr & mask) != 0U;
}

void writeArmStatusFlag(ArmCpuState& state, ArmStatusFlag flag,
                        bool enabled) noexcept {
    const auto mask = static_cast<std::uint32_t>(flag);
    if (enabled) {
        state.cpsr |= mask;
    } else {
        state.cpsr &= ~mask;
    }
}

ArmInstructionSetState readArmInstructionSetState(
        const ArmCpuState& state) noexcept {
    return (state.cpsr & kArmCpsrThumbStateMask) != 0U
            ? ArmInstructionSetState::kThumb
            : ArmInstructionSetState::kA32;
}

void writeArmInstructionSetState(ArmCpuState& state,
                                 ArmInstructionSetState instructionSet) noexcept {
    if (instructionSet == ArmInstructionSetState::kThumb) {
        state.cpsr |= kArmCpsrThumbStateMask;
    } else {
        state.cpsr &= ~kArmCpsrThumbStateMask;
    }
}

}  // namespace cyber3ds
