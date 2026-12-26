#pragma once

#include "arm_cpu_profile.h"
#include <cstdint>

namespace cyber3ds {

// Keep the ARM946E-S and ARM11 MPCore CP15 banks distinct. Values are
// injected by the machine configuration because implementation revisions vary.
struct Arm946Cp15State {
    std::uint32_t idCode{0U};
    bool idCodeConfigured{false};
};

struct Arm11Cp15State {
    std::uint32_t mainIdCode{0U};
    bool mainIdCodeConfigured{false};
    std::uint32_t tlbType{0U};
    bool tlbTypeConfigured{false};
};

struct ArmCp15State {
    CpuTarget target{CpuTarget::kUnknown};
    Arm946Cp15State arm946{};
    Arm11Cp15State arm11{};
};

} // namespace cyber3ds
