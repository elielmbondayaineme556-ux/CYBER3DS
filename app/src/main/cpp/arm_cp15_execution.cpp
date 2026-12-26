#include "arm_cp15_execution.h"

namespace cyber3ds {

void configureArmCp15Identity(ArmCp15State& cp15, CpuTarget target,
                              std::uint32_t idCode) noexcept {
    cp15 = {};
    cp15.target = target;
    if (target == CpuTarget::kArm9) {
        cp15.arm946.idCode = idCode;
        cp15.arm946.idCodeConfigured = true;
    } else if (target == CpuTarget::kArm11) {
        cp15.arm11.mainIdCode = idCode;
        cp15.arm11.mainIdCodeConfigured = true;
    }
}

void configureArm11Cp15TlbType(ArmCp15State& cp15,
                               std::uint32_t tlbType) noexcept {
    if (cp15.target != CpuTarget::kArm11) return;
    cp15.arm11.tlbType = tlbType;
    cp15.arm11.tlbTypeConfigured = true;
}

ArmCp15ExecutionResult executeArmCp15Transfer(
        const DecodedArmCp15Transfer& transfer, CpuTarget target,
        ArmCpuState& cpu, const ArmCp15State& cp15) noexcept {
    if (transfer.status != ArmCp15DecodeStatus::kDecoded)
        return {ArmCp15ExecutionStatus::kInvalidTransfer, 0U};

    if (cp15.target != target ||
        (target != CpuTarget::kArm9 && target != CpuTarget::kArm11))
        return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};

    if (!isArmProcessorPrivileged(cpu))
        return {ArmCp15ExecutionStatus::kPrivilegeViolation, 0U};

    if (transfer.direction != ArmCp15TransferDirection::kReadFromCoprocessor)
        return {ArmCp15ExecutionStatus::kUnsupportedDirection, 0U};

    if (transfer.rd == kArmProgramCounter || transfer.opcode1 != 0U ||
        transfer.crn != 0U || transfer.crm != 0U) {
        return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
    }

    if (target == CpuTarget::kArm9) {
        // ARM946E-S c0,c0,{0,3-7} reads the ID code; 1 and 2
        // select cache type and TCM size, neither modeled here yet.
        if (transfer.opcode2 == 1U || transfer.opcode2 == 2U)
            return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
        if (!cp15.arm946.idCodeConfigured)
            return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
        cpu.registers[transfer.rd] = cp15.arm946.idCode;
        return {ArmCp15ExecutionStatus::kExecuted, cp15.arm946.idCode};
    }

    // ARM11 MPCore: c0,c0,0 is Main ID; c0,c0,3 is TLB Type.
    if (transfer.opcode2 == 0U) {
        if (!cp15.arm11.mainIdCodeConfigured)
            return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
        cpu.registers[transfer.rd] = cp15.arm11.mainIdCode;
        return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.mainIdCode};
    }
    if (transfer.opcode2 == 3U) {
        if (!cp15.arm11.tlbTypeConfigured)
            return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
        cpu.registers[transfer.rd] = cp15.arm11.tlbType;
        return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.tlbType};
    }
    return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
}

} // namespace cyber3ds
