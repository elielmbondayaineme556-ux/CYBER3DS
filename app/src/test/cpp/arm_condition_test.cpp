#include "arm_condition.h"

#include <iostream>

namespace {
bool check(bool condition, const char* label) {
    if (!condition) std::cerr << "ÉCHEC : " << label << '\n';
    else std::cout << "OK : " << label << '\n';
    return condition;
}
}

int main() {
    using namespace cyber3ds;
    bool ok = true;

    const ArmConditionFlags flags{true, false, true, true};
    ok &= check(evaluateArmCondition(0x0U, flags) == false, "EQ faux quand Z=0");
    ok &= check(evaluateArmCondition(0x1U, flags) == true, "NE vrai quand Z=0");
    ok &= check(evaluateArmCondition(0x2U, flags) == true, "CS vrai quand C=1");
    ok &= check(evaluateArmCondition(0x3U, flags) == false, "CC faux quand C=1");
    ok &= check(evaluateArmCondition(0x4U, flags) == true, "MI vrai quand N=1");
    ok &= check(evaluateArmCondition(0x5U, flags) == false, "PL faux quand N=1");
    ok &= check(evaluateArmCondition(0x6U, flags) == true, "VS vrai quand V=1");
    ok &= check(evaluateArmCondition(0x7U, flags) == false, "VC faux quand V=1");
    ok &= check(evaluateArmCondition(0x8U, flags) == true, "HI vrai quand C=1 et Z=0");
    ok &= check(evaluateArmCondition(0x9U, flags) == false, "LS faux quand C=1 et Z=0");
    ok &= check(evaluateArmCondition(0xAU, flags) == true, "GE vrai quand N=V");
    ok &= check(evaluateArmCondition(0xBU, flags) == false, "LT faux quand N=V");
    ok &= check(evaluateArmCondition(0xCU, flags) == true, "GT vrai quand Z=0 et N=V");
    ok &= check(evaluateArmCondition(0xDU, flags) == false, "LE faux quand Z=0 et N=V");
    ok &= check(evaluateArmCondition(0xEU, flags) == true, "AL toujours vrai");
    ok &= check(evaluateArmCondition(0xFU, flags) == false, "NV réservé rejeté");
    ok &= check(evaluateArmCondition(0x10U, flags) == false, "valeur de condition hors plage rejetée");

    const ArmConditionFlags equalFlags{false, true, false, false};
    ok &= check(evaluateArmCondition(0x0U, equalFlags), "EQ vrai quand Z=1");
    ok &= check(evaluateArmCondition(0x9U, equalFlags), "LS vrai quand Z=1");
    ok &= check(evaluateArmCondition(0xDU, equalFlags), "LE vrai quand Z=1");

    const ArmConditionFlags signedGreaterFlags{false, false, false, false};
    ok &= check(evaluateArmCondition(0xAU, signedGreaterFlags), "GE vrai quand N=V");
    ok &= check(evaluateArmCondition(0xCU, signedGreaterFlags), "GT vrai quand Z=0 et N=V");

    // Exhaust every NZCV combination and verify all complementary condition pairs.
    for (unsigned bits = 0; bits < 16U; ++bits) {
        const ArmConditionFlags f{
            (bits & 8U) != 0U, (bits & 4U) != 0U,
            (bits & 2U) != 0U, (bits & 1U) != 0U
        };
        const bool eq = evaluateArmCondition(0x0U, f);
        const bool ne = evaluateArmCondition(0x1U, f);
        const bool cs = evaluateArmCondition(0x2U, f);
        const bool cc = evaluateArmCondition(0x3U, f);
        const bool mi = evaluateArmCondition(0x4U, f);
        const bool pl = evaluateArmCondition(0x5U, f);
        const bool vs = evaluateArmCondition(0x6U, f);
        const bool vc = evaluateArmCondition(0x7U, f);
        const bool hi = evaluateArmCondition(0x8U, f);
        const bool ls = evaluateArmCondition(0x9U, f);
        const bool ge = evaluateArmCondition(0xAU, f);
        const bool lt = evaluateArmCondition(0xBU, f);
        const bool gt = evaluateArmCondition(0xCU, f);
        const bool le = evaluateArmCondition(0xDU, f);
        ok &= check(eq != ne, "EQ/NE are complementary for all NZCV states");
        ok &= check(cs != cc, "CS/CC are complementary for all NZCV states");
        ok &= check(mi != pl, "MI/PL are complementary for all NZCV states");
        ok &= check(vs != vc, "VS/VC are complementary for all NZCV states");
        ok &= check(hi == (f.carry && !f.zero), "HI matches C && !Z");
        ok &= check(ls == (!f.carry || f.zero), "LS matches !C || Z");
        ok &= check(ge == (f.negative == f.overflow), "GE matches N == V");
        ok &= check(lt == (f.negative != f.overflow), "LT matches N != V");
        ok &= check(gt == (!f.zero && ge), "GT matches !Z && GE");
        ok &= check(le == (f.zero || lt), "LE matches Z || LT");
        ok &= check(evaluateArmCondition(0xEU, f), "AL remains true for all NZCV states");
        ok &= check(!evaluateArmCondition(0xFU, f), "NV remains rejected for all NZCV states");
    }

    // All values outside the four-bit condition field must be rejected.
    for (unsigned condition = 16U; condition < 256U; ++condition) {
        for (unsigned bits = 0; bits < 16U; ++bits) {
            const ArmConditionFlags f{
                (bits & 8U) != 0U, (bits & 4U) != 0U,
                (bits & 2U) != 0U, (bits & 1U) != 0U
            };
            if (evaluateArmCondition(static_cast<std::uint8_t>(condition), f)) {
                std::cerr << "Condition hors plage acceptee : " << condition << '\\n';
                ok = false;
            }
        }
    }

    return ok ? 0 : 1;
}
