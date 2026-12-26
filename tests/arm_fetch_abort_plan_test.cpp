#include "../app/src/main/cpp/arm_fetch_abort_plan.h"
#include <cassert>

int main() {
    using namespace cyber3ds;
    ArmExceptionPlan p{};
    assert(planArmFetchAbort(ArmInstructionFetchStatus::kExecuteDenied, 0, 0x10, 0x104, p));
    assert(p.vector == 12 && p.savedCpsr == 0x10 && p.returnAddress == 0x104);
    assert((p.newCpsr & 0x1F) == 0x17);
    assert(!planArmFetchAbort(ArmInstructionFetchStatus::kReady, 0, 0x10, 0, p));
    assert(!planArmFetchAbort(ArmInstructionFetchStatus::kUnalignedAddress, 0, 0x10, 0, p));
    assert(!planArmFetchAbort(ArmThumbFetchStatus::kWrongInstructionSetState, 0, 0x30, 0, p));
    assert(planArmFetchAbort(ArmThumbFetchStatus::kMemoryOutOfRange, 0, 0x30, 0x102, p));
    assert(p.vector == 12 && p.savedCpsr == 0x30 && p.returnAddress == 0x102);
    assert(!planArmFetchAbort(ArmThumbFetchStatus::kExecuteDenied, 1, 0x30, 0, p));
    assert(!planArmFetchAbort(ArmThumbFetchStatus::kExecuteDenied, 0xFFFFFFFCU, 0x30, 0, p));
}
