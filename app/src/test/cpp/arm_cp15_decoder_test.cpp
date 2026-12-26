#include "arm_cp15_decoder.h"
#include <cassert>
#include <cstdint>

int main() {
    using namespace cyber3ds;
    // MCR p15, 0, r0, c1, c0, 0
    const auto mcr = decodeArmCp15Transfer(0xEE010F10U, CpuTarget::kArm9);
    assert(mcr.status == ArmCp15DecodeStatus::kDecoded);
    assert(mcr.direction == ArmCp15TransferDirection::kWriteToCoprocessor);
    assert(mcr.condition == 0xEU && mcr.opcode1 == 0U);
    assert(mcr.crn == 1U && mcr.rd == 0U && mcr.opcode2 == 0U && mcr.crm == 0U);

    // MRC p15, 0, r2, c1, c0, 0
    const auto mrc = decodeArmCp15Transfer(0xEE112F10U, CpuTarget::kArm11);
    assert(mrc.status == ArmCp15DecodeStatus::kDecoded);
    assert(mrc.direction == ArmCp15TransferDirection::kReadFromCoprocessor);
    assert(mrc.crn == 1U && mrc.rd == 2U);

    // A genuine CP15 transfer with an unknown CPU target is unsupported.
    assert(decodeArmCp15Transfer(0xEE010F10U, CpuTarget::kUnknown).status ==
           ArmCp15DecodeStatus::kUnsupportedTarget);
    // An ordinary data-processing instruction is not a CP15 transfer,
    // even when the CPU target is unknown.
    assert(decodeArmCp15Transfer(0xE3A00001U, CpuTarget::kUnknown).status ==
           ArmCp15DecodeStatus::kNotCp15Transfer);
    assert(decodeArmCp15Transfer(0xFE010F10U, CpuTarget::kArm11).status ==
           ArmCp15DecodeStatus::kInvalidCondition);
    assert(decodeArmCp15Transfer(0xEE010E10U, CpuTarget::kArm11).status ==
           ArmCp15DecodeStatus::kNotCp15Transfer);
    assert(decodeArmCp15Transfer(0xE3A00001U, CpuTarget::kArm11).status ==
           ArmCp15DecodeStatus::kNotCp15Transfer);
    return 0;
}
