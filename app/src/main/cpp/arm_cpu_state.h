#pragma once

#include <array>
#include <cstdint>

namespace cyber3ds {

constexpr std::size_t kArmRegisterCount = 16U;
constexpr std::uint8_t kArmProgramCounter = 15U;
constexpr std::uint32_t kArmCpsrThumbStateMask = 1U << 5U;

// Architectural storage only: this type does not execute instructions.
struct ArmCpuState {
    std::array<std::uint32_t, kArmRegisterCount> registers{};
    std::uint32_t cpsr{0U};
};

enum class ArmStatusFlag : std::uint32_t {
    Negative = 1U << 31U,
    Zero = 1U << 30U,
    Carry = 1U << 29U,
    Overflow = 1U << 28U
};

enum class ArmInstructionSetState : std::uint8_t {
    kA32 = 0U,
    kThumb = 1U
};

bool readArmRegister(const ArmCpuState& state, std::uint8_t index,
                     std::uint32_t& value) noexcept;
bool writeArmRegister(ArmCpuState& state, std::uint8_t index,
                      std::uint32_t value) noexcept;
bool readArmStatusFlag(const ArmCpuState& state, ArmStatusFlag flag) noexcept;
void writeArmStatusFlag(ArmCpuState& state, ArmStatusFlag flag,
                        bool enabled) noexcept;

// Reads/writes CPSR.T only. This does not switch execution mode or execute Thumb code.
ArmInstructionSetState readArmInstructionSetState(
        const ArmCpuState& state) noexcept;
void writeArmInstructionSetState(ArmCpuState& state,
                                 ArmInstructionSetState instructionSet) noexcept;

}  // namespace cyber3ds
