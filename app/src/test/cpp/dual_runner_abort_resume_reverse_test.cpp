#include "dual_cpu_step.h"
#include <cassert>
using namespace cyber3ds;
// A fault, exception return and retry across bounded runner calls.
int main() {
    std::uint8_t a[256]{}, b[256]{};
    ArmMemoryBus m11(a, sizeof a), m9(b, sizeof b);
    assert(m11.write32(64, 0xE5910000U)); // LDR r0,[r1]
    assert(m11.write32(16, 0xE25EF008U)); // SUBS pc,lr,#8
    assert(m9.write32(0, 0xE3A00007U)); // MOV r0,#7
    assert(m9.write32(4, 0xE3A00008U)); // MOV r0,#8
    DualCpuState state{};
    state.arm11.cpsr = state.arm9.cpsr = 0x1FU;
    state.arm11.registers[15] = 64;
    state.arm11.registers[1] = 300;
    DualCpuRunner runner(1);
    unsigned n = 0;
    auto execute = [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        const bool eleven = slice.cpu == CpuId::Arm11;
        auto r = stepDualCpu(slice.cpu, state, eleven ? m11 : m9, {});
        if (n == 0) assert(r.status == ArmInterruptStepStatus::kDataAbortTaken);
        else assert(r.status == ArmInterruptStepStatus::kInstructionExecuted);
        ++n;
        return r.status != ArmInterruptStepStatus::kStopped;
    };
    auto warmup = runner.run(state, 1, [&](CpuSlice slice, ArmCpuState&, ArmExceptionContext&) {
        assert(slice.cpu == CpuId::Arm9);
        return true;
    });
    assert(!warmup.stopped);
    auto first = runner.run(state, 2, execute);
    assert(!first.stopped && first.slicesCompleted == 2);
    assert(state.arm11.registers[15] == 16 && state.arm9.registers[0] == 7);
    auto second = runner.run(state, 2, execute);
    assert(!second.stopped && second.slicesCompleted == 2);
    assert(state.arm11.registers[15] == 64 && state.arm11.cpsr == 0x1FU);
    assert(state.arm9.registers[0] == 8 && state.arm9.registers[15] == 8);
    state.arm11.registers[1] = 128;
    assert(m11.write32(128, 123));
    auto third = runner.run(state, 1, execute);
    assert(!third.stopped && third.slicesCompleted == 1);
    assert(state.arm11.registers[0] == 123 && state.arm11.registers[15] == 68);
    assert(state.arm9.registers[0] == 8 && state.arm9.registers[15] == 8);
}
