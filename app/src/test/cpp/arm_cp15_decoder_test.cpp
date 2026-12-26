#include "arm_cp15_decoder.h"
#include <cassert>
#include <cstdint>
#include <initializer_list>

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
    // Verify every transfer field is extracted independently for both targets.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (unsigned op1 = 0; op1 < 8; ++op1) {
            for (unsigned op2 = 0; op2 < 8; ++op2) {
                for (unsigned read = 0; read < 2; ++read) {
                    const std::uint32_t word = 0xAE000F00U | (op1 << 21U) |
                        (read << 20U) | (5U << 16U) | (7U << 12U) |
                        (op2 << 5U) | 0x10U | 9U;
                    const auto decoded = decodeArmCp15Transfer(word, target);
                    assert(decoded.status == ArmCp15DecodeStatus::kDecoded);
                    assert(decoded.condition == 10U && decoded.opcode1 == op1);
                    assert(decoded.opcode2 == op2 && decoded.crn == 5U);
                    assert(decoded.rd == 7U && decoded.crm == 9U);
                    assert(decoded.direction == (read ? ArmCp15TransferDirection::kReadFromCoprocessor :
                        ArmCp15TransferDirection::kWriteToCoprocessor));
                }
            }
        }
    }
    // Check the complete register selector space independently of opcode fields.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (unsigned crn = 0; crn < 16; ++crn) {
            for (unsigned rd = 0; rd < 16; ++rd) {
                for (unsigned crm = 0; crm < 16; ++crm) {
                    const std::uint32_t word = 0xEE100F10U |
                        (crn << 16U) | (rd << 12U) | crm;
                    const auto decoded = decodeArmCp15Transfer(word, target);
                    assert(decoded.status == ArmCp15DecodeStatus::kDecoded);
                    assert(decoded.crn == crn && decoded.rd == rd && decoded.crm == crm);
                    assert(decoded.opcode1 == 0U && decoded.opcode2 == 0U);
                }
            }
        }
    }
    // Fixed encoding bits and coprocessor number must not be accepted when altered.
    constexpr std::uint32_t valid = 0xEE112F10U;
    for (unsigned bit = 0; bit < 4; ++bit) {
        const auto other = valid ^ (1U << (8U + bit));
        assert(decodeArmCp15Transfer(other, CpuTarget::kArm11).status ==
               ArmCp15DecodeStatus::kNotCp15Transfer);
    }
    for (unsigned bit = 0; bit < 4; ++bit) {
        const auto other = valid ^ (1U << (24U + bit));
        assert(decodeArmCp15Transfer(other, CpuTarget::kArm9).status ==
               ArmCp15DecodeStatus::kNotCp15Transfer);
    }
    assert(decodeArmCp15Transfer(valid ^ 0x10U, CpuTarget::kArm9).status ==
           ArmCp15DecodeStatus::kNotCp15Transfer);
    // Every condition field is decoded except the unconditional encoding space.
    for (const auto target : {CpuTarget::kArm9, CpuTarget::kArm11}) {
        for (unsigned cond = 0; cond < 16; ++cond) {
            const auto word = (cond << 28U) | 0x0E107F10U;
            const auto decoded = decodeArmCp15Transfer(word, target);
            if (cond == 15U) {
                assert(decoded.status == ArmCp15DecodeStatus::kInvalidCondition);
            } else {
                assert(decoded.status == ArmCp15DecodeStatus::kDecoded);
                assert(decoded.condition == cond);
            }
        }
    }
    // A non-CP15 instruction must not be misclassified for an unknown target.
    for (unsigned cp = 0; cp < 15; ++cp) {
        const auto word = 0xEE107010U | (cp << 8U);
        assert(decodeArmCp15Transfer(word, CpuTarget::kUnknown).status ==
               ArmCp15DecodeStatus::kNotCp15Transfer);
    }
    return 0;
}
