#pragma once

#include "arm_data_processing.h"

#include <cstdint>

namespace cyber3ds {

struct ArmInstructionStepResult {
    ArmDecodeStatus decode_status;
    ArmExecutionStatus execution_status;
    std::uint32_t value;
};

// Executes supported A32 data-processing, MUL/MLA, or immediate B/BL instructions.
// For B/BL, R15 holds the current instruction address; a taken branch writes
// the destination to R15. Other instructions do not advance R15.
// This is not a fetch loop, full CPU, or game emulator.
ArmInstructionStepResult executeArmA32Instruction(
        std::uint32_t instruction_word,
        CpuTarget target,
        ArmCpuState& state) noexcept;

// Execute a supported 16-bit Thumb branch. R15 holds the current address.
// Unsupported instructions leave state unchanged.
ArmInstructionStepResult executeArmThumbBranch(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;

// Execute Thumb-1 conditional B (conditions 0..13).
ArmInstructionStepResult executeArmThumbConditionalBranch(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb-1 BX/BLX register. Unsupported instructions leave state unchanged.
ArmInstructionStepResult executeArmThumbExchange(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb-1 MOVS/CMP/ADDS/SUBS immediate; R15 is not advanced.
ArmInstructionStepResult executeArmThumbImmediate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb-1 register ALU operations (low registers); does not advance R15.
ArmInstructionStepResult executeArmThumbAlu(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb-1 immediate LSL/LSR/ASR; R15 is not advanced.
ArmInstructionStepResult executeArmThumbShiftImmediate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb-1 three-operand ADD/SUB (register or imm3); R15 is not advanced.
ArmInstructionStepResult executeArmThumbAddSubtract(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Thumb high-register ADD/CMP/MOV; BX/BLX handled separately.
ArmInstructionStepResult executeArmThumbHighRegister(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;


 // Read an aligned little-endian word via the caller's memory bus.
 // A failed read leaves CPU state unchanged. R15 is the current instruction address.
using ArmReadWord = bool (*)(void*, std::uint32_t, std::uint32_t&) noexcept;
ArmInstructionStepResult executeArmThumbLiteralLoad(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord read_word, void* context) noexcept;


 // Thumb immediate word LDR/STR; aligned addresses only. Bus writes must be
 // atomic on failure. R15 and flags are not modified.
using ArmWriteWord = bool (*)(void*, std::uint32_t, std::uint32_t) noexcept;
ArmInstructionStepResult executeArmThumbWordTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord read_word, ArmWriteWord write_word, void* context) noexcept;


 // Thumb immediate byte LDRB/STRB. Loads zero-extend; stores use the low byte.
 // Bus writes must be atomic on failure. R15 and flags are unchanged.
using ArmReadByte = bool (*)(void*, std::uint32_t, std::uint8_t&) noexcept;
using ArmWriteByte = bool (*)(void*, std::uint32_t, std::uint8_t) noexcept;
ArmInstructionStepResult executeArmThumbByteTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadByte read_byte, ArmWriteByte write_byte, void* context) noexcept;


 // Thumb immediate LDRH/STRH, aligned addresses only. Bus writes must be
 // atomic on failure. Loads zero-extend; R15 and flags remain unchanged.
using ArmReadHalfword = bool (*)(void*, std::uint32_t, std::uint16_t&) noexcept;
using ArmWriteHalfword = bool (*)(void*, std::uint32_t, std::uint16_t) noexcept;
ArmInstructionStepResult executeArmThumbHalfwordTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadHalfword read_halfword, ArmWriteHalfword write_halfword, void* context) noexcept;

// Thumb register-offset LDRSB/LDRSH. Signed loads; aligned halfwords only.
// Failed reads leave CPU state unchanged. R15 and flags are unchanged.
ArmInstructionStepResult executeArmThumbSignedLoad(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadByte read_byte, ArmReadHalfword read_halfword, void* context) noexcept;

// Thumb register-offset loads and stores; aligned words/halfwords only.
// Bus writes must be atomic on failure. R15 and flags remain unchanged.
ArmInstructionStepResult executeArmThumbRegisterTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord rw, ArmWriteWord ww, ArmReadByte rb, ArmWriteByte wb,
        ArmReadHalfword rh, ArmWriteHalfword wh, void* context) noexcept;

// Thumb SP-relative word LDR/STR. Aligned accesses only; flags and R15 unchanged.
ArmInstructionStepResult executeArmThumbSpTransfer(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state,
        ArmReadWord rw, ArmWriteWord ww, void* context) noexcept;

// Thumb ADR / ADD Rd, SP, #imm; ADD/SUB SP, #imm. Flags unchanged.
ArmInstructionStepResult executeArmThumbAddressGenerate(
        std::uint16_t instruction, CpuTarget target, ArmCpuState& state) noexcept;

}  // namespace cyber3ds
