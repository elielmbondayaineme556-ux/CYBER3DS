#include "arm_cp15_execution.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace cyber3ds;

    ArmCpuState cpu{};
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);

    ArmCp15State arm9{};
    configureArmCp15Identity(arm9, CpuTarget::kArm9, 0x41059461U);
    configureArm946Cp15CacheType(arm9, 0x0F0D2112U);
    configureArm946Cp15TcmSize(arm9, 0x00000020U);
    configureArm946Cp15Control(arm9, 0x00050078U);

    // MRC p15, 0, r2, c0, c0, 0: ARM946E-S ID register.
    auto transfer = decodeArmCp15Transfer(0xEE102F10U, CpuTarget::kArm9);
    auto result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kExecuted);
    assert(result.value == 0x41059461U && cpu.registers[2] == result.value);

    // MRC p15, 0, r3, c0, c0, 1: configured cache type.
    transfer = decodeArmCp15Transfer(0xEE103F30U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kExecuted);
    assert(result.value == 0x0F0D2112U && cpu.registers[3] == result.value);

    // MRC p15, 0, r4, c0, c0, 2: configured TCM size.
    transfer = decodeArmCp15Transfer(0xEE104F50U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kExecuted);
    assert(result.value == 0x20U && cpu.registers[4] == result.value);

    // MRC p15, 0, r5, c1, c0, 0: configured control register.
    transfer = decodeArmCp15Transfer(0xEE115F10U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kExecuted);
    assert(result.value == 0x00050078U && cpu.registers[5] == result.value);

    // EQ-failed CP15 reads must not modify the destination register.
    cpu.registers[2] = 0xA5A5A5A5U;
    transfer = decodeArmCp15Transfer(0x0E102F10U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kConditionFailed);
    assert(cpu.registers[2] == 0xA5A5A5A5U);

    // EQ-passed CP15 reads execute when CPSR.Z is set.
    cpu.cpsr |= (1U << 30U);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kExecuted);
    assert(cpu.registers[2] == 0x41059461U);
    cpu.cpsr &= ~(1U << 30U);

    // User mode cannot access CP15.
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kUser);
    transfer = decodeArmCp15Transfer(0xEE102F10U, CpuTarget::kArm9); // AL, not EQ
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kPrivilegeViolation);

    // Writes and unsupported register banks are explicitly rejected.
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kSupervisor);
    transfer = decodeArmCp15Transfer(0xEE010F10U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kUnsupportedDirection);

    transfer = decodeArmCp15Transfer(0xEE122F10U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kUnsupportedRegister);

    // Reserved ARM946 c0,c0 opcode2 selectors must not alias the ID register.
    transfer = decodeArmCp15Transfer(0xEE102F70U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kUnsupportedRegister);

    // A target mismatch must not read another processor's CP15 bank.
    result = executeArmCp15Transfer(
            decodeArmCp15Transfer(0xEE102F10U, CpuTarget::kArm9),
            CpuTarget::kArm11, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kUnconfiguredIdentity);

    // A failed condition suppresses the operation even in user mode.
    cpu.cpsr = static_cast<std::uint32_t>(ArmProcessorMode::kUser);
    cpu.registers[2] = 0x12345678U;
    transfer = decodeArmCp15Transfer(0x0E102F10U, CpuTarget::kArm9);
    result = executeArmCp15Transfer(transfer, CpuTarget::kArm9, cpu, arm9);
    assert(result.status == ArmCp15ExecutionStatus::kConditionFailed);
    assert(cpu.registers[2] == 0x12345678U);

    return 0;
}
