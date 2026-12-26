#include "arm_cp15_execution.h"
#include "arm_condition.h"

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

void configureArm946Cp15CacheType(ArmCp15State& cp15,
                                  std::uint32_t cacheType) noexcept {
    if (cp15.target != CpuTarget::kArm9) return;
    cp15.arm946.cacheType = cacheType;
    cp15.arm946.cacheTypeConfigured = true;
}

void configureArm946Cp15TcmSize(ArmCp15State& cp15,
                                std::uint32_t tcmSize) noexcept {
    if (cp15.target != CpuTarget::kArm9) return;
    cp15.arm946.tcmSize = tcmSize;
    cp15.arm946.tcmSizeConfigured = true;
}

void configureArm11Cp15CacheType(ArmCp15State& cp15,
                                 std::uint32_t cacheType) noexcept {
    if (cp15.target != CpuTarget::kArm11) return;
    cp15.arm11.cacheType = cacheType;
    cp15.arm11.cacheTypeConfigured = true;
}

void configureArm946Cp15Control(ArmCp15State& cp15,
                                std::uint32_t value) noexcept {
    if (cp15.target != CpuTarget::kArm9) return;
    cp15.arm946.controlRegister = value;
    cp15.arm946.controlRegisterConfigured = true;
}

void configureArm11Cp15Control(ArmCp15State& cp15,
                               std::uint32_t value) noexcept {
    if (cp15.target != CpuTarget::kArm11) return;
    cp15.arm11.controlRegister = value;
    cp15.arm11.controlRegisterConfigured = true;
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

    const ArmConditionFlags flags{
        (cpu.cpsr & (1U << 31U)) != 0U,
        (cpu.cpsr & (1U << 30U)) != 0U,
        (cpu.cpsr & (1U << 29U)) != 0U,
        (cpu.cpsr & (1U << 28U)) != 0U
    };
    if (!evaluateArmCondition(transfer.condition, flags))
        return {ArmCp15ExecutionStatus::kConditionFailed, 0U};

    if (transfer.direction != ArmCp15TransferDirection::kReadFromCoprocessor)
        return {ArmCp15ExecutionStatus::kUnsupportedDirection, 0U};

    if (transfer.rd == kArmProgramCounter || transfer.opcode1 != 0U ||
        transfer.crm != 0U ||
        (transfer.crn == 1U && transfer.opcode2 != 0U) ||
        (transfer.crn != 0U && transfer.crn != 1U)) {
        return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
    }

    if (target == CpuTarget::kArm9) {
        if (transfer.crn == 1U) {
            if (!cp15.arm946.controlRegisterConfigured)
                return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
            cpu.registers[transfer.rd] = cp15.arm946.controlRegister;
            return {ArmCp15ExecutionStatus::kExecuted, cp15.arm946.controlRegister};
        }
        // ARM946E-S c0,c0,0=ID, 1=Cache Type, 2=TCM Size.
        // Reserved selectors are rejected rather than aliased to the ID register.
        switch (transfer.opcode2) {
            case 0U:
            case 3U:
            case 4U:
            case 5U:
            case 6U:
            case 7U:
                if (!cp15.arm946.idCodeConfigured)
                    return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
                cpu.registers[transfer.rd] = cp15.arm946.idCode;
                return {ArmCp15ExecutionStatus::kExecuted, cp15.arm946.idCode};
            case 1U:
                if (!cp15.arm946.cacheTypeConfigured)
                    return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
                cpu.registers[transfer.rd] = cp15.arm946.cacheType;
                return {ArmCp15ExecutionStatus::kExecuted, cp15.arm946.cacheType};
            case 2U:
                if (!cp15.arm946.tcmSizeConfigured)
                    return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
                cpu.registers[transfer.rd] = cp15.arm946.tcmSize;
                return {ArmCp15ExecutionStatus::kExecuted, cp15.arm946.tcmSize};
            default:
                return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
        }
    }

    if (transfer.crn == 1U) {
        if (!cp15.arm11.controlRegisterConfigured)
            return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
        cpu.registers[transfer.rd] = cp15.arm11.controlRegister;
        return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.controlRegister};
    }

    // ARM11 MPCore: c0,c0,0=Main ID, 1=Cache Type, 3=TLB Type.
    switch (transfer.opcode2) {
        case 0U:
            if (!cp15.arm11.mainIdCodeConfigured)
                return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
            cpu.registers[transfer.rd] = cp15.arm11.mainIdCode;
            return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.mainIdCode};
        case 1U:
            if (!cp15.arm11.cacheTypeConfigured)
                return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
            cpu.registers[transfer.rd] = cp15.arm11.cacheType;
            return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.cacheType};
        case 3U:
            if (!cp15.arm11.tlbTypeConfigured)
                return {ArmCp15ExecutionStatus::kUnconfiguredIdentity, 0U};
            cpu.registers[transfer.rd] = cp15.arm11.tlbType;
            return {ArmCp15ExecutionStatus::kExecuted, cp15.arm11.tlbType};
        default:
            return {ArmCp15ExecutionStatus::kUnsupportedRegister, 0U};
    }
}

} // namespace cyber3ds
