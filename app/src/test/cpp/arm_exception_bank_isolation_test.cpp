#include "arm_exception_return.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    ArmExceptionBanks banks{};
    const unsigned modes[] = {0x11U, 0x12U, 0x13U, 0x17U, 0x1BU};
    for (unsigned i = 0; i < 5; ++i) {
        auto* bank = exceptionBank(banks, modes[i]);
        assert(bank);
        bank->sp = 0x1000U + i;
        bank->lr = 0x2000U + i;
        bank->spsr = 0x3000U + i;
    }
    for (unsigned i = 0; i < 5; ++i) {
        auto* bank = exceptionBank(banks, modes[i]);
        assert(bank && bank->sp == 0x1000U + i);
        assert(bank->lr == 0x2000U + i && bank->spsr == 0x3000U + i);
    }
    assert(!exceptionBank(banks, 0x10U));
    assert(!exceptionBank(banks, 0x1FU));
    assert(!exceptionBank(banks, 0U));
    // Full CPSR values retain valid mode bits alongside flags and T state.
    assert(exceptionBankIndex(0x31U) == 0); // FIQ + Thumb state
    assert(exceptionBankIndex(0x92U) == 1); // IRQ + IRQ mask
    // Invalid architectural mode fields remain rejected.
    assert(exceptionBankIndex(0x16U) == -1);
    assert(exceptionBankIndex(0x36U) == -1);
    assert(exceptionBankIndex(0x96U) == -1);
    assert(!exceptionBank(banks, 0x36U));
}
