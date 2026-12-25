#include "arm_cpu_state.h"

namespace cyber3ds {

bool isValidArmProcessorMode(std::uint32_t mode) noexcept {
    if (mode != (mode & kArmCpsrModeMask)) return false;
    switch (mode) {
        case static_cast<std::uint32_t>(ArmProcessorMode::kUser):
        case static_cast<std::uint32_t>(ArmProcessorMode::kFiq):
        case static_cast<std::uint32_t>(ArmProcessorMode::kIrq):
        case static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor):
        case static_cast<std::uint32_t>(ArmProcessorMode::kAbort):
        case static_cast<std::uint32_t>(ArmProcessorMode::kUndefined):
        case static_cast<std::uint32_t>(ArmProcessorMode::kSystem):
            return true;
        default:
            return false;
    }
}

bool readArmProcessorMode(const ArmCpuState& state,
                          ArmProcessorMode& mode) noexcept {
    const auto bits = state.cpsr & kArmCpsrModeMask;
    if (!isValidArmProcessorMode(bits)) return false;
    mode = static_cast<ArmProcessorMode>(bits);
    return true;
}

bool writeArmProcessorMode(ArmCpuState& state,
                           ArmProcessorMode mode) noexcept {
    const auto bits = static_cast<std::uint32_t>(mode);
    if (!isValidArmProcessorMode(bits) || bits != (bits & kArmCpsrModeMask))
        return false;
    state.cpsr = (state.cpsr & ~kArmCpsrModeMask) | bits;
    return true;
}

bool isArmProcessorPrivileged(const ArmCpuState& state) noexcept {
    ArmProcessorMode mode{};
    return readArmProcessorMode(state, mode) &&
           mode != ArmProcessorMode::kUser;
}

bool readArmRegister(const ArmCpuState& state, std::uint8_t index,
                     std::uint32_t& value) noexcept {
    if (index >= kArmRegisterCount) return false;
    value = state.registers[index];
    return true;
}

bool writeArmRegister(ArmCpuState& state, std::uint8_t index,
                      std::uint32_t value) noexcept {
    if (index >= kArmRegisterCount) return false;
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
    if (enabled) state.cpsr |= mask;
    else state.cpsr &= ~mask;
}

ArmInstructionSetState readArmInstructionSetState(
        const ArmCpuState& state) noexcept {
    return (state.cpsr & kArmCpsrThumbStateMask) != 0U
            ? ArmInstructionSetState::kThumb
            : ArmInstructionSetState::kA32;
}

void writeArmInstructionSetState(ArmCpuState& state,
                                 ArmInstructionSetState instructionSet) noexcept {
    if (instructionSet == ArmInstructionSetState::kThumb)
        state.cpsr |= kArmCpsrThumbStateMask;
    else
        state.cpsr &= ~kArmCpsrThumbStateMask;
}

}  // namespace cyber3ds
