#include "arm_data_processing.h"

#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
    using namespace cyber3ds;
    ArmCpuState state{};
    writeArmRegister(state, 1U, 7U);
    writeArmRegister(state, 2U, 5U);

    auto add = decodeArmA32(0xE0810002U, CpuTarget::kArm11);
    auto result = executeArmDataProcessing(add, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 12U);
    std::uint32_t value = 0U;
    assert(readArmRegister(state, 0U, value) && value == 12U);

    auto cmp = decodeArmA32(0xE350000CU, CpuTarget::kArm11);
    result = executeArmDataProcessing(cmp, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    auto conditionalMov = decodeArmA32(0x03A03009U, CpuTarget::kArm11);
    result = executeArmDataProcessing(conditionalMov, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(readArmRegister(state, 3U, value) && value == 9U);

    writeArmStatusFlag(state, ArmStatusFlag::Zero, false);
    const std::uint32_t before = state.registers[4U];
    auto skipped = decodeArmA32(0x03A04009U, CpuTarget::kArm11);
    result = executeArmDataProcessing(skipped, state);
    assert(result.status == ArmExecutionStatus::kConditionFailed);
    assert(state.registers[4U] == before);

    auto rotated = decodeArmA32(0xE3A05501U, CpuTarget::kArm11);
    result = executeArmDataProcessing(rotated, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0x00400000U);

    const std::uint32_t preserved = state.registers[5U];
    auto pcDestination = decodeArmA32(0xE3A0F001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(pcDestination, state);
    assert(result.status == ArmExecutionStatus::kUnsupportedInstruction);
    assert(state.registers[5U] == preserved);

    auto invalid = add;
    invalid.status = ArmDecodeStatus::kUnsupportedEncoding;
    result = executeArmDataProcessing(invalid, state);
    assert(result.status == ArmExecutionStatus::kInvalidInstruction);

    // TST updates N/Z and preserves C when the immediate shift is zero.
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    auto tst = decodeArmA32(0xE3100007U, CpuTarget::kArm11);
    result = executeArmDataProcessing(tst, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 4U);
    assert(readArmRegister(state, 0U, value) && value == 12U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    auto tstZero = decodeArmA32(0xE3100003U, CpuTarget::kArm11);
    result = executeArmDataProcessing(tstZero, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    auto teq = decodeArmA32(0xE330000CU, CpuTarget::kArm11);
    result = executeArmDataProcessing(teq, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0U);
    assert(readArmRegister(state, 0U, value) && value == 12U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Register-form test operations must not write their destination register.
    writeArmRegister(state, 0U, 12U);
    writeArmRegister(state, 1U, 7U);
    const std::uint32_t preservedR2 = state.registers[2U];
    auto tstRegister = decodeArmA32(0xE1100001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(tstRegister, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 4U);
    assert(state.registers[2U] == preservedR2);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));

    auto teqRegister = decodeArmA32(0xE1300001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(teqRegister, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 11U);
    assert(state.registers[2U] == preservedR2);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));

    auto bic = decodeArmA32(0xE3C01005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(bic, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 8U);
    assert(readArmRegister(state, 1U, value) && value == 8U);

    auto mvn = decodeArmA32(0xE3E02000U, CpuTarget::kArm11);
    result = executeArmDataProcessing(mvn, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0xFFFFFFFFU);
    assert(readArmRegister(state, 2U, value) && value == 0xFFFFFFFFU);

    // Full carry-aware A32 arithmetic subset: ADC/SBC/RSB/RSC and CMN.
    writeArmRegister(state, 1U, 7U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);

    auto adc = decodeArmA32(0xE2B13005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(adc, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 13U);
    assert(readArmRegister(state, 3U, value) && value == 13U);

    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    auto sbc = decodeArmA32(0xE2D14005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(sbc, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 2U);
    assert(readArmRegister(state, 4U, value) && value == 2U);

    auto rsb = decodeArmA32(0xE2615005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(rsb, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFEU);
    assert(readArmRegister(state, 5U, value) && value == 0xFFFFFFFEU);

    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    auto rsc = decodeArmA32(0xE2716005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(rsc, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFEU);
    assert(readArmRegister(state, 6U, value) && value == 0xFFFFFFFEU);

    const std::uint32_t preservedR0 = state.registers[0U];
    auto cmn = decodeArmA32(0xE3710005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(cmn, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 12U);
    assert(state.registers[0U] == preservedR0);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    auto adcWithoutCarry = decodeArmA32(0xE2B13005U, CpuTarget::kArm11);
    result = executeArmDataProcessing(adcWithoutCarry, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 12U);

    // ARM A32 barrel-shifter coverage: LSL, LSR #32, ASR #32 and RRX.
    writeArmRegister(state, 1U, 7U);
    writeArmRegister(state, 2U, 5U);
    auto addShifted = decodeArmA32(0xE0817082U, CpuTarget::kArm11);
    result = executeArmDataProcessing(addShifted, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 17U);

    writeArmRegister(state, 2U, 0x80000000U);
    auto lsr32 = decodeArmA32(0xE1B09022U, CpuTarget::kArm11);
    result = executeArmDataProcessing(lsr32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    auto asr32 = decodeArmA32(0xE1B0B042U, CpuTarget::kArm11);
    result = executeArmDataProcessing(asr32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    writeArmRegister(state, 2U, 5U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    auto rrx = decodeArmA32(0xE1B0A062U, CpuTarget::kArm11);
    result = executeArmDataProcessing(rrx, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000002U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Register-controlled shifts: low eight bits, zero and boundary counts.
    writeArmRegister(state, 2U, 0x80000001U);
    writeArmRegister(state, 3U, 1U);
    auto regLsl = decodeArmA32(0xE1B00312U, CpuTarget::kArm11);
    result = executeArmDataProcessing(regLsl, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 2U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmRegister(state, 3U, 32U);
    result = executeArmDataProcessing(regLsl, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmRegister(state, 3U, 33U);
    result = executeArmDataProcessing(regLsl, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    auto regLsr = decodeArmA32(0xE1B00332U, CpuTarget::kArm11);
    writeArmRegister(state, 3U, 32U);
    result = executeArmDataProcessing(regLsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    auto regAsr = decodeArmA32(0xE1B00352U, CpuTarget::kArm11);
    result = executeArmDataProcessing(regAsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmRegister(state, 3U, 33U);
    result = executeArmDataProcessing(regLsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    result = executeArmDataProcessing(regAsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    auto regRor = decodeArmA32(0xE1B00372U, CpuTarget::kArm11);
    result = executeArmDataProcessing(regRor, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xC0000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmRegister(state, 3U, 256U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    result = executeArmDataProcessing(regRor, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000001U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // The register shift amount is limited to its low eight bits.
    writeArmRegister(state, 3U, 255U);
    result = executeArmDataProcessing(regLsl, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    result = executeArmDataProcessing(regLsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    result = executeArmDataProcessing(regAsr, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    result = executeArmDataProcessing(regRor, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 3U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // Register ROR by 32 preserves the value and takes C from bit 31.
    writeArmRegister(state, 2U, 0x80000001U);
    writeArmRegister(state, 3U, 32U);
    auto regRor32 = decodeArmA32(0xE1B00372U, CpuTarget::kArm11);
    result = executeArmDataProcessing(regRor32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000001U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    // A zero register-controlled shift leaves the shifter carry unchanged.
    writeArmRegister(state, 3U, 0U);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    result = executeArmDataProcessing(regRor32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000001U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));

    // ROR by 33 is a one-bit rotate; ROR by 64 is a full rotation.
    writeArmRegister(state, 3U, 33U);
    result = executeArmDataProcessing(regRor32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xC0000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    writeArmRegister(state, 3U, 64U);
    result = executeArmDataProcessing(regRor32, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000001U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));

    auto invalidTst = decodeArmA32(0xE3000007U, CpuTarget::kArm11);
    assert(invalidTst.status == ArmDecodeStatus::kUnsupportedEncoding);

    // Signed overflow and unsigned borrow boundaries for flag-setting arithmetic.
    writeArmRegister(state, 1U, 0x7FFFFFFFU);
    auto addOverflow = decodeArmA32(0xE2910001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(addOverflow, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0x80000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    writeArmRegister(state, 1U, 0U);
    auto subBorrow = decodeArmA32(0xE2510001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(subBorrow, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // Instructions without S preserve every CPSR condition flag.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    auto movWithoutFlags = decodeArmA32(0xE3A07001U, CpuTarget::kArm11);
    result = executeArmDataProcessing(movWithoutFlags, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 1U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // MOVS updates N/Z while preserving V and the unchanged shifter carry.
    auto movsZero = decodeArmA32(0xE3B08000U, CpuTarget::kArm11);
    result = executeArmDataProcessing(movsZero, state);
    assert(result.status == ArmExecutionStatus::kExecuted && result.value == 0U);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // ANDS with a rotated immediate takes C from the shifter and preserves V.
    writeArmRegister(state, 1U, 0xFFFFFFFFU);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    auto andsRotated = decodeArmA32(0xE2118480U, CpuTarget::kArm11);
    result = executeArmDataProcessing(andsRotated, state);
    assert(result.status == ArmExecutionStatus::kExecuted &&
           result.value == 0x80000000U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // Compare register-controlled shifts with a one-bit-at-a-time reference.
    // Exercise every low-byte shift count, both carry inputs and sign boundaries.
    const std::uint32_t patterns[] = {0U, 1U, 0x80000000U, 0x80000001U,
                                      0x7FFFFFFFU, 0xFFFFFFFFU};
    for (const auto source : patterns) {
        for (unsigned type = 0; type < 4U; ++type) {
            const auto instruction = decodeArmA32(
                    0xE1B00312U | (type << 5U), CpuTarget::kArm11);
            for (unsigned count = 0; count < 256U; ++count) {
                for (unsigned carry = 0; carry < 2U; ++carry) {
                    std::uint32_t expected = source;
                    bool expectedCarry = carry != 0U;
                    for (unsigned step = 0; step < count; ++step) {
                        if (type == 0U) {
                            expectedCarry = (expected & 0x80000000U) != 0U;
                            expected <<= 1U;
                        } else {
                            const bool low = (expected & 1U) != 0U;
                            const bool high = (expected & 0x80000000U) != 0U;
                            expected >>= 1U;
                            if ((type == 2U && high) || (type == 3U && low))
                                expected |= 0x80000000U;
                            expectedCarry = low;
                        }
                    }
                    writeArmRegister(state, 2U, source);
                    writeArmRegister(state, 3U, count | 0x100U);
                    writeArmStatusFlag(state, ArmStatusFlag::Carry, carry != 0U);
                    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
                    const auto shifted = executeArmDataProcessing(instruction, state);
                    assert(shifted.status == ArmExecutionStatus::kExecuted);
                    assert(shifted.value == expected);
                    assert(readArmStatusFlag(state, ArmStatusFlag::Carry) == expectedCarry);
                    assert(readArmStatusFlag(state, ArmStatusFlag::Zero) == (expected == 0U));
                    assert(readArmStatusFlag(state, ArmStatusFlag::Negative) ==
                           ((expected & 0x80000000U) != 0U));
                    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
                }
            }
        }
    }

    // Immediate shifts: zero encodings differ for LSL, LSR, ASR and ROR.
    for (const auto source : patterns) {
        for (unsigned type = 0; type < 4U; ++type) {
            for (unsigned encoded = 0; encoded < 32U; ++encoded) {
                for (unsigned carry = 0; carry < 2U; ++carry) {
                    std::uint32_t expected = source;
                    bool expectedCarry = carry != 0U;
                    if (type == 3U && encoded == 0U) {
                        expected = (expected >> 1U) | (expectedCarry ? 0x80000000U : 0U);
                        expectedCarry = (source & 1U) != 0U;
                    } else {
                        const unsigned count = encoded == 0U && type != 0U ? 32U : encoded;
                        for (unsigned step = 0; step < count; ++step) {
                            if (type == 0U) {
                                expectedCarry = (expected & 0x80000000U) != 0U;
                                expected <<= 1U;
                            } else {
                                const bool low = (expected & 1U) != 0U;
                                const bool high = (expected & 0x80000000U) != 0U;
                                expected >>= 1U;
                                if ((type == 2U && high) || (type == 3U && low))
                                    expected |= 0x80000000U;
                                expectedCarry = low;
                            }
                        }
                    }
                    const auto instruction = decodeArmA32(
                            0xE1B00002U | (encoded << 7U) | (type << 5U), CpuTarget::kArm11);
                    writeArmRegister(state, 2U, source);
                    writeArmStatusFlag(state, ArmStatusFlag::Carry, carry != 0U);
                    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
                    const auto shifted = executeArmDataProcessing(instruction, state);
                    assert(shifted.status == ArmExecutionStatus::kExecuted);
                    assert(shifted.value == expected);
                    assert(readArmStatusFlag(state, ArmStatusFlag::Carry) == expectedCarry);
                    assert(readArmStatusFlag(state, ArmStatusFlag::Zero) == (expected == 0U));
                    assert(readArmStatusFlag(state, ArmStatusFlag::Negative) ==
                           ((expected & 0x80000000U) != 0U));
                    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));
                }
            }
        }
    }

    std::cout << "ARM bounded data-processing tests passed\n";
    return 0;
}
