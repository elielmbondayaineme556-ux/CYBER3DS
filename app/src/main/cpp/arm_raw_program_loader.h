#pragma once
#include "arm_cpu_state.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace cyber3ds {

// Loads a raw little-endian test program into caller-owned code storage.
// Not a 3DS executable parser. Map the storage separately after loading.
enum class ArmRawLoadStatus : std::uint8_t {
    kLoaded, kInvalidBuffer, kInvalidAddress, kInvalidSize
};

inline ArmRawLoadStatus loadArmRawProgram(
        const std::uint8_t* source, std::size_t length,
        std::uint8_t* destination, std::size_t capacity,
        std::uint32_t base, std::uint32_t entry,
        ArmInstructionSetState instructionSet, ArmCpuState& state) noexcept {
    if (!source || !destination) return ArmRawLoadStatus::kInvalidBuffer;
    if (length == 0U || length > capacity) return ArmRawLoadStatus::kInvalidSize;
    const bool thumb = instructionSet == ArmInstructionSetState::kThumb;
    if ((!thumb && instructionSet != ArmInstructionSetState::kA32) ||
        (base & 3U) != 0U || (entry & (thumb ? 1U : 3U)) != 0U ||
        capacity - 1U > std::numeric_limits<std::uint32_t>::max() - base ||
        entry < base || static_cast<std::uint64_t>(entry - base) +
            (thumb ? 2U : 4U) > length)
        return ArmRawLoadStatus::kInvalidAddress;
    std::memmove(destination, source, length);
    ArmCpuState initial{};
    initial.registers[kArmProgramCounter] = entry;
    writeArmInstructionSetState(initial, instructionSet);
    state = initial;
    return ArmRawLoadStatus::kLoaded;
}

} // namespace cyber3ds
