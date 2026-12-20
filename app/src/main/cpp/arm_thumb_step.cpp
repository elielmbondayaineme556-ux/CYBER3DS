#include "arm_thumb_step.h"
#include "arm_thumb_memory.h"

namespace cyber3ds {

ArmThumbStepResult executeArmThumbFetchedStep(
        std::uint32_t instructionAddress, ArmCpuState& state,
        ArmMemoryBus& memory) noexcept {
    const ArmThumbFetchedInstruction fetched =
            fetchArmThumbInstruction(instructionAddress, state, memory);
    if (fetched.status != ArmThumbFetchStatus::kReady) {
        return {fetched.status, ArmThumbExecuteStatus::kInvalidState,
                instructionAddress, 0U};
    }

    ArmThumbExecuteStatus execution = ArmThumbExecuteStatus::kUnsupported;
    // Thumb-1 ADR / ADD Rd, SP, #imm8*4. The PC base is aligned
    // to a word after applying the Thumb pipeline offset.
    if ((fetched.instructionHalfword & 0xF000U) == 0xA000U) {
        const unsigned rd = (fetched.instructionHalfword >> 8U) & 7U;
        const std::uint32_t offset = (fetched.instructionHalfword & 0xFFU) * 4U;
        const bool useSp = (fetched.instructionHalfword & 0x0800U) != 0U;
        if (useSp || instructionAddress <= 0xFFFFFFFBU) {
            const std::uint32_t base = useSp ? state.registers[13]
                    : ((instructionAddress + 4U) & ~3U);
            const std::uint32_t value = base + offset;
            if (value >= base) {
                state.registers[rd] = value;
                execution = ArmThumbExecuteStatus::kExecuted;
            }
        }
    } else {
        execution = executeArmThumbInstruction(state, fetched.instructionHalfword);
    }
    if (execution == ArmThumbExecuteStatus::kUnsupported) {
        // Literal loads use the address of the fetched instruction, not a stale PC.
        if ((fetched.instructionHalfword & 0xF800U) == 0x4800U) {
            ArmCpuState next = state;
            next.registers[kArmProgramCounter] = instructionAddress;
            execution = executeArmThumbMemory(next, fetched.instructionHalfword, memory);
            if (execution == ArmThumbExecuteStatus::kExecuted) state = next;
        } else {
            execution = executeArmThumbMemory(state, fetched.instructionHalfword, memory);
        }
    }
    if (execution == ArmThumbExecuteStatus::kExecuted) {
        const bool popLoadsPc = (fetched.instructionHalfword & 0xFE00U) == 0xBC00U
                && (fetched.instructionHalfword & 0x0100U) != 0U;
        if (!popLoadsPc) state.registers[kArmProgramCounter] = instructionAddress + 2U;
    }

    return {ArmThumbFetchStatus::kReady, execution,
            instructionAddress, fetched.instructionHalfword};
}

}  // namespace cyber3ds
