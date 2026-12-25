#include "dual_cpu_stack_init.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 512U> ram9{};
    std::array<std::uint8_t, 512U> ram11{};
    ArmMemoryBus memory9(ram9.data(), ram9.size(), nullptr, 0U, 0x1000U, true);
    ArmMemoryBus memory11(ram11.data(), ram11.size(), nullptr, 0U, 0x2000U, true);
    DualCpuState state{};
    state.arm9.registers[13U] = 0xAAAA0000U;
    state.arm11.registers[13U] = 0xBBBB0000U;

    assert(initializeDualCpuStack(CpuId::Arm9, state, memory9, 0x1200U) ==
           ArmStackInitStatus::kReady);
    assert(state.arm9.registers[13U] == 0x1200U);
    assert(state.arm11.registers[13U] == 0xBBBB0000U);

    assert(initializeDualCpuStack(CpuId::Arm11, state, memory11, 0x2200U) ==
           ArmStackInitStatus::kReady);
    assert(state.arm11.registers[13U] == 0x2200U);
    assert(state.arm9.registers[13U] == 0x1200U);

    const auto arm9Sp = state.arm9.registers[13U];
    const auto arm11Sp = state.arm11.registers[13U];
    assert(initializeDualCpuStack(CpuId::Arm9, state, memory9, 0x1204U) ==
           ArmStackInitStatus::kUnalignedStackTop);
    assert(state.arm9.registers[13U] == arm9Sp);
    assert(state.arm11.registers[13U] == arm11Sp);
    return 0;
}
