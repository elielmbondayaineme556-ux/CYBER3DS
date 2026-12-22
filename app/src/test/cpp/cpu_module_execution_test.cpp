#include "cpu_module.h"

#include "arm_cpu_state.h"
#include "arm_exception_entry.h"
#include "arm_interrupt_program_run.h"
#include "arm_memory_bus.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    CpuModule module;
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState cpu{};
    ArmExceptionContext context{};

    cpu.cpsr = 0x1FU;
    cpu.registers[kArmProgramCounter] = 64U;
    cpu.registers[1] = 7U;
    cpu.registers[2] = 9U;
    assert(memory.write32(64U, 0xE0810002U)); // interrupted instruction
    assert(memory.write32(24U, 0xE1A00000U)); // IRQ handler: MOV R0, R0
    assert(memory.write32(28U, 0xE0810002U)); // resumed code: ADD R0, R1, R2
    const std::array<ArmInterruptLines, 3> lines{{
        {true, false}, {false, false}, {false, false}
    }};

    const auto beforeInit = module.runInterruptAware(cpu, memory, context,
            lines.data(), lines.size(), 1U, 0U);
    assert(beforeInit.status == ArmInterruptRunStatus::kInvalidArguments);
    assert(module.initialize({CpuTarget::kArm11}));
    assert(module.status().state == CpuModuleState::kReadyForBoundedExecution);
    assert(module.status().target == CpuTarget::kArm11);

    const auto run = module.runInterruptAware(cpu, memory, context,
            lines.data(), lines.size(), 3U, 0U);
    assert(run.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(run.completedCycles == 3U);
    assert(run.takenExceptions == 1U);
    assert(run.executedInstructions == 2U);
    assert(cpu.registers[0] == 16U);
    assert(cpu.registers[kArmProgramCounter] == 32U);

    module.shutdown();
    const auto afterShutdown = module.runInterruptAware(cpu, memory, context,
            lines.data(), lines.size(), 1U, 0U);
    assert(afterShutdown.status == ArmInterruptRunStatus::kInvalidArguments);

    assert(module.initialize({CpuTarget::kArm9}));
    assert(module.status().target == CpuTarget::kArm9);
    const auto noSamples = module.runInterruptAware(cpu, memory, context,
            nullptr, 0U, 1U, 0U);
    assert(noSamples.status == ArmInterruptRunStatus::kInvalidArguments);

    cpu = ArmCpuState{};
    context = ArmExceptionContext{};
    cpu.cpsr = 0x1FU;
    cpu.registers[kArmProgramCounter] = 64U;
    cpu.registers[1] = 11U;
    cpu.registers[2] = 5U;
    assert(memory.write32(64U, 0xE0810002U));
    const std::array<ArmInterruptLines, 1> noInterrupts{{{false, false}}};
    const auto arm9Run = module.runInterruptAware(cpu, memory, context,
            noInterrupts.data(), noInterrupts.size(), 1U, 0U);
    assert(arm9Run.status == ArmInterruptRunStatus::kCycleLimitReached);
    assert(arm9Run.executedInstructions == 1U);
    assert(cpu.registers[0] == 16U);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    return 0;
}
