#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
// Interrupt-aware alternating boundaries: each CPU owns its exception bank.
int main() {
    std::uint8_t a[128]{}, b[128]{};
    ArmMemoryBus m9(a, sizeof a), m11(b, sizeof b);
    assert(m9.write32(0, 0xE3A00001U)); // MOV r0,#1
    assert(m11.write32(0, 0xE3A00002U));
    assert(m9.write32(24, 0xE25EF004U)); // SUBS pc,lr,#4
    DualCpuState state{};
    state.arm9.cpsr = state.arm11.cpsr = 0x10U;
    DualCpuRunner runner(1);
    unsigned boundary = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        const bool nine = slice.cpu == CpuId::Arm9;
        DualCpuBoundary input{};
        if (boundary == 0) {
            input.lines.irq = true;
            input.returnAddress = 4U;
        }
        auto result = stepDualCpu(slice.cpu, state, nine ? m9 : m11, input);
        if (boundary == 0) assert(result.status == ArmInterruptStepStatus::kInterruptTaken);
        else assert(result.status == ArmInterruptStepStatus::kInstructionExecuted);
        ++boundary;
        return result.status != ArmInterruptStepStatus::kStopped;
    };
    auto result = runner.run(state, 4, execute);
    assert(!result.stopped && result.slicesCompleted == 4);
    assert(state.arm9.registers[15] == 0 && state.arm9.cpsr == 0x10U);
    assert(state.arm11.registers[0] == 2 && state.arm11.registers[15] == 8);
    assert(state.arm11.cpsr == 0x10U);
    auto resumed = runner.run(state, 1, execute);
    assert(!resumed.stopped && state.arm9.registers[0] == 1);
    assert(state.arm9.registers[15] == 4);
}
