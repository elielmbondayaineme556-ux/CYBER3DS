#include "arm_thumb_decoder.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    auto decoded = decodeArmThumbInstruction(0x0000U);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kLslImmediate);
    assert(decoded.rd == 0U && decoded.rs == 0U && decoded.immediate == 0U);

    decoded = decodeArmThumbInstruction(0x08CAU);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kLsrImmediate);
    assert(decoded.rd == 2U && decoded.rs == 1U && decoded.immediate == 3U);

    decoded = decodeArmThumbInstruction(0x1008U);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kAsrImmediate);
    assert(decoded.rd == 0U && decoded.rs == 1U && decoded.immediate == 0U);

    decoded = decodeArmThumbInstruction(0x23A5U);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kMovImmediate);
    assert(decoded.rd == 3U && decoded.immediate == 0xA5U);

    decoded = decodeArmThumbInstruction(0x2A7FU);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kCmpImmediate);
    assert(decoded.rd == 2U && decoded.immediate == 0x7FU);

    decoded = decodeArmThumbInstruction(0x3112U);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kAddImmediate);
    assert(decoded.rd == 1U && decoded.immediate == 0x12U);

    decoded = decodeArmThumbInstruction(0x3C34U);
    assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
    assert(decoded.operation == ArmThumbOperation::kSubImmediate);
    assert(decoded.rd == 4U && decoded.immediate == 0x34U);

    const std::uint16_t extendedOps[] = {
        0x4148U, 0x4188U, 0x4208U, 0x4248U,
        0x4288U, 0x42C8U, 0x4348U
    };
    const ArmThumbOperation expectedOps[] = {
        ArmThumbOperation::kAdcRegister, ArmThumbOperation::kSbcRegister,
        ArmThumbOperation::kTstRegister, ArmThumbOperation::kNegRegister,
        ArmThumbOperation::kCmpRegister, ArmThumbOperation::kCmnRegister,
        ArmThumbOperation::kMulRegister
    };
    for (unsigned i = 0U; i < 7U; ++i) {
        decoded = decodeArmThumbInstruction(extendedOps[i]);
        assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
        assert(decoded.operation == expectedOps[i]);
    }

    const std::uint16_t shiftOps[] = {0x4088U, 0x40C8U, 0x4108U, 0x41C8U};
    const ArmThumbOperation expectedShifts[] = {
        ArmThumbOperation::kLslRegister, ArmThumbOperation::kLsrRegister,
        ArmThumbOperation::kAsrRegister, ArmThumbOperation::kRorRegister
    };
    for (unsigned i = 0U; i < 4U; ++i) {
        decoded = decodeArmThumbInstruction(shiftOps[i]);
        assert(decoded.status == ArmThumbDecodeStatus::kDecoded);
        assert(decoded.operation == expectedShifts[i]);
    }

    decoded = decodeArmThumbInstruction(0xE000U);
    assert(decoded.status == ArmThumbDecodeStatus::kUnsupported);
    decoded = decodeArmThumbInstruction(0x4800U);
    assert(decoded.status == ArmThumbDecodeStatus::kUnsupported);
    return 0;
}
