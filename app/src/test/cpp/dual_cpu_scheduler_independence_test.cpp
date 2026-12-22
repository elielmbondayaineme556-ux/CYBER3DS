#include "dual_cpu_scheduler.h"
#include <cassert>
using namespace cyber3ds;
int main() {
    DualCpuScheduler a(3), b(9);
    auto first = a.next();
    assert(first.cpu == CpuId::Arm9 && first.ticks == 3);
    auto other = b.next();
    assert(other.cpu == CpuId::Arm9 && other.ticks == 9);
    a.reset();
    assert(a.next().cpu == CpuId::Arm9);
    other = b.next();
    assert(other.cpu == CpuId::Arm11 && other.ticks == 9);
    assert(a.next().cpu == CpuId::Arm11);
    DualCpuScheduler minimum(0);
    assert(minimum.next().ticks == 1);
    assert(minimum.next().cpu == CpuId::Arm11);
}
