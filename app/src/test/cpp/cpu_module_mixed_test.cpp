#include "cpu_module.h"
#include "arm_cpu_profile.h"
#include "arm_cpu_state.h"
#include "arm_memory_bus.h"
#include "arm_mixed_program_run.h"
#include <array>
#include <cassert>

using namespace cyber3ds;

int main() {
    CpuModule module;
    std::array<std::uint8_t, 256> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[kArmProgramCounter] = 64U;
    cpu.registers[1] = 7U;
    cpu.registers[2] = 9U;
    assert(memory.write32(64U, 0xE0810002U)); // ADD R0, R1, R2
    const auto before = module.runMixed(cpu, memory, 1U);
    assert(before.status == ArmMixedProgramRunStatus::kInvalidTarget);
    assert(cpu.registers[kArmProgramCounter] == 64U);
    assert(module.initialize({CpuTarget::kArm11}));
    // Invalid limits must not execute or mutate the CPU state.
    for (const auto limit : {0U, kArmMaximumMixedProgramSteps + 1U}) {
        const auto invalid = module.runMixed(cpu, memory, limit);
        assert(invalid.status == ArmMixedProgramRunStatus::kInvalidStepLimit);
        assert(invalid.requestedSteps == limit);
        assert(invalid.completedSteps == 0U);
        assert(!invalid.hasLastStep);
        assert(cpu.registers[kArmProgramCounter] == 64U);
        assert(cpu.registers[0] == 0U);
    }
    const auto result = module.runMixed(cpu, memory, 1U);
    assert(result.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(result.completedSteps == 1U);
    assert(cpu.registers[0] == 16U);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    module.shutdown();
    assert(module.runMixed(cpu, memory, 1U).status ==
           ArmMixedProgramRunStatus::kInvalidTarget);
    // The ARM9 adapter must also execute the supported A32 instruction.
    assert(module.initialize({CpuTarget::kArm9}));
    cpu.registers[kArmProgramCounter] = 64U;
    cpu.registers[0] = 0U;
    const auto arm9 = module.runMixed(cpu, memory, 1U);
    assert(arm9.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(arm9.completedSteps == 1U);
    assert(cpu.registers[0] == 16U);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    module.shutdown();
    // An unsupported target must not leave the adapter ready to run.
    assert(!module.initialize({CpuTarget::kUnknown}));
    const auto rejected = module.runMixed(cpu, memory, 1U);
    assert(rejected.status == ArmMixedProgramRunStatus::kInvalidTarget);
    assert(rejected.completedSteps == 0U);
    assert(rejected.requestedSteps == 1U);
    assert(!rejected.hasLastStep);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    assert(cpu.registers[0] == 16U);
    module.shutdown();
    // Reinitializing a ready module with an invalid target must revoke readiness.
    assert(module.initialize({CpuTarget::kArm11}));
    assert(!module.initialize({CpuTarget::kUnknown}));
    const auto revoked = module.runMixed(cpu, memory, 1U);
    assert(revoked.status == ArmMixedProgramRunStatus::kInvalidTarget);
    assert(revoked.completedSteps == 0U);
    assert(revoked.requestedSteps == 1U);
    assert(!revoked.hasLastStep);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    assert(cpu.registers[0] == 16U);
    module.shutdown();
    assert(module.status().state == CpuModuleState::kNotInitialized);
    assert(module.status().target == CpuTarget::kUnknown);
    // A stopped or unsupported module must not expose an architecture profile.
    ArmCpuProfile profile{CpuTarget::kArm9, ArmArchitecture::kArmv5TE, "sentinel"};
    assert(!module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm9);
    assert(profile.architecture == ArmArchitecture::kArmv5TE);
    assert(module.initialize({CpuTarget::kArm9}));
    assert(module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm9);
    assert(profile.architecture == ArmArchitecture::kArmv5TE);
    assert(!module.initialize({CpuTarget::kUnknown}));
    assert(!module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm9);
    assert(profile.architecture == ArmArchitecture::kArmv5TE);
    module.shutdown();
    // Recovery after a rejected target must permit a fresh valid execution.
    assert(module.initialize({CpuTarget::kArm11}));
    cpu.registers[kArmProgramCounter] = 64U;
    cpu.registers[0] = 0U;
    assert(module.status().state == CpuModuleState::kReadyForBoundedExecution);
    assert(module.status().target == CpuTarget::kArm11);
    assert(module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm11);
    assert(profile.architecture == ArmArchitecture::kArmv6K);
    const auto recovered = module.runMixed(cpu, memory, 1U);
    assert(recovered.status == ArmMixedProgramRunStatus::kStepLimitReached);
    assert(recovered.completedSteps == 1U);
    assert(cpu.registers[0] == 16U);
    assert(cpu.registers[kArmProgramCounter] == 68U);
    // Switching between supported targets must update the exposed profile.
    assert(module.initialize({CpuTarget::kArm9}));
    assert(module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm9);
    assert(profile.architecture == ArmArchitecture::kArmv5TE);
    assert(module.initialize({CpuTarget::kArm11}));
    assert(module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm11);
    assert(profile.architecture == ArmArchitecture::kArmv6K);
    module.shutdown();
    assert(!module.architectureProfile(profile));
    assert(profile.target == CpuTarget::kArm11);
    assert(profile.architecture == ArmArchitecture::kArmv6K);
    // A failed fetch after a valid instruction must preserve progress.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 16> boundaryBytes{};
        ArmMemoryBus boundaryMemory(boundaryBytes.data(), boundaryBytes.size());
        ArmCpuState boundaryCpu{};
        assert(boundaryMemory.write32(12U, 0xE3A00007U)); // MOV R0, #7
        boundaryCpu.registers[kArmProgramCounter] = 12U;
        assert(module.initialize({target}));
        const auto stopped = module.runMixed(boundaryCpu, boundaryMemory, 2U);
        assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 1U && stopped.hasLastStep);
        assert(stopped.a32Status == ArmProgramStepStatus::kFetchOutOfRange);
        assert(stopped.pcBefore == 16U && stopped.pcAfter == 16U);
        assert(boundaryCpu.registers[0] == 7U);
        assert(boundaryCpu.registers[kArmProgramCounter] == 16U);
        module.shutdown();
    }
    // Thumb fetch failure must preserve the last successful instruction too.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 16> thumbBytes{};
        ArmMemoryBus thumbMemory(thumbBytes.data(), thumbBytes.size());
        ArmCpuState thumbCpu{};
        thumbCpu.cpsr = 0x3FU; // System mode, Thumb state
        thumbCpu.registers[kArmProgramCounter] = 14U;
        assert(thumbMemory.write16(14U, 0x2007U)); // MOVS R0, #7
        assert(module.initialize({target}));
        const auto stopped = module.runMixed(thumbCpu, thumbMemory, 2U);
        assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 1U && stopped.hasLastStep);
        assert(stopped.lastInstructionSet == ArmInstructionSetState::kThumb);
        assert(stopped.thumbFetchStatus == ArmThumbFetchStatus::kMemoryOutOfRange);
        assert(stopped.pcBefore == 16U && stopped.pcAfter == 16U);
        assert(thumbCpu.registers[0] == 7U);
        assert(thumbCpu.registers[kArmProgramCounter] == 16U);
        module.shutdown();
    }
    // An unaligned Thumb fetch must stop without changing architectural state.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 16> bytes{};
        ArmMemoryBus memory(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        cpu.cpsr = 0x3FU;
        cpu.registers[kArmProgramCounter] = 3U;
        cpu.registers[0] = 42U;
        assert(module.initialize({target}));
        const auto stopped = module.runMixed(cpu, memory, 1U);
        assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 0U && stopped.hasLastStep);
        assert(stopped.thumbFetchStatus == ArmThumbFetchStatus::kUnalignedAddress);
        assert(stopped.pcBefore == 3U && stopped.pcAfter == 3U);
        assert(cpu.registers[0] == 42U && cpu.cpsr == 0x3FU);
        module.shutdown();
    }
    // A Thumb store into read-only memory must not alter the backing bytes.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 32> bytes{};
        ArmMemoryBus setup(bytes.data(), bytes.size());
        assert(setup.write16(0U, 0x6008U)); // STR R0, [R1, #0]
        assert(setup.write32(16U, 0x12345678U));
        ArmMemoryBus memory(bytes.data(), bytes.size(), nullptr, 0U, 0U, false);
        ArmCpuState cpu{};
        cpu.cpsr = 0x3FU;
        cpu.registers[0] = 0xABCDEF01U;
        cpu.registers[1] = 16U;
        assert(module.initialize({target}));
        const auto stopped = module.runMixed(cpu, memory, 1U);
        assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 0U);
        assert(cpu.registers[kArmProgramCounter] == 0U);
        std::uint32_t value = 0U;
        assert(memory.read32(16U, value) && value == 0x12345678U);
        module.shutdown();
    }
    // A32 instruction fetch requires word alignment, unlike Thumb.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 16> bytes{};
        ArmMemoryBus memory(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        cpu.cpsr = 0x1FU;
        cpu.registers[kArmProgramCounter] = 2U;
        cpu.registers[0] = 42U;
        assert(module.initialize({target}));
        const auto stopped = module.runMixed(cpu, memory, 1U);
        assert(stopped.status == ArmMixedProgramRunStatus::kStoppedOnError);
        assert(stopped.completedSteps == 0U && stopped.hasLastStep);
        assert(stopped.a32Status == ArmProgramStepStatus::kFetchUnaligned);
        assert(stopped.pcBefore == 2U && stopped.pcAfter == 2U);
        assert(cpu.registers[0] == 42U && cpu.cpsr == 0x1FU);
        module.shutdown();
    }
    // A rejected step limit must leave a pending Thumb instruction executable.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        std::array<std::uint8_t, 16> bytes{};
        ArmMemoryBus memory(bytes.data(), bytes.size());
        ArmCpuState cpu{};
        cpu.cpsr = 0x3FU;
        cpu.registers[kArmProgramCounter] = 4U;
        assert(memory.write16(4U, 0x2007U)); // MOVS R0, #7
        assert(module.initialize({target}));
        const auto rejected = module.runMixed(cpu, memory, 0U);
        assert(rejected.status == ArmMixedProgramRunStatus::kInvalidStepLimit);
        assert(rejected.completedSteps == 0U && !rejected.hasLastStep);
        assert(cpu.registers[kArmProgramCounter] == 4U && cpu.cpsr == 0x3FU);
        const auto resumed = module.runMixed(cpu, memory, 1U);
        assert(resumed.status == ArmMixedProgramRunStatus::kStepLimitReached);
        assert(resumed.completedSteps == 1U);
        assert(cpu.registers[0] == 7U && cpu.registers[kArmProgramCounter] == 6U);
        module.shutdown();
    }
    return 0;
}
