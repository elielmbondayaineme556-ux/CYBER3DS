#include "arm_unified_step.h"
#include "arm_cp15_execution.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 64U> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState state{};

    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 5U));
    const auto add = executeArmA32UnifiedStep(0xE0810002U,
            CpuTarget::kArm11, state, memory);
    assert(add.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(add.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(add.executionStatus == ArmExecutionStatus::kExecuted);
    assert(add.value == 12U);

    // Multiply instructions must also pass through the production unified dispatcher.
    // MUL: 7 * 6 = 42, with no changes to the flags when S=0.
    assert(writeArmRegister(state, 1U, 7U));
    assert(writeArmRegister(state, 2U, 6U));
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    const auto mul = executeArmA32UnifiedStep(0xE0000291U,
            CpuTarget::kArm9, state, memory);
    assert(mul.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(mul.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(mul.executionStatus == ArmExecutionStatus::kExecuted);
    assert(mul.value == 42U && state.registers[0U] == 42U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // MLA adds the accumulator and writes the result through the same path.
    assert(writeArmRegister(state, 4U, 5U));
    const auto mla = executeArmA32UnifiedStep(0xE0234291U,
            CpuTarget::kArm11, state, memory);
    assert(mla.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(mla.executionStatus == ArmExecutionStatus::kExecuted);
    assert(mla.value == 47U && state.registers[3U] == 47U);

    // UMULL writes both halves of the 64-bit result.
    assert(writeArmRegister(state, 2U, 0xFFFFFFFFU));
    assert(writeArmRegister(state, 3U, 2U));
    const auto umull = executeArmA32UnifiedStep(0xE0810392U,
            CpuTarget::kArm9, state, memory);
    assert(umull.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(umull.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[0U] == 0xFFFFFFFEU);
    assert(state.registers[1U] == 1U);

    // A failed condition must leave both multiply destinations unchanged.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    assert(writeArmRegister(state, 0U, 0xA5A5A5A5U));
    const auto beforeSkippedMul = state.registers;
    const auto skippedMul = executeArmA32UnifiedStep(0x00000291U,
            CpuTarget::kArm11, state, memory);
    assert(skippedMul.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(skippedMul.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeSkippedMul);

    assert(writeArmRegister(state, 1U, 16U));
    assert(writeArmRegister(state, 2U, 0x12345678U));
    const auto store = executeArmA32UnifiedStep(0xE5812004U,
            CpuTarget::kArm11, state, memory);
    assert(store.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(store.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(store.address == 20U && store.value == 0x12345678U);

    const auto load = executeArmA32UnifiedStep(0xE5913004U,
            CpuTarget::kArm11, state, memory);
    std::uint32_t value = 0U;
    assert(load.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(load.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 0x12345678U);

    // Extra load/store instructions are routed through the unified A32 step.
    assert(writeArmRegister(state, 1U, 24U));
    assert(writeArmRegister(state, 2U, 0xBEEFU));
    const auto strh = executeArmA32UnifiedStep(0xE1C120B0U,
            CpuTarget::kArm11, state, memory);
    assert(strh.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(strh.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    const auto ldrh = executeArmA32UnifiedStep(0xE1D130B0U,
            CpuTarget::kArm11, state, memory);
    assert(ldrh.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(ldrh.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 0xBEEFU);
    // Signed extra transfers also pass through the unified A32 dispatcher.
    assert(memory.write8(25U, 0x80U));
    const auto ldrsb = executeArmA32UnifiedStep(0xE1D140D1U,
            CpuTarget::kArm11, state, memory);
    assert(ldrsb.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(ldrsb.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(ldrsb.value == 0xFFFFFF80U);
    assert(readArmRegister(state, 4U, value) && value == 0xFFFFFF80U);

    assert(memory.write16(26U, 0x8001U));
    const auto ldrsh = executeArmA32UnifiedStep(0xE1D150F2U,
            CpuTarget::kArm11, state, memory);
    assert(ldrsh.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(ldrsh.memoryStatus == ArmMemoryTransferStatus::kExecuted);
    assert(ldrsh.value == 0xFFFF8001U);
    assert(readArmRegister(state, 5U, value) && value == 0xFFFF8001U);

    // A condition-failed extra load must not alter its destination register.
    assert(writeArmRegister(state, 6U, 0xCAFEBABEU));
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto skippedLdrh = executeArmA32UnifiedStep(0x01D160B0U,
            CpuTarget::kArm11, state, memory);
    assert(skippedLdrh.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(skippedLdrh.memoryStatus == ArmMemoryTransferStatus::kConditionFailed);
    assert(skippedLdrh.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(readArmRegister(state, 6U, value) && value == 0xCAFEBABEU);

    const auto branch = executeArmA32UnifiedStep(0xEA000002U,
            CpuTarget::kArm11, state, memory);
    assert(branch.kind == ArmUnifiedStepKind::kBranch);
    assert(branch.executionStatus == ArmExecutionStatus::kExecuted);
    assert(branch.value == 16U);
    // Unified execution commits the immediate branch destination to R15.
    assert(state.registers[kArmProgramCounter] == 16U);

    const auto skippedBranch = executeArmA32UnifiedStep(0x0A000002U,
            CpuTarget::kArm11, state, memory);
    assert(skippedBranch.kind == ArmUnifiedStepKind::kBranch);
    assert(skippedBranch.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers[kArmProgramCounter] == 16U);

    // BL commits its branch target and writes the architectural return address.
    state.registers[kArmProgramCounter] = 0x100U;
    const auto branchLink = executeArmA32UnifiedStep(0xEB000001U,
            CpuTarget::kArm11, state, memory);
    assert(branchLink.kind == ArmUnifiedStepKind::kBranch);
    assert(branchLink.executionStatus == ArmExecutionStatus::kExecuted);
    assert(branchLink.value == 0x10CU);
    assert(state.registers[kArmProgramCounter] == 0x10CU);
    assert(state.registers[14] == 0x104U);

    // A32 BX r4 switches to Thumb using target bit 0.
    state.registers[4] = 0x00000021U;
    const auto bxThumb = executeArmA32UnifiedStep(0xE12FFF14U,
            CpuTarget::kArm11, state, memory);
    assert(bxThumb.kind == ArmUnifiedStepKind::kBranch);
    assert(bxThumb.executionStatus == ArmExecutionStatus::kExecuted);
    assert(bxThumb.value == 0x20U);
    assert(state.registers[kArmProgramCounter] == 0x20U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // BX preserves the arithmetic flags and leaves its source register unchanged.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    state.registers[4] = 0x00000033U;
    const auto bxThumbAligned = executeArmA32UnifiedStep(0xE12FFF14U,
            CpuTarget::kArm11, state, memory);
    assert(bxThumbAligned.executionStatus == ArmExecutionStatus::kExecuted);
    assert(bxThumbAligned.value == 0x32U);
    assert(state.registers[4] == 0x33U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // A condition-failed BX must not switch instruction-set state.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto skippedBx = executeArmA32UnifiedStep(0x012FFF14U,
            CpuTarget::kArm11, state, memory);
    assert(skippedBx.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // BX pc uses the architectural A32 PC value (current address + 8).
    state.registers[kArmProgramCounter] = 8U;
    const auto bxPc = executeArmA32UnifiedStep(0xE12FFF1FU,
            CpuTarget::kArm11, state, memory);
    assert(bxPc.executionStatus == ArmExecutionStatus::kExecuted);
    assert(bxPc.value == 16U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // An EQ BX with Z set is taken; an NE BX with Z set is skipped.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    state.registers[4] = 0x00000041U;
    const auto bxEq = executeArmA32UnifiedStep(0x012FFF14U,
            CpuTarget::kArm11, state, memory);
    assert(bxEq.executionStatus == ArmExecutionStatus::kExecuted);
    assert(bxEq.value == 0x40U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    const auto bxNeSkipped = executeArmA32UnifiedStep(0x112FFF14U,
            CpuTarget::kArm11, state, memory);
    assert(bxNeSkipped.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // BLX Rm links back to A32 and branches to a Thumb target.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = 0x100U;
    state.registers[4] = 0x00000031U;
    const auto blxThumb = executeArmA32UnifiedStep(0xE12FFF34U,
            CpuTarget::kArm11, state, memory);
    assert(blxThumb.kind == ArmUnifiedStepKind::kBranch);
    assert(blxThumb.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(blxThumb.executionStatus == ArmExecutionStatus::kExecuted);
    assert(blxThumb.value == 0x30U);
    assert(state.registers[kArmProgramCounter] == 0x30U);
    assert(state.registers[14] == 0x104U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // BLX Rm entering ARM state keeps the return address ARM-aligned.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = 0x200U;
    state.registers[4] = 0x00000044U;
    const auto blxArm = executeArmA32UnifiedStep(0xE12FFF34U,
            CpuTarget::kArm9, state, memory);
    assert(blxArm.executionStatus == ArmExecutionStatus::kExecuted);
    assert(blxArm.value == 0x44U);
    assert(state.registers[14] == 0x204U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kA32);

    // BLX is rejected for an unknown CPU target without changing CPU state.
    const auto blxBeforeRegisters = state.registers;
    const auto blxBeforeCpsr = state.cpsr;
    const auto blxUnknown = executeArmA32UnifiedStep(0xE12FFF34U,
            CpuTarget::kUnknown, state, memory);
    assert(blxUnknown.decodeStatus == ArmDecodeStatus::kUnsupportedTarget);
    assert(state.registers == blxBeforeRegisters);
    assert(state.cpsr == blxBeforeCpsr);

    // BLX R15 is unpredictable and must be rejected without state changes.
    state.registers[kArmProgramCounter] = 0x300U;
    const auto blxPcRegistersBefore = state.registers;
    const auto blxPcCpsrBefore = state.cpsr;
    const auto blxPc = executeArmA32UnifiedStep(0xE12FFF3FU,
            CpuTarget::kArm11, state, memory);
    assert(blxPc.executionStatus == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers == blxPcRegistersBefore);
    assert(state.cpsr == blxPcCpsrBefore);

    // BLX immediate is unconditional (cond=0xF) and must bypass B/BL decoding.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = 0x500U;
    const auto blxImmediate = executeArmA32UnifiedStep(
            0xFA000001U, CpuTarget::kArm11, state, memory);
    assert(blxImmediate.kind == ArmUnifiedStepKind::kBranch);
    assert(blxImmediate.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(blxImmediate.executionStatus == ArmExecutionStatus::kExecuted);
    assert(blxImmediate.value == 0x50CU);
    assert(state.registers[kArmProgramCounter] == 0x50CU);
    assert(state.registers[14] == 0x505U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // BLX immediate H bit contributes bit 1 to the Thumb destination.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = 0x700U;
    const auto blxImmediateHalfword = executeArmA32UnifiedStep(
            0xFB000000U, CpuTarget::kArm9, state, memory);
    assert(blxImmediateHalfword.executionStatus == ArmExecutionStatus::kExecuted);
    assert(blxImmediateHalfword.value == 0x70AU);
    assert(state.registers[14] == 0x705U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // A negative BLX immediate displacement is sign-extended correctly.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    state.registers[kArmProgramCounter] = 0x800U;
    const auto blxImmediateNegative = executeArmA32UnifiedStep(
            0xFAFFFFFFU, CpuTarget::kArm11, state, memory);
    assert(blxImmediateNegative.executionStatus == ArmExecutionStatus::kExecuted);
    assert(blxImmediateNegative.value == 0x804U);
    assert(state.registers[14] == 0x805U);
    assert(readArmInstructionSetState(state) == ArmInstructionSetState::kThumb);

    // Empty register lists remain unsupported in the bounded LDM/STM subset.
    const auto emptyMultiple = executeArmA32UnifiedStep(0xE8000000U,
            CpuTarget::kArm11, state, memory);
    assert(emptyMultiple.kind == ArmUnifiedStepKind::kMemoryTransfer);
    assert(emptyMultiple.memoryStatus == ArmMemoryTransferStatus::kUnsupportedEncoding);
    const auto unsupported = executeArmA32UnifiedStep(0xEF000000U,
            CpuTarget::kArm11, state, memory);
    assert(unsupported.kind == ArmUnifiedStepKind::kUnsupportedClass);

    const auto badTarget = executeArmA32UnifiedStep(0xE0810002U,
            CpuTarget::kUnknown, state, memory);
    assert(badTarget.kind == ArmUnifiedStepKind::kDataProcessing);
    assert(badTarget.decodeStatus == ArmDecodeStatus::kUnsupportedTarget);

    // BX must reject an unknown CPU target before changing PC or CPSR.
    writeArmInstructionSetState(state, ArmInstructionSetState::kA32);
    assert(writeArmRegister(state, kArmProgramCounter, 0x80U));
    assert(writeArmRegister(state, 4U, 0x00000051U));
    const auto bxUnknownRegistersBefore = state.registers;
    const auto bxUnknownCpsrBefore = state.cpsr;
    const auto bxUnknown = executeArmA32UnifiedStep(0xE12FFF14U,
            CpuTarget::kUnknown, state, memory);
    assert(bxUnknown.kind == ArmUnifiedStepKind::kBranch);
    assert(bxUnknown.decodeStatus == ArmDecodeStatus::kUnsupportedTarget);
    assert(bxUnknown.executionStatus == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers == bxUnknownRegistersBefore);
    assert(state.cpsr == bxUnknownCpsrBefore);

    // CP15 transfers are recognized by the unified dispatcher but are not
    // executed until profile-specific register semantics are implemented.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto beforeCp15Registers = state.registers;
    const auto beforeCp15Cpsr = state.cpsr;
    const auto cp15Mcr = executeArmA32UnifiedStep(
            0xEE010F10U, CpuTarget::kArm9, state, memory);
    assert(cp15Mcr.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Mcr.decodeStatus == ArmDecodeStatus::kDecoded);
    assert(cp15Mcr.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == beforeCp15Registers && state.cpsr == beforeCp15Cpsr);

    const auto cp15Mrc = executeArmA32UnifiedStep(
            0xEE112F10U, CpuTarget::kArm11, state, memory);
    assert(cp15Mrc.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Mrc.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == beforeCp15Registers && state.cpsr == beforeCp15Cpsr);

    // A failed EQ condition is skipped without touching CPU state.
    const auto cp15Skipped = executeArmA32UnifiedStep(
            0x0E010F10U, CpuTarget::kArm11, state, memory);
    assert(cp15Skipped.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Skipped.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeCp15Registers && state.cpsr == beforeCp15Cpsr);

    const auto cp15Unknown = executeArmA32UnifiedStep(
            0xEE010F10U, CpuTarget::kUnknown, state, memory);
    assert(cp15Unknown.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Unknown.decodeStatus == ArmDecodeStatus::kUnsupportedTarget);
    assert(state.registers == beforeCp15Registers && state.cpsr == beforeCp15Cpsr);

    // CP15 identity reads use an injected implementation ID and enforce privilege.
    assert(writeArmProcessorMode(state, ArmProcessorMode::kSupervisor));
    configureArmCp15Identity(state.cp15, CpuTarget::kArm9, 0x4104A946U);
    const auto cp15Arm9Id = executeArmA32UnifiedStep(
            0xEE106F10U, CpuTarget::kArm9, state, memory); // MRC p15,0,r6,c0,c0,0
    assert(cp15Arm9Id.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Arm9Id.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x4104A946U);
    const auto cp15Arm9IdAlias = executeArmA32UnifiedStep(
            0xEE106F70U, CpuTarget::kArm9, state, memory); // opcode2=3 aliases ID
    assert(cp15Arm9IdAlias.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x4104A946U);

    configureArm946Cp15CacheType(state.cp15, 0x0D172172U);
    const auto cp15Arm9Cache = executeArmA32UnifiedStep(
            0xEE106F30U, CpuTarget::kArm9, state, memory); // MRC p15,0,r6,c0,c0,1
    assert(cp15Arm9Cache.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x0D172172U);

    configureArm946Cp15TcmSize(state.cp15, 0x00000020U);
    const auto cp15Arm9Tcm = executeArmA32UnifiedStep(
            0xEE106F50U, CpuTarget::kArm9, state, memory); // MRC p15,0,r6,c0,c0,2
    assert(cp15Arm9Tcm.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x00000020U);

    // ARM946E-S Control Register c1,c0,0 is exposed as configured state.
    configureArm946Cp15Control(state.cp15, 0x00010005U);
    const auto cp15Arm9Control = executeArmA32UnifiedStep(
            0xEE116F10U, CpuTarget::kArm9, state, memory); // MRC p15,0,r6,c1,c0,0
    assert(cp15Arm9Control.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x00010005U);

    configureArmCp15Identity(state.cp15, CpuTarget::kArm11, 0x410FB767U);
    const auto cp15Arm11Id = executeArmA32UnifiedStep(
            0xEE107F10U, CpuTarget::kArm11, state, memory); // MRC p15,0,r7,c0,c0,0
    assert(cp15Arm11Id.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
    assert(cp15Arm11Id.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[7U] == 0x410FB767U);

    // ARM11 MPCore Control Register c1,c0,0 is separately configured.
    configureArm11Cp15Control(state.cp15, 0x00054078U);
    const auto cp15Arm11Control = executeArmA32UnifiedStep(
            0xEE117F10U, CpuTarget::kArm11, state, memory); // MRC p15,0,r7,c1,c0,0
    assert(cp15Arm11Control.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[7U] == 0x00054078U);

    configureArm11Cp15CacheType(state.cp15, 0x1D192992U);
    const auto cp15Arm11Cache = executeArmA32UnifiedStep(
            0xEE107F30U, CpuTarget::kArm11, state, memory); // MRC p15,0,r7,c0,c0,1
    assert(cp15Arm11Cache.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[7U] == 0x1D192992U);

    // ARM11 MPCore c0,c0,3 exposes TLB Type; its value is configured
    // by the selected machine rather than guessed by the CPU model.
    configureArm11Cp15TlbType(state.cp15, 0x00000101U);
    const auto cp15Arm11Tlb = executeArmA32UnifiedStep(
            0xEE107F70U, CpuTarget::kArm11, state, memory); // MRC p15,0,r7,c0,c0,3
    assert(cp15Arm11Tlb.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[7U] == 0x00000101U);

    // User mode cannot access CP15; no general register is changed.
    assert(writeArmProcessorMode(state, ArmProcessorMode::kUser));
    const auto cp15BeforeUser = state.registers;
    const auto cp15User = executeArmA32UnifiedStep(
            0xEE107F10U, CpuTarget::kArm11, state, memory);
    assert(cp15User.executionStatus == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers == cp15BeforeUser);

    // CP15 ID registers are read-only; MCR and unsupported selectors are rejected.
    assert(writeArmProcessorMode(state, ArmProcessorMode::kSupervisor));
    const auto cp15BeforeWrite = state.registers;
    const auto cp15Write = executeArmA32UnifiedStep(
            0xEE000F10U, CpuTarget::kArm11, state, memory);
    assert(cp15Write.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == cp15BeforeWrite);

    // Control-register writes are deliberately not enabled until architectural
    // side effects and privilege/exception behavior are implemented.
    const auto cp15ControlWrite = executeArmA32UnifiedStep(
            0xEE016F10U, CpuTarget::kArm11, state, memory); // MCR p15,0,r6,c1,c0,0
    assert(cp15ControlWrite.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == cp15BeforeWrite);

    // c1 has only the modeled opcode2=0 selector.
    const auto cp15UnknownControlSelector = executeArmA32UnifiedStep(
            0xEE117F30U, CpuTarget::kArm11, state, memory);
    assert(cp15UnknownControlSelector.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == cp15BeforeWrite);

    const auto cp15UnknownSelector = executeArmA32UnifiedStep(
            0xEE107F50U, CpuTarget::kArm11, state, memory);
    assert(cp15UnknownSelector.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == cp15BeforeWrite);

    // The configured CPU target must match the selected execution profile.
    const auto cp15WrongProfile = executeArmA32UnifiedStep(
            0xEE106F70U, CpuTarget::kArm9, state, memory);
    assert(cp15WrongProfile.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);

    // Direct callers can construct a decoded transfer without the decoder.
    // Reject every out-of-range destination before indexing the register bank.
    auto invalidRd = decodeArmCp15Transfer(0xEE107F10U, CpuTarget::kArm11);
    const auto beforeInvalidRd = state.registers;
    for (const std::uint8_t rd : {std::uint8_t{15}, std::uint8_t{16}, std::uint8_t{255}}) {
        invalidRd.rd = rd;
        const auto result = executeArmCp15Transfer(invalidRd, CpuTarget::kArm11, state, state.cp15);
        assert(result.status == ArmCp15ExecutionStatus::kUnsupportedRegister);
        assert(state.registers == beforeInvalidRd);
    }

    // Reconfiguring the identity must clear all stale CP15 bank values.
    configureArmCp15Identity(state.cp15, CpuTarget::kArm9, 0x12345678U);
    assert(state.cp15.arm946.idCodeConfigured);
    assert(!state.cp15.arm946.cacheTypeConfigured);
    assert(!state.cp15.arm946.tcmSizeConfigured);
    assert(!state.cp15.arm946.controlRegisterConfigured);
    assert(!state.cp15.arm11.mainIdCodeConfigured);
    assert(!state.cp15.arm11.cacheTypeConfigured);
    assert(!state.cp15.arm11.tlbTypeConfigured);
    assert(!state.cp15.arm11.controlRegisterConfigured);
    const auto beforeUnconfigured = state.registers;
    const auto staleControl = executeArmA32UnifiedStep(
            0xEE116F10U, CpuTarget::kArm9, state, memory);
    assert(staleControl.executionStatus == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers == beforeUnconfigured);
    // Configuration for the other CPU must not modify the active bank.
    configureArm11Cp15Control(state.cp15, 0xFFFFFFFFU);
    assert(!state.cp15.arm11.controlRegisterConfigured);
    assert(!state.cp15.arm946.controlRegisterConfigured);
    const auto newIdentity = executeArmA32UnifiedStep(
            0xEE106F10U, CpuTarget::kArm9, state, memory);
    assert(newIdentity.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x12345678U);

    // Conditional MRC must not access CP15 or change registers when EQ fails.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto beforeConditional = state.registers;
    const auto skipped = executeArmA32UnifiedStep(
            0x0E106F10U, CpuTarget::kArm9, state, memory); // MRCEQ
    assert(skipped.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeConditional);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    const auto taken = executeArmA32UnifiedStep(
            0x0E106F10U, CpuTarget::kArm9, state, memory);
    assert(taken.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x12345678U);

    // NE must be the inverse of EQ for the same configured CP15 register.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    const auto beforeNe = state.registers;
    const auto skippedNe = executeArmA32UnifiedStep(
            0x1E106F10U, CpuTarget::kArm9, state, memory); // MRCNE
    assert(skippedNe.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeNe);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto takenNe = executeArmA32UnifiedStep(
            0x1E106F10U, CpuTarget::kArm9, state, memory);
    assert(takenNe.executionStatus == ArmExecutionStatus::kExecuted);
    assert(state.registers[6U] == 0x12345678U);
    // A failed condition must suppress even a privileged CP15 access.
    assert(writeArmProcessorMode(state, ArmProcessorMode::kUser));
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto beforeUserSkip = state.registers;
    const auto userSkip = executeArmA32UnifiedStep(
            0x0E106F10U, CpuTarget::kArm9, state, memory); // MRCEQ
    assert(userSkip.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeUserSkip);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    const auto userTaken = executeArmA32UnifiedStep(
            0x0E106F10U, CpuTarget::kArm9, state, memory);
    assert(userTaken.executionStatus == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers == beforeUserSkip);

    // Unsupported unconditional CP15 encodings must not fall through to ALU.
    const auto beforeInvalidCondition = state.registers;
    const auto beforeInvalidCpsr = state.cpsr;
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (const std::uint32_t word : {0xFE107F10U, 0xFE007F10U}) {
            const auto invalid = executeArmA32UnifiedStep(word, target, state, memory);
            assert(invalid.kind == ArmUnifiedStepKind::kCoprocessorTransfer);
            assert(invalid.decodeStatus == ArmDecodeStatus::kUnsupportedEncoding);
            assert(invalid.executionStatus == ArmExecutionStatus::kInvalidInstruction);
            assert(state.registers == beforeInvalidCondition);
            assert(state.cpsr == beforeInvalidCpsr);
        }
    }

    // A skipped privileged write must not alter the configured CP15 bank.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const auto beforeSkippedWrite = state.registers;
    const auto skippedWrite = executeArmA32UnifiedStep(
            0x0E016F10U, CpuTarget::kArm9, state, memory); // MCREQ
    assert(skippedWrite.executionStatus == ArmExecutionStatus::kConditionFailed);
    assert(state.registers == beforeSkippedWrite);
    assert(state.cp15.target == CpuTarget::kArm9);
    assert(state.cp15.arm946.idCode == 0x12345678U);
    assert(!state.cp15.arm946.controlRegisterConfigured);
    // An executed user-mode write must be rejected without changing CP15.
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    const auto deniedWrite = executeArmA32UnifiedStep(
            0x0E016F10U, CpuTarget::kArm9, state, memory);
    assert(deniedWrite.executionStatus == ArmExecutionStatus::kInvalidInstruction);
    assert(state.registers == beforeSkippedWrite);
    assert(state.cp15.arm946.idCode == 0x12345678U);
    assert(!state.cp15.arm946.controlRegisterConfigured);

    std::cout << "ARM unified single-step dispatcher tests passed\n";
    return 0;
}
