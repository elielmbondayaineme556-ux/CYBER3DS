#pragma once

#include "arm_cp15_decoder.h"
#include "arm_cp15_state.h"
#include "arm_cpu_state.h"

namespace cyber3ds {

enum class ArmCp15ExecutionStatus : std::uint8_t {
    kExecuted = 0,
    kConditionFailed = 1,
    kPrivilegeViolation = 2,
    kUnsupportedRegister = 3,
    kUnsupportedDirection = 4,
    kUnconfiguredIdentity = 5,
    kInvalidTransfer = 6,
};

struct ArmCp15ExecutionResult {
    ArmCp15ExecutionStatus status;
    std::uint32_t value;
};

void configureArmCp15Identity(ArmCp15State& cp15, CpuTarget target,
                              std::uint32_t idCode) noexcept;
void configureArm946Cp15CacheType(ArmCp15State& cp15,
                                  std::uint32_t cacheType) noexcept;
void configureArm946Cp15TcmSize(ArmCp15State& cp15,
                                std::uint32_t tcmSize) noexcept;
void configureArm11Cp15CacheType(ArmCp15State& cp15,
                                 std::uint32_t cacheType) noexcept;
void configureArm11Cp15TlbType(ArmCp15State& cp15,
                               std::uint32_t tlbType) noexcept;
void configureArm946Cp15Control(ArmCp15State& cp15,
                                std::uint32_t value) noexcept;
void configureArm11Cp15Control(ArmCp15State& cp15,
                               std::uint32_t value) noexcept;

// Supports only documented, configured read-only CP15 metadata registers. All other
// operations remain unsupported until their exact target semantics are modeled.
ArmCp15ExecutionResult executeArmCp15Transfer(
        const DecodedArmCp15Transfer& transfer, CpuTarget target,
        ArmCpuState& cpu, const ArmCp15State& cp15) noexcept;

} // namespace cyber3ds
