#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Stage 8: bounded compatibility regression; not a game compatibility test.
int main() {
    std::array<std::uint8_t, 64> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    std::uint32_t value = 0;
    assert(memory.write32(60U, 0xE0810002U));
    assert(memory.read32(60U, value) && value == 0xE0810002U);
    assert(!memory.write32(62U, 0xFFFFFFFFU));
    assert(!memory.read32(64U, value));
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = 60U;
    state.arm9.registers[1] = 10U;
    state.arm9.registers[2] = 20U;
    state.arm11.registers[15] = 32U;
    auto ok = stepDualCpu(CpuId::Arm9, state, memory, {});
    assert(ok.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm9.registers[0] == 30U && state.arm9.registers[15] == 64U);
    auto fault = stepDualCpu(CpuId::Arm9, state, memory, {});
    assert(fault.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert(state.arm9.registers[15] == 12U);
    assert(state.arm11.registers[15] == 32U && state.arm11.cpsr == 0x1FU);
    assert(memory.read32(60U, value) && value == 0xE0810002U);
}
