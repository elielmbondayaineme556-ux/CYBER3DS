#include "arm_interrupt_step.h"
#include "arm_exception_return.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 128> bytes{};
    ArmMemoryBus memory(bytes.data(), bytes.size());
    ArmCpuState cpu{};
    cpu.cpsr = 0x1FU;
    cpu.registers[15] = 48U;
    ArmExceptionContext context{};
    assert(memory.write32(48U, 0xE0810002U));
    cpu.registers[1] = 4U;
    cpu.registers[2] = 5U;
    auto a = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {true,false}, 0U, 52U);
    assert(a.status == ArmInterruptStepStatus::kInterruptTaken);
    assert(cpu.registers[15] == 24U && cpu.registers[14] == 52U);
    auto b = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(b.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[15] == 28U);
    assert(returnFromArmException(cpu, context, 48U));
    auto c = stepArmWithInterrupts(CpuTarget::kArm11, cpu, memory, context, {}, 0U, 0U);
    assert(c.status == ArmInterruptStepStatus::kInstructionExecuted);
    assert(cpu.registers[0] == 9U && cpu.registers[15] == 52U);
}
