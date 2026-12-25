#pragma once

#include "cpu_module.h"

#include <cstdint>

namespace cyber3ds {

// Architectural identity of the two Nintendo 3DS application processors.
// This describes the CPU family only; it does not imply that its full ISA,
// MMU, cache, or coprocessor behavior has been implemented.
enum class ArmArchitecture : std::uint8_t {
    kArmv5TE = 0,
    kArmv6K = 1,
};

struct ArmCpuProfile {
    CpuTarget target;
    ArmArchitecture architecture;
    const char* name;
};

constexpr bool armCpuProfileForTarget(CpuTarget target,
                                      ArmCpuProfile* profile) noexcept {
    if (profile == nullptr) return false;
    switch (target) {
        case CpuTarget::kArm9:
            *profile = {CpuTarget::kArm9, ArmArchitecture::kArmv5TE,
                        "ARM946E-S / ARMv5TE"};
            return true;
        case CpuTarget::kArm11:
            *profile = {CpuTarget::kArm11, ArmArchitecture::kArmv6K,
                        "ARM11 MPCore / ARMv6K"};
            return true;
        case CpuTarget::kUnknown:
        default:
            return false;
    }
}

}  // namespace cyber3ds
