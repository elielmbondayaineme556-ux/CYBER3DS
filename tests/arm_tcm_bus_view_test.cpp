#include "arm_tcm_bus_view.h"
#include <array>
#include <cassert>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> ram{}, itcm{}, dtcm{};
    Arm946TcmRegion ir{}, dr{};
    assert(configureArm946TcmRegion(8U, 4096U, Arm946TcmKind::kInstruction, ir) == Arm946TcmRegionStatus::kConfigured);
    assert(configureArm946TcmRegion(0x20000008U, 4096U, Arm946TcmKind::kData, dr) == Arm946TcmRegionStatus::kConfigured);
    Arm946TcmMemory i(itcm.data(), itcm.size(), ir), d(dtcm.data(), dtcm.size(), dr);
    ArmMemoryBus bus(ram.data(), ram.size());
    assert(bus.write32(0, 0x12345678U));
    const std::uint8_t bytes[] = {1, 2, 3, 4};
    assert(i.write(0, bytes, 4));
    assert(d.write(0x20000000U, bytes, 4));
    ArmTcmBusReadView view(bus, &i, &d, true, true);
    std::uint32_t value = 0;
    assert(view.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x04030201U);
    assert(view.read32(ArmTcmAccessKind::kData, 0, value) && value == 0x12345678U);
    assert(view.read32(ArmTcmAccessKind::kData, 0x20000000U, value) && value == 0x04030201U);
    value = 0xDEADBEEFU;
    assert(!view.read32(static_cast<ArmTcmAccessKind>(99), 0, value));
    assert(value == 0xDEADBEEFU);
    // Instruction fetch uses ITCM, not the data bus, and rejects misalignment.
    std::uint16_t thumb = 0;
    assert(view.fetchA32(0U, value) && value == 0x04030201U);
    assert(view.fetchThumb(0U, thumb) && thumb == 0x0201U);
    value = 0xDEADBEEFU;
    thumb = 0x5555U;
    assert(!view.fetchA32(2U, value) && value == 0xDEADBEEFU);
    assert(!view.fetchThumb(1U, thumb) && thumb == 0x5555U);
    assert(!view.fetchA32(8192U, value) && value == 0xDEADBEEFU);
    assert(!view.fetchThumb(8192U, thumb) && thumb == 0x5555U);
    // Independent enable flags must not expose the other TCM.
    ArmTcmBusReadView instructionOnly(bus, &i, &d, true, false);
    ArmTcmBusReadView dataOnly(bus, &i, &d, false, true);
    assert(instructionOnly.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x04030201U);
    assert(!instructionOnly.read32(ArmTcmAccessKind::kData, 0x20000000U, value));
    assert(dataOnly.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x12345678U);
    assert(dataOnly.read32(ArmTcmAccessKind::kData, 0x20000000U, value) && value == 0x04030201U);
    // Physical TCM mirrors inside its 8192-byte visible region.
    assert(i.write(4092U, bytes, 4));
    assert(view.read32(ArmTcmAccessKind::kInstruction, 4092U, value) && value == 0x04030201U);
    value = 0xDEADBEEFU;
    assert(view.read32(ArmTcmAccessKind::kInstruction, 4094U, value) && value == 0x02010403U);
    // A word crossing the visible region falls back to the bus.
    value = 0xDEADBEEFU;
    assert(!view.read32(ArmTcmAccessKind::kInstruction, 8190U, value));
    value = 0xDEADBEEFU;
    assert(!view.read32(ArmTcmAccessKind::kData, 0xFFFFFFFEU, value));
    assert(value == 0xDEADBEEFU);
    ArmTcmBusReadView disabled(bus, &i, &d, false, false);
    assert(disabled.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x12345678U);
    assert(!disabled.read32(ArmTcmAccessKind::kData, 0x20000000U, value));
    // Narrow accesses must use the same independent routing as word accesses.
    ArmTcmBusWriteView narrowWrites(bus, &d, true);
    assert(narrowWrites.write8(0x20000000U, 0xABU));
    assert(narrowWrites.write16(0x20000002U, 0xCDEFU));
    std::uint8_t byte = 0;
    std::uint16_t half = 0;
    assert(view.read8(ArmTcmAccessKind::kData, 0x20000000U, byte) && byte == 0xABU);
    assert(view.read16(ArmTcmAccessKind::kData, 0x20000002U, half) && half == 0xCDEFU);
    assert(view.read16(ArmTcmAccessKind::kInstruction, 0U, half) && half == 0x0201U);
    assert(narrowWrites.write16(0U, 0x7788U));
    assert(view.read16(ArmTcmAccessKind::kData, 0U, half) && half == 0x7788U);
    assert(view.read16(ArmTcmAccessKind::kInstruction, 0U, half) && half == 0x0201U);
    byte = 0x55U;
    assert(!view.read8(static_cast<ArmTcmAccessKind>(99), 0U, byte) && byte == 0x55U);
    half = 0x5555U;
    assert(!view.read16(ArmTcmAccessKind::kData, 0xFFFFFFFEU, half) && half == 0x5555U);
    assert(!narrowWrites.write16(0xFFFFFFFFU, 1U));
    // Writes must target data TCM only when enabled; otherwise use the bus.
    ArmTcmBusWriteView writes(bus, &d, true);
    assert(writes.write32(0x20000000U, 0xAABBCCDDU));
    assert(view.read32(ArmTcmAccessKind::kData, 0x20000000U, value) && value == 0xAABBCCDDU);
    assert(writes.write32(0, 0x11223344U));
    assert(view.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x04030201U);
    assert(view.read32(ArmTcmAccessKind::kData, 0, value) && value == 0x11223344U);
    ArmTcmBusWriteView noData(bus, &d, false);
    assert(!noData.write32(0x20000000U, 1));
    assert(noData.write32(0, 0x55667788U));
    ArmTcmBusWriteView wrongKind(bus, &i, true);
    assert(wrongKind.write32(0, 0x99AABBCCU));
    assert(view.read32(ArmTcmAccessKind::kInstruction, 0, value) && value == 0x04030201U);
    assert(!writes.write32(0xFFFFFFFEU, 1));
    // Missing TCM views must fall back to the ordinary bus even when enabled.
    ArmTcmBusReadView missing(bus, nullptr, nullptr, true, true);
    ArmTcmBusWriteView missingWrites(bus, nullptr, true);
    assert(missingWrites.write32(4U, 0xCAFEBABEU));
    assert(missing.read32(ArmTcmAccessKind::kInstruction, 4U, value) && value == 0xCAFEBABEU);
    assert(missing.read32(ArmTcmAccessKind::kData, 4U, value) && value == 0xCAFEBABEU);
    // Failed writes must not modify the last accessible TCM byte.
    std::uint8_t last = 0;
    assert(d.read(0x20001FFFU, &last, 1U));
    const auto saved = last;
    assert(!writes.write16(0x20001FFFU, 0x1234U));
    assert(d.read(0x20001FFFU, &last, 1U) && last == saved);
    // A data write through the mirrored half must be visible in the physical half.
    assert(writes.write32(0x20001000U, 0x10203040U));
    assert(view.read32(ArmTcmAccessKind::kData, 0x20000000U, value) && value == 0x10203040U);
    assert(view.read32(ArmTcmAccessKind::kData, 0x20001000U, value) && value == 0x10203040U);
    // Disabling data TCM must not change its backing storage.
    assert(!noData.write32(0x20001000U, 0xFFFFFFFFU));
    assert(view.read32(ArmTcmAccessKind::kData, 0x20000000U, value) && value == 0x10203040U);
    // A transfer spanning a physical mirror boundary wraps byte by byte.
    assert(writes.write32(0x20000FFEU, 0x44332211U));
    assert(view.read32(ArmTcmAccessKind::kData, 0x20000FFEU, value) && value == 0x44332211U);
    assert(view.read16(ArmTcmAccessKind::kData, 0x20000000U, half) && half == 0x4433U);
    assert(view.read16(ArmTcmAccessKind::kData, 0x20001FFEU, half));
    assert(!view.read16(ArmTcmAccessKind::kData, 0x20001FFFU, half));
}
