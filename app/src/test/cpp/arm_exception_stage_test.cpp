#include "arm_exception_stage.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmExceptionBanks banks{};
    const auto plan = planArmException(ArmExceptionKind::kIrq, 0U, 0x30U, 0x1234U);
    assert(stageExceptionBank(banks, plan));
    const auto* irq = exceptionBank(banks, 0x12U);
    assert(irq && irq->lr == 0x1234U && irq->spsr == 0x30U && irq->sp == 0U);
    const auto* svc = exceptionBank(banks, 0x13U);
    assert(svc && svc->lr == 0U && svc->spsr == 0U);
    const ArmExceptionPlan invalid{0U, 0U, 0x10U, 0U};
    assert(!stageExceptionBank(banks, invalid));
    assert(irq->lr == 0x1234U && irq->spsr == 0x30U);
}
