#pragma once

#include "dual_cpu_state.h"
#include "arm_stack_init.h"

namespace cyber3ds {

// Initialize one processor's stack without touching the other CPU state.
inline ArmStackInitStatus initializeDualCpuStack(
        CpuId id, DualCpuState& state, const ArmMemoryBus& memory,
        std::uint32_t stackTop) noexcept {
    return initializeArmStack(state.cpu(id), memory, stackTop);
}

}  // namespace cyber3ds
