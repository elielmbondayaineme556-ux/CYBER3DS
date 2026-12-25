#include "arm_stack_init.h"

namespace cyber3ds {

ArmStackInitStatus initializeArmStack(
        ArmCpuState& state, const ArmMemoryBus& memory,
        std::uint32_t stackTop) noexcept {
    if ((stackTop & 0x07U) != 0U)
        return ArmStackInitStatus::kUnalignedStackTop;
    if (stackTop < 4U || !memory.canWrite32(stackTop - 4U))
        return ArmStackInitStatus::kInvalidStackRange;

    state.registers[13U] = stackTop;
    return ArmStackInitStatus::kReady;
}

}  // namespace cyber3ds
