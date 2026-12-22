#include "arm_exception_plan.h"
#include <cassert>
int main() {
    using namespace cyber3ds;
    std::uint32_t returnAddress = 0U;
    assert(checkedArmExceptionReturnAddress(0xFFFFFFF7U, 8U, returnAddress));
    assert(returnAddress == 0xFFFFFFFFU);
    assert(!checkedArmExceptionReturnAddress(0xFFFFFFF8U, 8U, returnAddress));
    assert(checkedArmExceptionReturnAddress(0xFFFFFFFBU, 4U, returnAddress));
    assert(returnAddress == 0xFFFFFFFFU);
    assert(!checkedArmExceptionReturnAddress(0xFFFFFFFCU, 4U, returnAddress));
    const auto p = planArmException(ArmExceptionKind::kSoftwareInterrupt, 0, 0xA0000030U, 0x102U);
    assert(p.vector == 8U && p.savedCpsr == 0xA0000030U && p.returnAddress == 0x102U);
    assert((p.newCpsr & 0xFFU) == 0x93U);
    assert((p.newCpsr & 0xF0000000U) == 0xA0000000U);
    const auto f = planArmException(ArmExceptionKind::kFiq, 0xFFFF0000U, 0x10U, 0x200U);
    assert(f.vector == 0xFFFF001CU && (f.newCpsr & 0xFFU) == 0xD1U);
    const auto u = planArmException(ArmExceptionKind::kUndefined, 0, 0x10U, 0);
    assert(u.vector == 4U && (u.newCpsr & 0x1FU) == 0x1BU);
    const auto irq = planArmException(ArmExceptionKind::kIrq, 0, 0x50U, 0x204U);
    assert(irq.vector == 0x18U && (irq.newCpsr & 0xFFU) == 0xD2U);
    const auto prefetch = planArmException(ArmExceptionKind::kPrefetchAbort, 0, 0x10U, 0x208U);
    assert(prefetch.vector == 0x0CU && (prefetch.newCpsr & 0xFFU) == 0x97U);
    const auto data = planArmException(ArmExceptionKind::kDataAbort, 0, 0x30U, 0x20CU);
    assert(data.vector == 0x10U && (data.newCpsr & 0xFFU) == 0x97U);
    assert(data.savedCpsr == 0x30U && data.returnAddress == 0x20CU);
}
