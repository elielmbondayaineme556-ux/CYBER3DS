#include "arm_condition.h"

namespace cyber3ds {

bool evaluateArmCondition(std::uint8_t condition,
                          const ArmConditionFlags& flags) noexcept {
    if (condition > 0x0FU) return false;
    switch (condition) {
        case 0x0U: return flags.zero;                                      // EQ
        case 0x1U: return !flags.zero;                                     // NE
        case 0x2U: return flags.carry;                                     // CS/HS
        case 0x3U: return !flags.carry;                                    // CC/LO
        case 0x4U: return flags.negative;                                  // MI
        case 0x5U: return !flags.negative;                                 // PL
        case 0x6U: return flags.overflow;                                  // VS
        case 0x7U: return !flags.overflow;                                 // VC
        case 0x8U: return flags.carry && !flags.zero;                      // HI
        case 0x9U: return !flags.carry || flags.zero;                      // LS
        case 0xAU: return flags.negative == flags.overflow;                // GE
        case 0xBU: return flags.negative != flags.overflow;                // LT
        case 0xCU: return !flags.zero && flags.negative == flags.overflow; // GT
        case 0xDU: return flags.zero || flags.negative != flags.overflow;  // LE
        case 0xEU: return true;                                            // AL
        default: return false;                                            // NV/reserved
    }
}

}  // namespace cyber3ds
