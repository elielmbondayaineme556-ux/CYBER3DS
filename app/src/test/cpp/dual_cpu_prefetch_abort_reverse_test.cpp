#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
// A prefetch abort and return on ARM11 must not alter ARM9.
int main() {
    std::uint8_t a[128]{}, b[128]{};
    ArmMemoryBus m9(a, sizeof a), m11(b, sizeof b);
    assert(m11.write32(12, 0xE25EF004U)); // SUBS pc,lr,#4
    assert(m9.write32(0, 0xE3A00007U)); // MOV r0,#7
    DualCpuState state{};
    state.arm11.cpsr = state.arm9.cpsr = 0x10U;
    state.arm11.registers[15] = 128U;
    DualCpuBoundary input{};
    auto fault = stepDualCpu(CpuId::Arm11, state, m11, input);
    assert(fault.status == ArmInterruptStepStatus::kPrefetchAbortTaken);
    assert((state.arm11.cpsr & 31U) == 0x17U);
    assert(state.arm11.registers[15] == 12U);
    assert(state.arm9.cpsr == 0x10U && state.arm9.registers[15] == 0U);
    auto other = stepDualCpu(CpuId::Arm9, state, m9, input);
    assert(other.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm9.registers[0] == 7U && state.arm9.registers[15] == 4U);
    auto ret = stepDualCpu(CpuId::Arm11, state, m11, input);
    assert(ret.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(state.arm11.cpsr == 0x10U && state.arm11.registers[15] == 128U);
    assert(state.arm9.registers[0] == 7U && state.arm9.registers[15] == 4U);
}
