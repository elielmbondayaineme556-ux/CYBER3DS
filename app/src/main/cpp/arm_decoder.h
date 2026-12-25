#pragma once

#include "cpu_module.h"
#include "arm_cpu_profile.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmDecodeStatus : std::uint8_t {
    kDecoded = 0,
    kUnsupportedTarget = 1,
    kInvalidCondition = 2,
    kUnsupportedEncoding = 3,
};

enum class ArmDataOperation : std::uint8_t {
    kAnd, kEor, kSub, kRsb, kAdd, kAdc, kSbc, kRsc, kOrr, kMov, kCmp, kCmn, kTst, kTeq, kBic, kMvn
};

struct DecodedArmInstruction {
    ArmDecodeStatus status;
    ArmDataOperation operation;
    std::uint8_t condition;
    std::uint8_t rn;
    std::uint8_t rd;
    std::uint8_t rm;
    std::uint8_t rotate;
    std::uint16_t immediate;
    bool immediate_operand;
    bool set_flags;
};

// Decodes a deliberately small ARM A32 data-processing subset.
// It never executes instructions or changes CPU state.
DecodedArmInstruction decodeArmA32(std::uint32_t word,
                                   CpuTarget target) noexcept;

// Validates the CPU architecture profile before decoding the shared A32 subset.
DecodedArmInstruction decodeArmA32(std::uint32_t word,
                                   const ArmCpuProfile& profile) noexcept;

}  // namespace cyber3ds
