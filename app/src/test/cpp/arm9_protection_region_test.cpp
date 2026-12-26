#include "arm9_protection_region.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    constexpr Arm9ProtectionRegion r{0x1000U, 0x1000ULL, true};
    static_assert(validArm9Region(r));
    static_assert(arm9RegionContains(r, 0x1000U, 4U));
    static_assert(arm9RegionContains(r, 0x1FFCU, 4U));
    static_assert(!arm9RegionContains(r, 0x1FFDU, 4U));
    static_assert(!arm9RegionContains(r, 0x0FFFU, 1U));
    static_assert(!arm9RegionContains(r, 0x1000U, 0U));
    static_assert(!arm9RegionContains({0x1000U, 0x1000ULL, false}, 0x1000U, 1U));
    static_assert(!validArm9Region({0x1001U, 0x1000ULL, true}));
    static_assert(!validArm9Region({0U, 0U, true}));
    static_assert(!validArm9Region({0U, 0x3000ULL, true}));
    static_assert(!validArm9Region({0U, 0x800ULL, true}));
    constexpr Arm9ProtectionRegion full{0U, 0x100000000ULL, true};
    static_assert(arm9RegionContains(full, 0xFFFFFFFFU, 1U));
    static_assert(!arm9RegionContains(full, 0xFFFFFFFFU, 2U));
    constexpr Arm9ProtectionRegion top{0xFFFFF000U, 0x1000ULL, true};
    static_assert(arm9RegionContains(top, 0xFFFFFFFFU, 1U));
    constexpr Arm9Permissions readOnly{true, false, false};
    constexpr Arm9Permissions all{true, true, true};
    static_assert(arm9RegionAllows(r, readOnly, 0x1000U, 4U, Arm9Access::Read));
    static_assert(!arm9RegionAllows(r, readOnly, 0x1000U, 4U, Arm9Access::Write));
    static_assert(!arm9RegionAllows(r, readOnly, 0x1000U, 4U, Arm9Access::Execute));
    static_assert(arm9RegionAllows(r, all, 0x1000U, 4U, Arm9Access::Write));
    static_assert(arm9RegionAllows(r, all, 0x1000U, 4U, Arm9Access::Execute));
    static_assert(!arm9RegionAllows(r, all, 0x1FFDU, 4U, Arm9Access::Read));
    static_assert(!arm9RegionAllows({0x1000U, 0x1000ULL, false}, all, 0x1000U, 1U, Arm9Access::Read));
    static_assert(!arm9RegionAllows(r, {}, 0x1000U, 1U, Arm9Access::Read));
    assert(!validArm9Region({0xFFFFF000U, 0x2000ULL, true}));
}
