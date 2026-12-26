#include "../app/src/main/cpp/arm_mode_exception_step.h"

cyber3ds::ArmModeExceptionStepResult checkModeAdapter(
        cyber3ds::CpuTarget target, cyber3ds::ArmCpuState& cpu,
        cyber3ds::ArmMemoryBus& memory, cyber3ds::ArmExceptionContext& context) {
    return cyber3ds::executeArmModeStepWithAbort(target, cpu, memory, context, 0U, 0U);
}
