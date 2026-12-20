#include "arm_exception_plan.h"
#include <cassert>
int main() {
    using namespace cyber3ds;
    const auto p = planArmException(ArmExceptionKind::kSoftwareInterrupt, 0, 0xA0000030U, 0x102U);
    assert(p.vector == 8U && p.savedCpsr == 0xA0000030U && p.returnAddress == 0x102U);
    assert((p.newCpsr & 0xFFU) == 0x93U);
    assert((p.newCpsr & 0xF0000000U) == 0xA0000000U);
    const auto f = planArmException(ArmExceptionKind::kFiq, 0xFFFF0000U, 0x10U, 0x200U);
    assert(f.vector == 0xFFFF001CU && (f.newCpsr & 0xFFU) == 0xD1U);
    const auto u = planArmException(ArmExceptionKind::kUndefined, 0, 0x10U, 0);
    assert(u.vector == 4U && (u.newCpsr & 0x1FU) == 0x1BU);
}
