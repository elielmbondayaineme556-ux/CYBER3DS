#include "arm_thumb_memory.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> ram{}, backing{};
    Arm946TcmRegion region{};
    assert(configureArm946TcmRegion(0x20000008U, backing.size(), Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory dtcm(backing.data(), backing.size(), region);
    ArmMemoryBus bus(ram.data(), ram.size());
    ArmTcmBusReadView reads(bus, nullptr, &dtcm, false, true);
    ArmTcmBusWriteView writes(bus, &dtcm, true);
    ArmCpuState cpu{};
    writeArmInstructionSetState(cpu, ArmInstructionSetState::kThumb);
    cpu.registers[1] = 0x20000000U;
    cpu.registers[0] = 0x12345678U;
    // STR r0, [r1, #0], then LDR r2, [r1, #0].
    assert(executeArmThumbTcmMemory(cpu, 0x6008U, reads, writes) == ArmThumbExecuteStatus::kExecuted);
    assert(executeArmThumbTcmMemory(cpu, 0x680AU, reads, writes) == ArmThumbExecuteStatus::kExecuted);
    assert(cpu.registers[2] == 0x12345678U);
    std::uint32_t value = 0;
    assert(bus.read32(0, value) && value == 0);
    assert(dtcm.read(0x20000000U, reinterpret_cast<std::uint8_t*>(&value), 4));
    assert(value == 0x12345678U);
}
