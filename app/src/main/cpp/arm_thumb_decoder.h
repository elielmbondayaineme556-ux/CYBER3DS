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
    kAddRegister = 9,
    kSubRegister = 10
};

struct DecodedArmThumbInstruction {
    ArmThumbDecodeStatus status;
    ArmThumbOperation operation;
    std::uint8_t rd;
    std::uint8_t rs;
    std::uint8_t immediate;
};

// Recognizes a deliberately limited subset of Thumb-1 16-bit formats.
DecodedArmThumbInstruction decodeArmThumbInstruction(
        std::uint16_t instruction) noexcept;

}  // namespace cyber3ds
