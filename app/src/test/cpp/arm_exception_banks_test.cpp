#include "arm_exception_banks.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmExceptionBanks banks{};
    auto* irq = exceptionBank(banks, 0x12U);
    auto* svc = exceptionBank(banks, 0x13U);
    assert(irq && svc && irq != svc);
    irq->sp = 0x100U; irq->lr = 0x200U; irq->spsr = 0x30U;
    assert(svc->sp == 0U && svc->lr == 0U && svc->spsr == 0U);
    assert(exceptionBank(banks, 0xD2U) == irq);
    assert(irq->sp == 0x100U && irq->lr == 0x200U && irq->spsr == 0x30U);
    assert(exceptionBank(banks, 0x11U) && exceptionBank(banks, 0x17U) && exceptionBank(banks, 0x1BU));
    assert(!exceptionBank(banks, 0x10U) && !exceptionBank(banks, 0x1FU) && !exceptionBank(banks, 0U));
}
