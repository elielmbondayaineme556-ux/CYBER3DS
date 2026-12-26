#include "arm_thumb_fetch.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> ram{}, backing{};
    Arm946TcmRegion region{};
    assert(configureArm946TcmRegion(8U, backing.size(), Arm946TcmKind::kInstruction, region) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory itcm(backing.data(), backing.size(), region);
    ArmMemoryBus bus(ram.data(), ram.size());
    assert(bus.write16(0U, 0x1234U));
    const std::uint8_t bytes[] = {0x78U, 0x56U};
    assert(itcm.write(0U, bytes, 2U));
    ArmTcmBusReadView enabled(bus, &itcm, nullptr, true, false);
    ArmTcmBusReadView disabled(bus, &itcm, nullptr, false, false);
    ArmCpuState cpu{};
    assert(fetchArmThumbTcmInstruction(0U, cpu, enabled).status == ArmThumbFetchStatus::kWrongInstructionSetState);
    writeArmInstructionSetState(cpu, ArmInstructionSetState::kThumb);
    auto result = fetchArmThumbTcmInstruction(0U, cpu, enabled);
    assert(result.status == ArmThumbFetchStatus::kReady && result.instructionHalfword == 0x5678U);
    result = fetchArmThumbTcmInstruction(0U, cpu, disabled);
    assert(result.status == ArmThumbFetchStatus::kReady && result.instructionHalfword == 0x1234U);
    assert(fetchArmThumbTcmInstruction(1U, cpu, enabled).status == ArmThumbFetchStatus::kUnalignedAddress);
    assert(fetchArmThumbTcmInstruction(8192U, cpu, enabled).status == ArmThumbFetchStatus::kMemoryOutOfRange);
}
