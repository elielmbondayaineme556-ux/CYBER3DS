#include "arm_exception_plan.h"
#include <cassert>
#include <initializer_list>
using namespace cyber3ds;
int main() {
    struct Case { ArmExceptionKind kind; unsigned offset; unsigned mode; };
    const Case cases[] = {
        {ArmExceptionKind::kUndefined, 4U, 0x1BU},
        {ArmExceptionKind::kSoftwareInterrupt, 8U, 0x13U},
        {ArmExceptionKind::kPrefetchAbort, 12U, 0x17U},
        {ArmExceptionKind::kDataAbort, 16U, 0x17U},
        {ArmExceptionKind::kIrq, 24U, 0x12U},
        {ArmExceptionKind::kFiq, 28U, 0x11U}
    };
    for (const auto& c : cases) {
        for (unsigned flags : {0U, 0x20U, 0x40U, 0x60U}) {
            const unsigned cpsr = 0xA000001FU | flags;
            const auto p = planArmException(c.kind, 0xFFFF0000U, cpsr, 0x1234U);
            assert(p.vector == 0xFFFF0000U + c.offset);
            assert(p.savedCpsr == cpsr && p.returnAddress == 0x1234U);
            assert((p.newCpsr & 0x1FU) == c.mode);
            assert((p.newCpsr & 0x20U) == 0U);
            assert((p.newCpsr & 0x80U) != 0U);
            assert((p.newCpsr & 0xF0000000U) == 0xA0000000U);
            assert((p.newCpsr & 0x40U) == ((flags & 0x40U) | (c.kind == ArmExceptionKind::kFiq ? 0x40U : 0U)));
        }
    }
}
