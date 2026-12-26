#include "arm_cp15_execution.h"

namespace cyber3ds {

void configureArmCp15Identity(ArmCp15State& cp15, CpuTarget target,
                              std::uint32_t idCode) noexcept {
    cp15.target = target;
    cp15.idCode = idCode;
    cp15.idCodeConfigured =
            target == CpuTarget::kArm9 || target == CpuTarget::kArm11;
}

ArmCp15ExecutionResult executeArmCp15Transfer(
        const DecodedArmCp15Transfer& transfer, CpuTarget target,
        ArmCpuState& cpu, const ArmCp15State& cp15) noexcept {
    if (transfer.status != ArmCp15DecodeStatus::kDecoded)
        return {ArmCp15ExecutionStatus::kInvalidTransfer, 0U};

    if (cp15.target != target || !cp15.idCodeConfigured)
        return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};

    if (!isArmProcessorPrivileged(cpu))
        return {ArmCp15ExecutionStatus::kPrivilegeViolation, 0U};

    if (transfer.direction != ArmCp15TransferDirection::kReadFromCoprocessor)
        return {ArmCp15ExecutionStatus::kUnsupportedDirection, 0U};

    if (transfer.rd == kArmProgramCounter ||
        transfer.opcode1 != 0U || transfer.crn != 0U ||
        transfer.crm != 0U) {
        return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
    }

    // ARM946E-S: c0,c0,opc2 values other than 1 and 2 select ID code.
    // ARM11 MPCore: the Main ID Code is c0,c0,0.
    const bool isIdRead = target == CpuTarget::kArm9
            ? (transfer.opcode2 != 1U && transfer.opcode2 != 2U)
            : (transfer.opcode2 == 0U);
    if (!isIdRead)
        return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};

    cpu.registers[transfer.rd] = cp15.idCode;
    return {ArmCp15ExecutionStatus::kExecuted, cp15.idCode};
}

} // namespace cyber3ds
