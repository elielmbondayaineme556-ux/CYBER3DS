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
}
