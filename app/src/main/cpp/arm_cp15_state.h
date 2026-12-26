#pragma once

#include "arm_cpu_profile.h"
#include <cstdint>

namespace cyber3ds {

// Keep the ARM946E-S and ARM11 MPCore CP15 banks distinct. Values are
// injected by machine configuration because implementation revisions vary.
struct Arm946Cp15State {
    std::uint32_t idCode{0U};
    bool idCodeConfigured{false};
    std::uint32_t cacheType{0U};
    bool cacheTypeConfigured{false};
    std::uint32_t tcmSize{0U};
    bool tcmSizeConfigured{false};
    std::uint32_t controlRegister{0U};
    bool controlRegisterConfigured{false};
};

struct Arm11Cp15State {
    std::uint32_t mainIdCode{0U};
    bool mainIdCodeConfigured{false};
    std::uint32_t cacheType{0U};
    bool cacheTypeConfigured{false};
    std::uint32_t tlbType{0U};
    bool tlbTypeConfigured{false};
    std::uint32_t controlRegister{0U};
    bool controlRegisterConfigured{false};
};

struct ArmCp15State {
    CpuTarget target{CpuTarget::kUnknown};
    Arm946Cp15State arm946{};
    Arm11Cp15State arm11{};
};

} // namespace cyber3ds
