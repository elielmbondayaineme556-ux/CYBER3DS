#include "arm_data_processing.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    ArmCpuState state{};
    std::uint32_t value = 0U;

    // BIC without S clears selected bits and preserves every CPSR flag.
    writeArmRegister(state, 1U, 0x000000FFU);
    writeArmStatusFlag(state, ArmStatusFlag::Negative, true);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    auto bic = decodeArmA32(0xE3C1000FU, CpuTarget::kArm11); // BIC R0,R1,#15
    auto result = executeArmDataProcessing(bic, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0xF0U);
    assert(readArmRegister(state, 0U, value) && value == 0xF0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // BICS updates N/Z and shifter C while preserving arithmetic overflow V.
    writeArmRegister(state, 1U, 0xFFFFFFFFU);
    writeArmStatusFlag(state, ArmStatusFlag::Negative, false);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, false);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    auto bics = decodeArmA32(0xE3D1000FU, CpuTarget::kArm11); // BICS R0,R1,#15
    result = executeArmDataProcessing(bics, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0xFFFFFFF0U);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // MVN without S complements Operand2 and preserves all CPSR flags.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, false);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, false);
    auto mvn = decodeArmA32(0xE3E02000U, CpuTarget::kArm11); // MVN R2,#0
    result = executeArmDataProcessing(mvn, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0xFFFFFFFFU);
    assert(readArmRegister(state, 2U, value) && value == 0xFFFFFFFFU);
    assert(!readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Overflow));

    // MVNS updates N/Z, preserves C for an unrotated immediate, and preserves V.
    writeArmStatusFlag(state, ArmStatusFlag::Negative, false);
    writeArmStatusFlag(state, ArmStatusFlag::Zero, true);
    writeArmStatusFlag(state, ArmStatusFlag::Carry, true);
    writeArmStatusFlag(state, ArmStatusFlag::Overflow, true);
    auto mvns = decodeArmA32(0xE3F02000U, CpuTarget::kArm11); // MVNS R2,#0
    result = executeArmDataProcessing(mvns, state);
    assert(result.status == ArmExecutionStatus::kExecuted);
    assert(result.value == 0xFFFFFFFFU);
    assert(readArmStatusFlag(state, ArmStatusFlag::Negative));
    assert(!readArmStatusFlag(state, ArmStatusFlag::Zero));
    assert(readArmStatusFlag(state, ArmStatusFlag::Carry));
    assert(readArmStatusFlag(state, ArmStatusFlag::Overflow));

    return 0;
}
