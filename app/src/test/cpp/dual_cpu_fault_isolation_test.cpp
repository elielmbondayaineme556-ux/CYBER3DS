#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Stage 8: a fault on one CPU must not prevent the other from stepping.
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    assert(memory.write32(32U, 0xE0810002U));
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = 128U;
    state.arm11.registers[15] = 32U;
    state.arm11.registers[1] = 6U;
    state.arm11.registers[2] = 8U;
    auto fault = stepDualCpu(CpuId::Arm9, state, memory, {});
    assert(fault.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(state.arm9.registers[15] == 12U);
    auto other = stepDualCpu(CpuId::Arm11, state, memory, {});
    assert(other.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm11.registers[0] == 14U && state.arm11.registers[15] == 36U);
    assert(state.arm9.registers[15] == 12U);
}
