#include "arm_session.h"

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
    // Session-level integration: exception banks persist across bounded runs,
    // and an IRQ handler can retry the interrupted instruction.
    {
        std::array<std::uint8_t, 256> program{};
        std::array<std::uint8_t, 256> code{};
        std::array<std::uint8_t, 256> ram{};
        auto put32 = [&](std::size_t at, std::uint32_t value) {
            program[at] = static_cast<std::uint8_t>(value);
            program[at + 1U] = static_cast<std::uint8_t>(value >> 8U);
            program[at + 2U] = static_cast<std::uint8_t>(value >> 16U);
            program[at + 3U] = static_cast<std::uint8_t>(value >> 24U);
        };
        put32(24U, 0xE25EF004U); // IRQ handler: SUBS PC, LR, #4
        put32(64U, 0xE0810002U); // Main: ADD R0, R1, R2
        ArmMemoryBus sessionBus(nullptr, 0U);
        ArmCpuState sessionCpu{};
        ArmExceptionContext sessionExceptions{};
        assert(prepareArmInterruptSession(program.data(), program.size(),
                code.data(), code.size(), 0U, 64U, ArmInstructionSetState::kA32,
                ram.data(), ram.size(), 0x1000U, sessionBus, sessionCpu,
                sessionExceptions) == ArmSessionStatus::kReady);
        assert((sessionCpu.cpsr & 0x1FU) == 0x1FU);
        sessionCpu.registers[1] = 7U;
        sessionCpu.registers[2] = 9U;
        const std::array<ArmInterruptLines, 3> sessionLines{{
            {true, false}, {false, false}, {false, false}
        }};
        const auto sessionRun = runArmInterruptSession(CpuTarget::kArm11,
                sessionCpu, sessionBus, sessionExceptions,
                sessionLines.data(), sessionLines.size(), 3U, 0U);
        assert(sessionRun.status == ArmInterruptRunStatus::kCycleLimitReached);
        assert(sessionRun.takenExceptions == 1U);
        assert(sessionRun.executedInstructions == 2U);
        assert(sessionCpu.registers[0] == 16U);
        assert(sessionCpu.registers[15] == 68U);
        assert((sessionCpu.cpsr & 0x1FU) == 0x1FU);

        // A rejected preparation must leave the caller's live session intact.
        sessionExceptions.userSystem.sp = 0x13572468U;
        sessionExceptions.fiqR8R12[0] = 0x24681357U;
        const auto savedCpsr = sessionCpu.cpsr;
        const auto savedPc = sessionCpu.registers[15];
        const auto failedPrepare = prepareArmInterruptSession(program.data(), 0U,
                code.data(), code.size(), 0U, 64U, ArmInstructionSetState::kA32,
                ram.data(), ram.size(), 0x1000U, sessionBus, sessionCpu,
                sessionExceptions);
        assert(failedPrepare == ArmSessionStatus::kInvalidProgram);
        assert(sessionCpu.cpsr == savedCpsr);
        assert(sessionCpu.registers[15] == savedPc);
        assert(sessionExceptions.userSystem.sp == 0x13572468U);
        assert(sessionExceptions.fiqR8R12[0] == 0x24681357U);
    }

    // At the top of the address space, only an eligible interrupt needs PC+4.
    // A masked interrupt must not stop a valid instruction.
    {
        std::array<std::uint8_t, 4> code{};
        ArmMemoryBus bus(nullptr, 0U);
        assert(bus.mapBank(code.data(), code.size(), 0xFFFFFFFCU, true));
        assert(bus.write32(0xFFFFFFFCU, 0xE1A00000U)); // MOV R0, R0
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0x9FU; // System mode, IRQ masked
        cpu.registers[15] = 0xFFFFFFFCU;
        const ArmInterruptLines masked{true, false};
        const auto result = runArmWithInterrupts(CpuTarget::kArm11, cpu, bus,
                ctx, &masked, 1U, 1U, 0U);
        // The instruction itself may reject PC advancement at the boundary;
        // it must not be reported as an interrupt or wrap an exception LR.
        assert(result.takenExceptions == 0U);
        assert(cpu.cpsr == 0x9FU);
        cpu.registers[15] = 0xFFFFFFFCU;
        cpu.cpsr = 0x1FU;
        const auto before = cpu;
        const auto rejected = runArmWithInterrupts(CpuTarget::kArm11, cpu, bus,
                ctx, &masked, 1U, 1U, 0U);
        assert(rejected.status == ArmInterruptRunStatus::kStoppedOnError);
        assert(rejected.completedCycles == 0U);
        assert(rejected.lastStepStatus == ArmInterruptStepStatus::kStopped);
        assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
    }


    // A vector address overflow must stop without changing the live CPU.
    {
        std::array<std::uint8_t, 4> code{};
        ArmMemoryBus bus(code.data(), code.size());
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0x1FU;
        cpu.registers[15] = 0U;
        const auto before = cpu;
        const ArmInterruptLines irq{true, false};
        const auto result = runArmWithInterrupts(CpuTarget::kArm11, cpu, bus,
                ctx, &irq, 1U, 1U, 0xFFFFFFF0U);
        assert(result.status == ArmInterruptRunStatus::kStoppedOnError);
        assert(result.completedCycles == 0U);
        assert(result.takenExceptions == 0U);
        assert(cpu.cpsr == before.cpsr && cpu.registers == before.registers);
    }
    // A host can yield at SVC entry before the vector executes.
    {
        std::array<std::uint8_t, 256> bytes{};
        ArmMemoryBus bus(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0x1FU;
        cpu.registers[15] = 64U;
        assert(bus.write32(64U, 0xEF000042U)); // SVC #0x42
        const std::array<ArmInterruptLines, 2> lines{{{false, false}, {false, false}}};
        const auto result = runArmInterruptSession(CpuTarget::kArm11, cpu, bus,
                ctx, lines.data(), lines.size(), 2U, 0U, true);
        assert(result.status == ArmInterruptRunStatus::kSoftwareInterrupt);
        assert(result.completedCycles == 1U && result.takenExceptions == 1U);
        assert(result.executedInstructions == 0U);
        assert(result.lastSoftwareInterruptImmediate == 0x42U);
        assert(result.svcCaptureStatus == ArmSvcCaptureStatus::kOk);
        assert(result.lastSvcRequest.immediate == 0x42U);
        assert(result.lastSvcRequest.returnAddress == 68U);
        assert(cpu.registers[15] == 8U);
    }

    // Thumb SVC entry must yield with its 8-bit immediate preserved.
    {
        std::array<std::uint8_t, 256> bytes{};
        ArmMemoryBus bus(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0x3FU; // System mode, Thumb state
        cpu.registers[15] = 64U;
        assert(bus.write16(64U, 0xDF7AU)); // Thumb SVC #0x7A
        const std::array<ArmInterruptLines, 1> lines{{{false, false}}};
        const auto result = runArmWithInterrupts(CpuTarget::kArm11, cpu, bus,
                ctx, lines.data(), lines.size(), 1U, 0U, true);
        assert(result.status == ArmInterruptRunStatus::kSoftwareInterrupt);
        assert(result.completedCycles == 1U);
        assert(result.takenExceptions == 1U);
        assert(result.executedInstructions == 0U);
        assert(result.lastSoftwareInterruptImmediate == 0x7AU);
        assert(result.svcCaptureStatus == ArmSvcCaptureStatus::kOk);
        assert(result.lastSvcRequest.immediate == 0x7AU);
        assert(result.lastSvcRequest.returnAddress == 66U);
        assert(cpu.registers[15] == 8U);
        assert((cpu.cpsr & 0x20U) == 0U);
    }

    // With yielding disabled, execution continues at the SVC vector.
    {
        std::array<std::uint8_t, 256> bytes{};
        ArmMemoryBus bus(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        ArmExceptionContext ctx{};
        cpu.cpsr = 0x1FU;
        cpu.registers[15] = 64U;
        assert(bus.write32(64U, 0xEF000042U)); // SVC
        assert(bus.write32(8U, 0xE3A00007U)); // MOV R0, #7
        const std::array<ArmInterruptLines, 2> lines{{{false, false}, {false, false}}};
        const auto result = runArmInterruptSession(CpuTarget::kArm11, cpu, bus,
                ctx, lines.data(), lines.size(), 2U, 0U, false);
        assert(result.status == ArmInterruptRunStatus::kCycleLimitReached);
        assert(result.completedCycles == 2U && result.takenExceptions == 1U);
        assert(result.executedInstructions == 1U);
        assert(cpu.registers[0] == 7U && cpu.registers[15] == 12U);
        assert((cpu.cpsr & 0x1FU) == 0x13U);
    }

}
