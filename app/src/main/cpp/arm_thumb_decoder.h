#pragma once

#include <cstdint>

namespace cyber3ds {

enum class ArmThumbDecodeStatus : std::uint8_t {
    kDecoded = 0,
    kUnsupported = 1
};

enum class ArmThumbOperation : std::uint8_t {
    kLslImmediate = 0,
    kLsrImmediate = 1,
    kAsrImmediate = 2,
    kMovImmediate = 3,
    kCmpImmediate = 4,
    kAddImmediate = 5,
    kSubImmediate = 6,
    kAndRegister = 7,
    kEorRegister = 8,
    kOrrRegister = 9,
    kBicRegister = 10,
    kMvnRegister = 11,
    kAdcRegister = 12,
    kSbcRegister = 13,
    kTstRegister = 14,
    kNegRegister = 15,
    kCmpRegister = 16,
    kCmnRegister = 17,
    kMulRegister = 18,
    kLslRegister = 19,
    kLsrRegister = 20,
    kAsrRegister = 21,
    kRorRegister = 22
};

struct DecodedArmThumbInstruction {
    ArmThumbDecodeStatus status;
    ArmThumbOperation operation;
    std::uint8_t rd;
    std::uint8_t rs;
    std::uint8_t immediate;
};

// Recognizes a deliberately limited subset of Thumb-1 16-bit formats.
// This function decodes only; it does not execute code.
DecodedArmThumbInstruction decodeArmThumbInstruction(
        std::uint16_t instruction) noexcept;

}  // namespace cyber3ds
