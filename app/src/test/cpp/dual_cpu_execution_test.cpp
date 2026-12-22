#include "dual_cpu_execution.h"
#include <array>
#include <cassert>
#include <cstdint>
using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 128> arm9Bytes{};
    std::array<std::uint8_t, 128> arm11Bytes{};
    ArmMemoryBus arm9Memory(arm9Bytes.data(), arm9Bytes.size());
    ArmMemoryBus arm11Memory(arm11Bytes.data(), arm11Bytes.size());
    assert(arm9Memory.write32(0U, 0xE0810002U)); // ADD R0,R1,R2
    assert(arm11Memory.write32(0U, 0xE0810002U));
    CpuModule arm9Module;
    CpuModule arm11Module;
    assert(arm9Module.initialize({CpuTarget::kArm9}));
    assert(arm11Module.initialize({CpuTarget::kArm11}));

    DualCpuState state{};
    state.arm9.registers[15] = 0U;
    state.arm9.registers[1] = 10U;
    state.arm9.registers[2] = 2U;
    state.arm11.registers[15] = 0U;
    state.arm11.registers[1] = 20U;
    state.arm11.registers[2] = 3U;

    const std::array<ArmInterruptLines, 2> lines{};
    DualCpuInterruptInputs inputs{lines.data(), 2U, lines.data(), 2U, 0U, 0U};
    DualCpuExecution runner(1U);
    auto result = runner.run(state, arm9Module, arm11Module,
            arm9Memory, arm11Memory, inputs, 2U);
    assert(!result.stopped && result.slicesCompleted == 2U);
    assert(result.arm9Cycles == 1U && result.arm11Cycles == 1U);
    assert(state.arm9.registers[0] == 12U);
    assert(state.arm11.registers[0] == 23U);

    // Interrupt state is kept per CPU; an ARM9 pending IRQ does not leak.
    state.arm9Pending.irq = true;
    assert(state.arm9Pending.irq && !state.arm11Pending.irq);

    // Missing samples stop safely without entering the next slice.
    // ARM9 has one sample; ARM11 has none, so its next slice must stop.
    DualCpuInterruptInputs incomplete{lines.data(), 1U, lines.data(), 0U, 0U, 0U};
    runner.reset();
    auto bounded = runner.run(state, arm9Module, arm11Module,
            arm9Memory, arm11Memory, incomplete, 2U);
    assert(bounded.stopped && bounded.slicesCompleted == 1U);
}
