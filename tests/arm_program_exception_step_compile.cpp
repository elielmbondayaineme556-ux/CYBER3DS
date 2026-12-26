#include "../app/src/main/cpp/arm_program_exception_step.h"

// Compile-time integration check; linking and runtime tests remain separate.
cyber3ds::ArmExceptionStepResult checkAdapter(
        cyber3ds::CpuTarget target, cyber3ds::ArmCpuState& cpu,
        cyber3ds::ArmMemoryBus& memory, cyber3ds::ArmExceptionContext& context) {
    return cyber3ds::executeArmA32ProgramStepWithAbort(target, cpu, memory, context, 0U, 0U);
}
