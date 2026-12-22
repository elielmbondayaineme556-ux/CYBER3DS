#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
// Stage 8: independent ARM/Thumb instruction boundaries.
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    assert(memory.write32(32U, 0xE0810002U)); // ADD r0,r1,r2 (A32)
    assert(memory.write16(64U, 0x2007U)); // MOVS r0,#7 (Thumb)
    DualCpuState state{};
    state.arm9.cpsr = 0x1FU;
    state.arm11.cpsr = 0x3FU;
    state.arm9.registers[15] = 32U;
    state.arm11.registers[15] = 64U;
    state.arm9.registers[1] = 4U;
    state.arm9.registers[2] = 5U;
    auto a = stepDualCpu(CpuId::Arm9, state, memory, {});
    assert(a.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm9.registers[0] == 9U && state.arm9.registers[15] == 36U);
    assert(state.arm11.registers[15] == 64U && state.arm11.cpsr == 0x3FU);
    auto b = stepDualCpu(CpuId::Arm11, state, memory, {});
    assert(b.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm11.registers[0] == 7U && state.arm11.registers[15] == 66U);
    assert(state.arm9.registers[0] == 9U && state.arm9.registers[15] == 36U);
}
