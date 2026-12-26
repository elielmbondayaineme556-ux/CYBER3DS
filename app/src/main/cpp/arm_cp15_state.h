#pragma once

#include "arm_cpu_profile.h"
#include <array>
#include <cstdint>

namespace cyber3ds {

// Minimal CP15 identity state. The ID value is supplied by the machine profile;
// it is never fabricated from the CPU family name.
struct ArmCp15State {
    CpuTarget target{CpuTarget::kUnknown};
    std::uint32_t idCode{0U};
    bool idCodeConfigured{false};
};

} // namespace cyber3ds
