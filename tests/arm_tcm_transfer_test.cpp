#include "arm_memory_transfer.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> ram{}, dtcm{};
    Arm946TcmRegion region{};
    assert(configureArm946TcmRegion(0x20000008U, 4096U, Arm946TcmKind::kData, region) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory data(dtcm.data(), dtcm.size(), region);
    ArmMemoryBus bus(ram.data(), ram.size());
    ArmTcmBusReadView reads(bus, nullptr, &data, false, true);
    ArmTcmBusWriteView writes(bus, &data, true);
    ArmCpuState cpu{};
    cpu.registers[0] = 0x12345678U;
    cpu.registers[1] = 0x20000000U;
    auto r = executeArmA32TcmMemoryTransfer(0xE5810000U, CpuTarget::kArm9, cpu, reads, writes);
    assert(r.status == ArmMemoryTransferStatus::kExecuted);
    r = executeArmA32TcmMemoryTransfer(0xE5912000U, CpuTarget::kArm9, cpu, reads, writes);
    assert(r.status == ArmMemoryTransferStatus::kExecuted && cpu.registers[2] == 0x12345678U);
    assert(bus.read32(0, cpu.registers[3]) && cpu.registers[3] == 0U);
    ArmTcmBusReadView offReads(bus, nullptr, &data, false, false);
    ArmTcmBusWriteView offWrites(bus, &data, false);
    r = executeArmA32TcmMemoryTransfer(0xE5810000U, CpuTarget::kArm9, cpu, offReads, offWrites);
    assert(r.status == ArmMemoryTransferStatus::kMemoryOutOfRange);

    // Literal LDR uses current instruction address + 8, not stored R15 alone.
    cpu.registers[15] = 0x100U;
    assert(bus.write32(0x158U, 0xAABBCCDDU));
    r = executeArmA32TcmMemoryTransfer(0xE59F0050U, CpuTarget::kArm9, cpu, offReads, offWrites);
    assert(r.status == ArmMemoryTransferStatus::kExecuted);
    assert(r.address == 0x158U && cpu.registers[0] == 0xAABBCCDDU && cpu.registers[15] == 0x100U);
    r = executeArmA32TcmMemoryTransfer(0xE51F0008U, CpuTarget::kArm9, cpu, offReads, offWrites);
    assert(r.status == ArmMemoryTransferStatus::kExecuted && r.address == 0x100U);
    r = executeArmA32TcmMemoryTransfer(0xE5BF0050U, CpuTarget::kArm9, cpu, offReads, offWrites);
    assert(r.status == ArmMemoryTransferStatus::kInvalidRegister);
    cpu.registers[15] = 0xFFFFFFFCU;
    r = executeArmA32TcmMemoryTransfer(0xE59F0050U, CpuTarget::kArm9, cpu, offReads, offWrites);
    assert(r.status == ArmMemoryTransferStatus::kAddressOverflow);
}
