#include "arm_cpu_state.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    cyber3ds::ArmCpuState state{};

    for (std::uint8_t index = 0U; index < cyber3ds::kArmRegisterCount; ++index) {
        std::uint32_t value = 99U;
        assert(cyber3ds::readArmRegister(state, index, value));
        assert(value == 0U);
        assert(cyber3ds::writeArmRegister(state, index,
                static_cast<std::uint32_t>(index) + 100U));
        assert(cyber3ds::readArmRegister(state, index, value));
        assert(value == static_cast<std::uint32_t>(index) + 100U);
    }

    std::uint32_t unchanged = 777U;
    assert(!cyber3ds::readArmRegister(state, 16U, unchanged));
    assert(unchanged == 777U);
    assert(!cyber3ds::writeArmRegister(state, 16U, 1U));

    assert(cyber3ds::writeArmRegister(state, cyber3ds::kArmProgramCounter,
                                     0x08000100U));
    std::uint32_t pc = 0U;
    assert(cyber3ds::readArmRegister(state, cyber3ds::kArmProgramCounter, pc));
    assert(pc == 0x08000100U);

    using cyber3ds::ArmStatusFlag;
    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    assert(cyber3ds::readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(cyber3ds::readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!cyber3ds::readArmStatusFlag(state, ArmStatusFlag::Carry));
    cyber3ds::writeArmStatusFlag(state, ArmStatusFlag::Negative, false);
    assert(!cyber3ds::readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(cyber3ds::readArmStatusFlag(state, ArmStatusFlag::Zero));

    using cyber3ds::ArmProcessorMode;
    assert(!cyber3ds::isArmProcessorPrivileged(state));
    assert(cyber3ds::writeArmProcessorMode(state, ArmProcessorMode::kSupervisor));
    assert(cyber3ds::isArmProcessorPrivileged(state));
    assert(cyber3ds::writeArmProcessorMode(state, ArmProcessorMode::kUser));
    assert(!cyber3ds::isArmProcessorPrivileged(state));
    assert(cyber3ds::writeArmProcessorMode(state, ArmProcessorMode::kFiq));
    assert(cyber3ds::isArmProcessorPrivileged(state));
    const auto savedCpsr = state.cpsr;
    assert(!cyber3ds::writeArmProcessorMode(
            state, static_cast<ArmProcessorMode>(0x16U)));
    assert(state.cpsr == savedCpsr);
    assert(!cyber3ds::isValidArmProcessorMode(0x16U));
    assert(!cyber3ds::isValidArmProcessorMode(0x30U));
    assert(!cyber3ds::isValidArmProcessorMode(0x90U));

    std::cout << "ARM CPU state tests passed\n";
    return 0;
}
