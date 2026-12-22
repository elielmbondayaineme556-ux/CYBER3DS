#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Each CPU accepts its own interrupt independently.
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = 32U;
    state.arm11.registers[15] = 64U;
    auto first = stepDualCpu(CpuId::Arm9, state, memory, {{true,false}, 0U, 36U});
    assert(first.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm9.registers[15] == 24U);
    assert(state.arm11.registers[15] == 64U && state.arm11.cpsr == 0x1FU);
    auto second = stepDualCpu(CpuId::Arm11, state, memory, {{true,false}, 0U, 68U});
    assert(second.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm11.registers[15] == 24U && state.arm9.registers[15] == 24U);
    assert(state.arm9.registers[14] == 36U && state.arm11.registers[14] == 68U);
}
