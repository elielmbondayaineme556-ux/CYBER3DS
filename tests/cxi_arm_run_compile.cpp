#include "cxi_arm_run.h"
#include <type_traits>
using namespace cyber3ds;
static_assert(std::is_same<decltype(CxiArmRunResult::entryStatus), CxiArmEntryStatus>::value, "entry status");
CxiArmRunResult exercise(const CxiLoadedProcessImage& image, CxiArmMemoryView& view, ArmCpuState& state) {
    return runCxiArmEntry(image, view, 0x100000U, ArmInstructionSetState::kA32, state, 1U);
}
