#include "arm_stack_init.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 256U> ram{};
    ArmMemoryBus writable(ram.data(), ram.size(), nullptr, 0U, 0x1000U, true);
    ArmCpuState state{};
    state.registers[13U] = 0xDEADBEEFU;
    state.registers[kArmProgramCounter] = 0x12345678U;

    assert(initializeArmStack(state, writable, 0x1100U) == ArmStackInitStatus::kReady);
    assert(state.registers[13U] == 0x1100U);
    assert(state.registers[kArmProgramCounter] == 0x12345678U);

    const auto previousSp = state.registers[13U];
    assert(initializeArmStack(state, writable, 0x1104U) ==
           ArmStackInitStatus::kUnalignedStackTop);
    assert(state.registers[13U] == previousSp);
    assert(initializeArmStack(state, writable, 0x1000U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(state.registers[13U] == previousSp);
    assert(initializeArmStack(state, writable, 0x2000U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(state.registers[13U] == previousSp);

    ArmMemoryBus readOnly(ram.data(), ram.size(), nullptr, 0U, 0x1000U, false);
    assert(initializeArmStack(state, readOnly, 0x1100U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(state.registers[13U] == previousSp);

    assert(initializeArmStack(state, writable, 0U) ==
           ArmStackInitStatus::kInvalidStackRange);
    assert(state.registers[13U] == previousSp);
    return 0;
}
