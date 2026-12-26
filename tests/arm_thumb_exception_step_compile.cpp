#include "../app/src/main/cpp/arm_thumb_exception_step.h"

cyber3ds::ArmThumbExceptionStepResult checkThumbAdapter(
        cyber3ds::CpuTarget target, cyber3ds::ArmCpuState& cpu,
        cyber3ds::ArmMemoryBus& memory, cyber3ds::ArmExceptionContext& context) {
    return cyber3ds::executeArmThumbProgramStepWithAbort(target, cpu, memory, context, 0U, 0U);
}
