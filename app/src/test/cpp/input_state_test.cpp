#include "input_state.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    InputState input;
    assert(input.buttonMask() == 0U);
    input.setButtons((1U << 0U) | (1U << 7U));
    assert(input.buttonMask() == ((1U << 0U) | (1U << 7U)));
    input.setButtons(0xFFFFFFFFU);
    assert(input.buttonMask() == kSupportedButtonMask);
    input.setButtons(0U);
    assert(input.buttonMask() == 0U);
}
