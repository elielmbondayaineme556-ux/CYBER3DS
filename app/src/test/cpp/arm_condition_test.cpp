#include "arm_condition.h"

#include <iostream>

namespace {
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "ÉCHEC : " << label << '\\n';
    else std::cout << "OK : " << label << '\\n';
    return condition;
}
}

int main() {
    using namespace cyber3ds;
    bool ok = true;

    const ArmConditionFlags flags{true, false, true, false};
    ok &= check(evaluateArmCondition(0x0U, flags) == false, "EQ faux quand Z=0");
    ok &= check(evaluateArmCondition(0x1U, flags) == true, "NE vrai quand Z=0");
    ok &= check(evaluateArmCondition(0x2U, flags) == true, "CS vrai quand C=1");
    ok &= check(evaluateArmCondition(0x3U, flags) == false, "CC faux quand C=1");
    ok &= check(evaluateArmCondition(0x4U, flags) == true, "MI vrai quand N=1");
    ok &= check(evaluateArmCondition(0x5U, flags) == false, "PL faux quand N=1");
    ok &= check(evaluateArmCondition(0x6U, flags) == false, "VS faux quand V=0");
    ok &= check(evaluateArmCondition(0x7U, flags) == true, "VC vrai quand V=0");
    ok &= check(evaluateArmCondition(0x8U, flags) == true, "HI vrai quand C=1 et Z=0");
    ok &= check(evaluateArmCondition(0x9U, flags) == false, "LS faux quand C=1 et Z=0");
    ok &= check(evaluateArmCondition(0xAU, flags) == false, "GE faux quand N différent de V");
    ok &= check(evaluateArmCondition(0xBU, flags) == true, "LT vrai quand N différent de V");
    ok &= check(evaluateArmCondition(0xCU, flags) == true, "GT vrai quand Z=0 et N=V");
    ok &= check(evaluateArmCondition(0xDU, flags) == false, "LE faux quand Z=0 et N=V");
    ok &= check(evaluateArmCondition(0xEU, flags) == true, "AL toujours vrai");
    ok &= check(evaluateArmCondition(0xFU, flags) == false, "NV réservé rejeté");

    const ArmConditionFlags equalFlags{false, true, false, false};
    ok &= check(evaluateArmCondition(0x0U, equalFlags), "EQ vrai quand Z=1");
    ok &= check(evaluateArmCondition(0x9U, equalFlags), "LS vrai quand Z=1");
    ok &= check(evaluateArmCondition(0xDU, equalFlags), "LE vrai quand Z=1");

    const ArmConditionFlags signedGreaterFlags{false, false, false, false};
    ok &= check(evaluateArmCondition(0xAU, signedGreaterFlags), "GE vrai quand N=V");
    ok &= check(evaluateArmCondition(0xCU, signedGreaterFlags), "GT vrai quand Z=0 et N=V");

    return ok ? 0 : 1;
}
