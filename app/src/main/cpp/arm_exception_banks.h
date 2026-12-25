#pragma once
#include <array>
#include <cstdint>

namespace cyber3ds {
// Exception-mode storage only; not yet connected to ArmCpuState.
// FIQ also banks R8-R12; this component stores only R13, R14 and SPSR.
struct ArmExceptionBank {
    std::uint32_t sp{0U};
    std::uint32_t lr{0U};
    std::uint32_t spsr{0U};
};
struct ArmExceptionBanks {
    std::array<ArmExceptionBank, 5> banks{};
};
inline int exceptionBankIndex(std::uint32_t mode) noexcept {
    // Reject malformed CPSR values instead of aliasing them to a valid mode.
    if (mode != (mode & 0x1FU)) return -1;
    switch (mode) {
        case 0x11U: return 0; // FIQ
        case 0x12U: return 1; // IRQ
        case 0x13U: return 2; // supervisor
        case 0x17U: return 3; // abort
        case 0x1BU: return 4; // undefined
        default: return -1; // user, system and invalid modes
    }
}
inline ArmExceptionBank* exceptionBank(ArmExceptionBanks& banks,
                                       std::uint32_t mode) noexcept {
    const int index = exceptionBankIndex(mode);
    return index < 0 ? nullptr : &banks.banks[static_cast<unsigned>(index)];
}
} // namespace cyber3ds
