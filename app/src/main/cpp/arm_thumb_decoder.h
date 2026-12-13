#pragma once

#include <cstdint>

namespace cyber3ds {

enum class ArmThumbDecodeStatus : std::uint8_t {
    kDecoded = 0,
    kUnsupported = 1
};

enum class ArmThumbOperation : std::uint8_t {
    kLslImmediate = 0,
    kMovImmediate = 1,
    kCmpImmediate = 2,
    kAddImmediate = 3,
    kSubImmediate = 4
};

struct DecodedArmThumbInstruction {
    ArmThumbDecodeStatus status;
    ArmThumbOperation operation;
    std::uint8_t rd;
    std::uint8_t rs;
    std::uint8_t immediate;
};

// Recognizes only five Thumb-1 16-bit formats. This function does not execute code.
DecodedArmThumbInstruction decodeArmThumbInstruction(
        std::uint16_t instruction) noexcept;

}  // namespace cyber3ds
