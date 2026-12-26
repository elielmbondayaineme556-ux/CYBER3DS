#pragma once

#include "arm_cp15_state.h"

#include <array>
#include <cstdint>

namespace cyber3ds {

constexpr std::size_t kArmRegisterCount = 16U;
constexpr std::uint8_t kArmStackPointer = 13U;
constexpr std::uint8_t kArmProgramCounter = 15U;
constexpr std::uint32_t kArmCpsrModeMask = 0x1FU;
constexpr std::uint32_t kArmCpsrThumbStateMask = 1U << 5U;

// Architectural processor modes shared by the supported ARM9/ARM11 profiles.
enum class ArmProcessorMode : std::uint8_t {
    kUser = 0x10U,
    kFiq = 0x11U,
    kIrq = 0x12U,
    kSupervisor = 0x13U,
    kAbort = 0x17U,
    kUndefined = 0x1BU,
    kSystem = 0x1FU
};

// Architectural storage only: this type does not execute instructions.
struct ArmCpuState {
    std::array<std::uint32_t, kArmRegisterCount> registers{};
    std::uint32_t cpsr{0U};
    ArmCp15State cp15{};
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

bool isValidArmProcessorMode(std::uint32_t mode) noexcept;
bool readArmProcessorMode(const ArmCpuState& state,
                          ArmProcessorMode& mode) noexcept;
bool writeArmProcessorMode(ArmCpuState& state,
                           ArmProcessorMode mode) noexcept;
bool isArmProcessorPrivileged(const ArmCpuState& state) noexcept;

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
