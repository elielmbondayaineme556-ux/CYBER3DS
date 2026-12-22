#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
// Repeated ARM11 data aborts must not corrupt ARM9 or the retry address.
int main() {
    std::uint8_t a[256]{}, b[256]{};
    ArmMemoryBus m9(a, sizeof a), m11(b, sizeof b);
    assert(m11.write32(64, 0xE5910000U)); // LDR r0,[r1]
    assert(m11.write32(16, 0xE25EF008U)); // SUBS pc,lr,#8
    assert(m9.write32(0, 0xE3A00007U));
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x1FU;
    state.arm11.registers[15] = 64;
    state.arm11.registers[1] = 300;
    state.arm11.registers[0] = 42;
    DualCpuBoundary boundary{};
    for (unsigned i = 0; i < 2; ++i) {
        auto fault = stepDualCpu(CpuId::Arm11, state, m11, boundary);
        assert(fault.status == ArmInterruptStepStatus::kDataAbortTaken);
        assert(state.arm11.registers[0] == 42 && state.arm11.registers[14] == 72);
        assert(state.arm9.registers[15] == 0 && state.arm9.cpsr == 0x1FU);
        auto ret = stepDualCpu(CpuId::Arm11, state, m11, boundary);
        assert(ret.status == ArmInterruptStepStatus::kInstructionExecuted);
        assert(state.arm11.registers[15] == 64 && state.arm11.cpsr == 0x1FU);
    }
    state.arm11.registers[1] = 128;
    assert(m11.write32(128, 123));
    auto retry = stepDualCpu(CpuId::Arm11, state, m11, boundary);
    assert(retry.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm11.registers[0] == 123 && state.arm11.registers[15] == 68);
    auto other = stepDualCpu(CpuId::Arm9, state, m9, boundary);
    assert(other.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm9.registers[0] == 7 && state.arm9.registers[15] == 4);
}
