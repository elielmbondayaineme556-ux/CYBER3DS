#include "../app/src/main/cpp/arm_banked_mode_switch.h"
#include <cassert>

int main() {
    using namespace cyber3ds;
    ArmCpuState state{};
    ArmBankedRegisters banks{};
    state.cpsr = static_cast<unsigned>(ArmProcessorMode::kUser);
    state.registers[13] = 123;
    state.registers[14] = 456;
    state.registers[8] = 88;
    banks.fiq[0] = 789;
    banks.fiqR8ToR12[0] = 99;
    assert(switchArmRegisterBank(state, banks, ArmProcessorMode::kFiq));
    assert(state.registers[13] == 789 && state.registers[8] == 99);
    assert(switchArmRegisterBank(state, banks, ArmProcessorMode::kUser));
    assert(state.registers[13] == 123 && state.registers[14] == 456);
    assert(state.registers[8] == 88);
    assert(switchArmRegisterBank(state, banks, ArmProcessorMode::kSystem));
    assert(state.registers[13] == 123);
    assert(!switchArmRegisterBank(state, banks, static_cast<ArmProcessorMode>(0)));
    assert(state.registers[13] == 123);
}
