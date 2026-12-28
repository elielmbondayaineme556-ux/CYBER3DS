#include "ipc_bus_view.h"
#include <cassert>
#include <cstdint>
using namespace cyber3ds;
int main() {
    std::uint8_t ram[32]{};
    ArmMemoryBus memory(ram, sizeof(ram));
    DualCpuIpcFifo fifo;
    DualCpuIpcRegisters regs(fifo);
    IpcBusView a(memory, regs, CpuId::Arm9, 0x1000U);
    IpcBusView b(memory, regs, CpuId::Arm11, 0x1000U);
    std::uint32_t v = 0U;
    assert(a.write32(0U, 0x12345678U));
    assert(b.read32(0U, v) && v == 0x12345678U);
    assert(a.read32(0x1000U, v) && v == regs.kReceiveEmpty);
    assert(a.write32(0x1008U, 42U));
    assert(b.read32(0x1000U, v) && v == 0U);
    assert(!b.read32(0x1005U, v));
    assert(!b.write32(0x1004U, 99U));
    assert(b.read32(0x1004U, v) && v == 42U);
    assert(!b.read32(0x1004U, v) && v == 42U);
    assert(b.write32(0x1008U, 73U));
    assert(a.read32(0x1004U, v) && v == 73U);
    assert(!a.read32(0x1008U, v));
    assert(!a.write32(0x1001U, 1U));
    return 0;
}
