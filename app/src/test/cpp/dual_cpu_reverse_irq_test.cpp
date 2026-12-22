#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Stage 8: an ARM11 IRQ must leave ARM9 execution independent.
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    assert(memory.write32(32U, 0xE0810002U));
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = 32U;
    state.arm9.registers[1] = 3U;
    state.arm9.registers[2] = 5U;
    state.arm11.registers[15] = 64U;
    auto irq = stepDualCpu(CpuId::Arm11, state, memory, {{true,false}, 0U, 68U});
    assert(irq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm11.registers[15] == 24U);
    auto other = stepDualCpu(CpuId::Arm9, state, memory, {});
    assert(other.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm9.registers[0] == 8U && state.arm9.registers[15] == 36U);
    assert(state.arm11.registers[15] == 24U);
}
