#pragma once

#include "arm_cpu_state.h"
#include "arm_memory_bus.h"

#include <cstdint>

namespace cyber3ds {

enum class ArmStackInitStatus : std::uint8_t {
    kReady = 0,
    kUnalignedStackTop = 1,
    kInvalidStackRange = 2,
    kNotProvided = 3
};

// Sets SP only when the caller-supplied stack top is 8-byte aligned and the
// final word below it is writable in the bounded guest memory map.
// The caller remains responsible for selecting a stack region allowed by
// the executable's startup ABI and platform memory map.
ArmStackInitStatus initializeArmStack(
        ArmCpuState& state, const ArmMemoryBus& memory,
        std::uint32_t stackTop) noexcept;

}  // namespace cyber3ds
