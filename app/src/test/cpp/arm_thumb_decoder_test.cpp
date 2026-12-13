#include "arm_thumb_decoder.h"
#include <cassert>
#include <cstdint>
using namespace cyber3ds;
int main() {
    auto d = decodeArmThumbInstruction(0x0000U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kLslImmediate);
    d = decodeArmThumbInstruction(0x08CAU);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kLsrImmediate && d.rd == 2U && d.rs == 1U && d.immediate == 3U);
    d = decodeArmThumbInstruction(0x1008U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kAsrImmediate);
    d = decodeArmThumbInstruction(0x23A5U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kMovImmediate && d.rd == 3U && d.immediate == 0xA5U);
    d = decodeArmThumbInstruction(0x2A7FU);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kCmpImmediate);
    d = decodeArmThumbInstruction(0x3112U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kAddImmediate);
    d = decodeArmThumbInstruction(0x3C34U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kSubImmediate);
    d = decodeArmThumbInstruction(0x4008U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kAndRegister && d.rd == 0U && d.rs == 1U);
    d = decodeArmThumbInstruction(0x405AU);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kEorRegister && d.rd == 2U && d.rs == 3U);
    d = decodeArmThumbInstruction(0x4308U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kAddRegister);
    d = decodeArmThumbInstruction(0x4348U);
    assert(d.status == ArmThumbDecodeStatus::kDecoded && d.operation == ArmThumbOperation::kSubRegister);
    d = decodeArmThumbInstruction(0x4088U);
    assert(d.status == ArmThumbDecodeStatus::kUnsupported);
    assert(decodeArmThumbInstruction(0xE000U).status == ArmThumbDecodeStatus::kUnsupported);
    assert(decodeArmThumbInstruction(0x4800U).status == ArmThumbDecodeStatus::kUnsupported);
    return 0;
}
