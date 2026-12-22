#include "arm_interrupt_program_run.h"

#include <array>
#include <cassert>
using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState cpu{};
    ArmExceptionContext context{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 64U;
    assert(memory.write32(64U, 0xE0810002U)); // ADD R0, R1, R2
    assert(memory.write32(24U, 0xE1A00000U)); // IRQ handler: MOV R0, R0
    cpu.registers[1] = 7U;
    cpu.registers[2] = 9U;
    const std::array<ArmInterruptLines, 3> lines{{
        {true, false}, {false, false}, {false, false}
    }};
    const auto run = runArmWithInterrupts(CpuTarget::kArm11, cpu, memory,
            context, lines.data(), lines.size(), 3U, 0U);
    assert(run.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(run.completedCycles == 3U);
    assert(run.takenExceptions == 1U);
    assert(run.executedInstructions == 2U);
    assert(run.lastStepStatus == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 32U);
    assert(runArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
            nullptr, 0U, 1U, 0U).status == ArmInterruptRunStatus::kInvalidArguments);
    assert(runArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context,
            lines.data(), lines.size(), 0U, 0U).status == ArmInterruptRunStatus::kInvalidArguments);
}
