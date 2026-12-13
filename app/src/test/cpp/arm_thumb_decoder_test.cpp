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

    decoded = decodeArmThumbInstruction(0xE000U);
    assert(decoded.status == ArmThumbDecodeStatus::kUnsupported);
    decoded = decodeArmThumbInstruction(0x4800U);
    assert(decoded.status == ArmThumbDecodeStatus::kUnsupported);
    return 0;
}
