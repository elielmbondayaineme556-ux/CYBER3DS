#pragma once

#include "arm_cpu_profile.h"
#include <cstdint>

namespace cyber3ds {

enum class ArmCp15DecodeStatus : std::uint8_t {
    kDecoded = 0,
    kUnsupportedTarget = 1,
    kInvalidCondition = 2,
    kNotCp15Transfer = 3,
    kUnsupportedEncoding = 4,
};

enum class ArmCp15TransferDirection : std::uint8_t {
    kWriteToCoprocessor = 0, // MCR
    kReadFromCoprocessor = 1 // MRC
};

struct DecodedArmCp15Transfer {
    ArmCp15DecodeStatus status;
    ArmCp15TransferDirection direction;
    std::uint8_t condition;
    std::uint8_t opcode1;
    std::uint8_t crn;
    std::uint8_t rd;
    std::uint8_t opcode2;
    std::uint8_t crm;
};

// Recognizes A32 MRC/MCR transfers specifically targeting coprocessor 15.
// This is decoding only: it does not access registers or change CPU state.
DecodedArmCp15Transfer decodeArmCp15Transfer(
        std::uint32_t word, CpuTarget target) noexcept;

} // namespace cyber3ds
