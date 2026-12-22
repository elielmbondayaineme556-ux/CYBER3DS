#include "dual_cpu_step.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    assert(memory.write32(64U, 0xE0810002U)); // ADD r0,r1,r2
    assert(memory.write32(68U, 0xE0810002U));
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm9.registers[15] = state.arm11.registers[15] = 64U;
    state.arm9.registers[1] = 2U; state.arm9.registers[2] = 3U;
    state.arm11.registers[1] = 7U; state.arm11.registers[2] = 8U;
    DualCpuRunner runner(1U);
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        return stepDualCpu(slice.cpu, state, memory, {}).status != ArmInterruptStepStatus::kStopped;
    };
    auto empty = runner.run(state, 0U, execute);
    assert(empty.slicesCompleted == 0U && !empty.stopped);
    auto first = runner.run(state, 1U, execute);
    assert(first.lastCpu == CpuId::Arm9 && state.arm9.registers[0] == 5U);
    auto second = runner.run(state, 1U, execute);
    assert(second.lastCpu == CpuId::Arm11 && state.arm11.registers[0] == 15U);
    assert(state.arm9.registers[15] == 68U && state.arm11.registers[15] == 68U);
    runner.reset();
    auto irq = runner.run(state, 1U, [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        auto step = stepDualCpu(slice.cpu, state, memory, {{true,false}, 0U, 72U});
        assert(slice.cpu == CpuId::Arm9 && step.status == ArmInterruptStepStatus::kInterruptTaken);
        return true;
    });
    assert(!irq.stopped && state.arm9.registers[15] == 24U && state.arm11.registers[15] == 68U);
    auto next = runner.run(state, 1U, execute);
    assert(next.lastCpu == CpuId::Arm11 && state.arm11.registers[15] == 72U);
}
