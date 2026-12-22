#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    assert(memory.write32(64U, 0xE0810002U)); // ADD r0,r1,r2
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = state.arm11.registers[15] = 64U;
    state.arm9.registers[1] = 2U; state.arm9.registers[2] = 3U;
    state.arm11.registers[1] = 7U; state.arm11.registers[2] = 8U;
    DualCpuRunner runner(1U);
    auto result = runner.run(state, 2U, [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        auto step = stepDualCpu(slice.cpu, state, memory, {});
        return step.status != ArmInterruptStepStatus::kStopped;
    });
    assert(result.slicesCompleted == 2U && !result.stopped);
    assert(state.arm9.registers[0] == 5U && state.arm11.registers[0] == 15U);
    assert(state.arm9.registers[15] == 68U && state.arm11.registers[15] == 68U);
    auto irq = stepDualCpu(CpuId::Arm9, state, memory, {{true,false}, 0U, 72U});
    assert(irq.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(state.arm9.registers[15] == 24U && state.arm11.registers[15] == 68U);
    assert((state.arm11.cpsr & 31U) == 31U);
}
