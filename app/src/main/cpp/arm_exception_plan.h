#pragma once
#include <cstdint>
#include "arm_cpu_state.h"

namespace cyber3ds {
// Planning only: caller must provide the target vector base and return address.
// No banked register storage or exception dispatch is implemented here.
enum class ArmExceptionKind : std::uint8_t { kUndefined, kSoftwareInterrupt, kIrq, kFiq, kPrefetchAbort, kDataAbort };
// Checked architectural return-address arithmetic; never wrap PC offsets.
inline bool checkedArmExceptionReturnAddress(std::uint32_t pc,
        std::uint32_t offset, std::uint32_t& result) noexcept {
    if (pc > (~std::uint32_t{0} - offset)) return false;
    result = pc + offset;
    return true;
}

struct ArmExceptionPlan {
    std::uint32_t vector;
    std::uint32_t savedCpsr;
    std::uint32_t newCpsr;
    std::uint32_t returnAddress;
    bool valid{true};
};
inline ArmExceptionPlan planArmException(ArmExceptionKind kind,
        std::uint32_t vectorBase, std::uint32_t cpsr, std::uint32_t returnAddress) noexcept {
    std::uint32_t offset = 0U, mode = 0U;
    switch (kind) {
        case ArmExceptionKind::kUndefined: offset = 4U; mode = 0x1BU; break;
        case ArmExceptionKind::kSoftwareInterrupt: offset = 8U; mode = 0x13U; break;
        case ArmExceptionKind::kPrefetchAbort: offset = 12U; mode = 0x17U; break;
        case ArmExceptionKind::kDataAbort: offset = 16U; mode = 0x17U; break;
        case ArmExceptionKind::kIrq: offset = 24U; mode = 0x12U; break;
        case ArmExceptionKind::kFiq: offset = 28U; mode = 0x11U; break;
        default:
            return {vectorBase, cpsr, cpsr, returnAddress, false};
    }
    // Reject vector arithmetic overflow instead of wrapping into low memory.
    if (vectorBase > (~std::uint32_t{0} - offset))
        return {vectorBase, cpsr, cpsr, returnAddress, false};
    // ARM exception entry: ARM state, IRQ masked; FIQ also masked for FIQ.
    const std::uint32_t next = (cpsr & ~0x3FU) | mode | 0x80U |
            (kind == ArmExceptionKind::kFiq ? 0x40U : 0U);
    return {vectorBase + offset, cpsr, next, returnAddress};
}
} // namespace cyber3ds
