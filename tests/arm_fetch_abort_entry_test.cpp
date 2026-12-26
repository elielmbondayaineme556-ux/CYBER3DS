#include "../app/src/main/cpp/arm_fetch_abort_entry.h"
#include <cassert>
int main() {
    using namespace cyber3ds;
    ArmCpuState cpu{};
    ArmExceptionContext ctx{};
    cpu.cpsr = 0x30;
    cpu.registers[13] = 0x2000;
    cpu.registers[14] = 0x3000;
    assert(!enterArmFetchAbort(ArmThumbFetchStatus::kReady, 0, 0x102, cpu, ctx));
    assert(cpu.cpsr == 0x30 && cpu.registers[13] == 0x2000);
    assert(enterArmFetchAbort(ArmThumbFetchStatus::kExecuteDenied, 0, 0x102, cpu, ctx));
    assert(cpu.registers[15] == 12 && cpu.registers[14] == 0x102);
    assert((cpu.cpsr & 0x3F) == 0x17);
    assert(ctx.userSystem.sp == 0x2000 && ctx.userSystem.lr == 0x3000);

    // A32 faults must preserve the original CPSR and user bank.
    ArmCpuState a32{};
    ArmExceptionContext banks{};
    a32.cpsr = 0x10U;
    a32.registers[13] = 0x4000U;
    a32.registers[14] = 0x5000U;
    banks.banks.banks[exceptionBankIndex(0x17U)].sp = 0x6000U;
    assert(!enterArmFetchAbort(ArmInstructionFetchStatus::kReady, 0, 0x104, a32, banks));
    assert(!enterArmFetchAbort(ArmInstructionFetchStatus::kUnalignedAddress, 0, 0x104, a32, banks));
    assert(!enterArmFetchAbort(ArmInstructionFetchStatus::kExecuteDenied, 1, 0x104, a32, banks));
    assert(a32.cpsr == 0x10U && a32.registers[13] == 0x4000U);
    assert(enterArmFetchAbort(ArmInstructionFetchStatus::kMemoryOutOfRange, 0, 0x104, a32, banks));
    assert(a32.registers[15] == 12U && a32.registers[14] == 0x104U);
    assert(a32.registers[13] == 0x6000U && banks.userSystem.sp == 0x4000U);
    assert(banks.userSystem.lr == 0x5000U && (a32.cpsr & 0x3FU) == 0x17U);
}
