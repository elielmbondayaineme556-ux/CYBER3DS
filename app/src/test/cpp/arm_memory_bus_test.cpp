#include "arm_memory_bus.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>

int main() {
    using namespace cyber3ds;
    std::array<std::uint8_t, 8U> bytes{};
    ArmMemoryBus bus(bytes.data(), bytes.size());

    assert(bus.sizeBytes() == 8U);
    assert(bus.write8(0U, 0xA5U));
    std::uint8_t v8 = 0U;
    assert(bus.read8(0U, v8) && v8 == 0xA5U);
    assert(bus.write16(1U, 0xBEEFU));
    std::uint16_t v16 = 0U;
    assert(bus.read16(1U, v16) && v16 == 0xBEEFU);
    assert(bytes[1U] == 0xEFU && bytes[2U] == 0xBEU);
    assert(bus.write32(3U, 0x12345678U));
    std::uint32_t v32 = 0U;
    assert(bus.read32(3U, v32) && v32 == 0x12345678U);
    assert(bytes[3U] == 0x78U && bytes[6U] == 0x12U);
    assert(!bus.read16(7U, v16));
    assert(!bus.read32(5U, v32));
    assert(!bus.write32(6U, 0xFFFFFFFFU));
    assert(!bus.read8(8U, v8));
    assert(!bus.read32(std::numeric_limits<std::uint32_t>::max(), v32));

    InputState buttons;
    TouchInput touch;
    buttons.setButtons(0x81U);
    assert(touch.update(123U, 87U, true));
    const InputSnapshot snapshot = captureInputSnapshot(buttons, touch);
    const InputPort port(snapshot);
    constexpr std::uint32_t base = 0x1000U;
    ArmMemoryBus mapped(bytes.data(), bytes.size(), &port, base);

    assert(mapped.read32(base, v32) && v32 == 0x81U);
    assert(mapped.read32(base + 4U, v32) && v32 == (123U | (87U << 16U)));
    assert(mapped.read32(base + 8U, v32) && v32 == 1U);

    // Only the three aligned 32-bit registers are mapped. Nearby addresses
    // and other access widths must not alias an input register.
    assert(!mapped.read32(base + 1U, v32));
    assert(!mapped.read32(base + 2U, v32));
    assert(!mapped.read32(base + 3U, v32));
    assert(!mapped.read32(base + 12U, v32));
    assert(!mapped.read8(base, v8));
    assert(!mapped.read16(base, v16));
    assert(!mapped.write32(base, 0U));
    assert(!mapped.write32(base + 4U, 0U));
    assert(!mapped.write32(base + 8U, 0U));

    // Even when RAM overlaps the input window, partial accesses cannot
    // read or overwrite the backing RAM through the device registers.
    ArmMemoryBus overlapping(bytes.data(), bytes.size(), &port, 0U);
    const auto saved = bytes;
    assert(overlapping.read32(0U, v32) && v32 == 0x81U);
    assert(!overlapping.read8(0U, v8));
    assert(!overlapping.read16(1U, v16));
    assert(!overlapping.read32(1U, v32));
    assert(!overlapping.write8(0U, 0U));
    assert(!overlapping.write16(1U, 0U));
    assert(!overlapping.write32(1U, 0U));
    assert(!overlapping.canWrite32(1U));
    assert(bytes == saved);
    ArmMemoryBus boundary(bytes.data(), bytes.size(), &port, 4U);
    assert(boundary.read32(0U, v32));
    assert(!boundary.read32(2U, v32));
    assert(!boundary.write32(2U, 0U));
    assert(!boundary.write16(3U, 0U));
    assert(bytes == saved);

    // A small backing store at a nonzero guest address; no 128 MiB
    // allocation is required to test the address translation.
    std::array<std::uint8_t, 8U> bank{};
    constexpr std::uint32_t guestBase = 0x20000000U;
    ArmMemoryBus bankBus(bank.data(), bank.size(), nullptr, 0U, guestBase);
    assert(!bankBus.read8(guestBase - 1U, v8));
    assert(bankBus.write32(guestBase + 4U, 0x12345678U));
    assert(bankBus.read32(guestBase + 4U, v32) && v32 == 0x12345678U);
    assert(bank[4] == 0x78U && bank[7] == 0x12U);
    assert(!bankBus.write32(guestBase + 5U, 0U));
    assert(!bankBus.read8(guestBase + 8U, v8));
    assert(!bankBus.read32(0U, v32));
    ArmMemoryBus topBus(bank.data(), bank.size(), nullptr, 0U, 0xFFFFFFFCU);
    assert(topBus.write32(0xFFFFFFFCU, 0xAABBCCDDU));
    assert(!topBus.write32(0xFFFFFFFEU, 0U));
    assert(topBus.read32(0xFFFFFFFCU, v32) && v32 == 0xAABBCCDDU);

    // A device window at the top of the address space must not wrap to zero.
    ArmMemoryBus topDevice(bank.data(), bank.size(), &port, 0xFFFFFFFCU, 0U);
    assert(topDevice.read32(0xFFFFFFFCU, v32) && v32 == 0x81U);
    assert(!topDevice.read32(0xFFFFFFFEU, v32));
    assert(!topDevice.write32(0xFFFFFFFCU, 0U));
    assert(topDevice.write32(0U, 0x11223344U));
    assert(topDevice.read32(0U, v32) && v32 == 0x11223344U);


    // Instruction fetch permissions are independent from ordinary reads.
    std::array<std::uint8_t, 8U> execCode{}, nonExecData{};
    ArmMemoryBus executeBus(execCode.data(), execCode.size(), nullptr, 0U, 0x4000U, false, true);
    assert(executeBus.fetch32(0x4000U, v32));
    assert(executeBus.read32(0x4000U, v32));
    assert(!executeBus.write32(0x4000U, 1U));
    assert(executeBus.mapBank(nonExecData.data(), nonExecData.size(), 0x5000U, true, false));
    assert(executeBus.read16(0x5000U, v16));
    assert(!executeBus.fetch16(0x5000U, v16));
    assert(!executeBus.fetch32(0x5004U, v32));

    // Read-only banks permit reads but reject all write widths atomically.
    ArmMemoryBus readOnly(bank.data(), bank.size(), nullptr, 0U, guestBase, false);
    const auto beforeReadOnly = bank;
    assert(readOnly.read32(guestBase, v32) && v32 == 0x11223344U);
    assert(!readOnly.write8(guestBase, 0U));
    assert(!readOnly.write16(guestBase, 0U));
    assert(!readOnly.write32(guestBase, 0U));
    assert(!readOnly.canWrite32(guestBase));
    assert(bank == beforeReadOnly);

    // Two independent guest banks, with different write permissions.
    std::array<std::uint8_t, 8U> primary{}, secondary{};
    ArmMemoryBus multi(primary.data(), primary.size());
    assert(multi.mapBank(secondary.data(), secondary.size(), 0x2000U, false));
    assert(multi.write32(0U, 0x12345678U));
    assert(multi.read32(0x2000U, v32) && v32 == 0U);
    assert(!multi.write8(0x2000U, 1U));
    assert(!multi.write16(0x2000U, 1U));
    assert(!multi.write32(0x2000U, 1U));
    assert(!multi.canWrite32(0x2000U));
    assert(!multi.read32(0x1FFFU, v32));
    assert(!multi.mapBank(secondary.data(), secondary.size(), 0x3000U, true));

    // A three-region layout models separate code, read-only data and writable
    // data buffers without allocating a contiguous guest RAM image.
    std::array<std::uint8_t, 8U> codeRegion{}, roRegion{}, dataRegion{};
    ArmMemoryBus threeRegions(codeRegion.data(), codeRegion.size(), nullptr,
                              0U, 0x00100000U, false);
    assert(threeRegions.mapBank(roRegion.data(), roRegion.size(),
                                0x00101000U, false));
    assert(threeRegions.mapBank(dataRegion.data(), dataRegion.size(),
                                0x00102000U, true));
    assert(threeRegions.write32(0x00102000U, 0xA1B2C3D4U));
    assert(threeRegions.read32(0x00102000U, v32) && v32 == 0xA1B2C3D4U);
    assert(!threeRegions.write32(0x00100000U, 0U));
    assert(!threeRegions.write32(0x00101000U, 0U));
    // A fourth region is available for the optional process stack.
    assert(threeRegions.mapBank(bank.data(), bank.size(), 0x00103000U, true));
    assert(threeRegions.write32(0x00103000U, 0x12345678U));
    assert(threeRegions.read32(0x00103000U, v32) && v32 == 0x12345678U);
    std::array<std::uint8_t, 8U> excessRegion{};
    assert(!threeRegions.mapBank(excessRegion.data(), excessRegion.size(), 0x00104000U, true));
    assert(!threeRegions.read32(0x00104000U, v32));
    ArmMemoryBus invalid(primary.data(), primary.size(), &port, base);
    assert(!invalid.mapBank(secondary.data(), secondary.size(), 4U, true));
    assert(!invalid.mapBank(secondary.data(), secondary.size(), base, true));
    assert(!invalid.mapBank(secondary.data(), secondary.size(), 0xFFFFFFFCU, true));
    assert(invalid.mapBank(secondary.data(), secondary.size(), 8U, true));
    assert(invalid.write32(8U, 0xABCDEF01U));
    assert(invalid.read32(8U, v32) && v32 == 0xABCDEF01U);
    assert(!invalid.write32(6U, 0U)); // no cross-bank writes

    ArmMemoryBus nullBus(nullptr, 8U);
    assert(nullBus.sizeBytes() == 0U);
    assert(!nullBus.read8(0U, v8));
    assert(!nullBus.write8(0U, 1U));
    ArmMemoryBus emptyBus(bytes.data(), 0U);
    assert(!emptyBus.read8(0U, v8));
    assert(!emptyBus.write8(0U, 1U));

    // A secondary guest bank must not alias bytes already mapped by the
    // primary bank: otherwise a read-only view could be bypassed.
    std::array<std::uint8_t, 16U> aliasBacking{};
    ArmMemoryBus aliasGuard(aliasBacking.data(), 8U);
    assert(!aliasGuard.mapBank(aliasBacking.data() + 4U, 8U, 0x4000U, true));
    // Reject a host range whose end would wrap uintptr_t. The synthetic
    // pointer is never dereferenced because mapBank must reject it first.
    auto* nearHostLimit = reinterpret_cast<std::uint8_t*>(UINTPTR_MAX - 3U);
    assert(!aliasGuard.mapBank(nearHostLimit, 8U, 0x5000U, true));

    // The primary backing range must receive the same host-overflow guard.
    ArmMemoryBus invalidPrimary(nearHostLimit, 8U);
    assert(invalidPrimary.sizeBytes() == 0U);
    assert(!invalidPrimary.read8(0U, v8));
    assert(!invalidPrimary.write8(0U, 1U));

    // Adjacent, non-overlapping host storage remains a valid second bank.
    assert(aliasGuard.mapBank(aliasBacking.data() + 8U, 8U, 0x4000U, false));
    assert(aliasGuard.write32(0U, 0xCAFEBABEU));
    assert(aliasGuard.read32(0U, v32) && v32 == 0xCAFEBABEU);
    assert(aliasGuard.read32(0x4000U, v32) && v32 == 0U);
    assert(!aliasGuard.write32(0x4000U, 0xFFFFFFFFU));
    assert(aliasBacking[8U] == 0U);

    // A failed second mapping must not publish the first mapping.
    std::array<std::uint8_t, 8U> batchPrimary{}, batchA{}, batchB{};
    ArmMemoryBus batch(batchPrimary.data(), batchPrimary.size());
    std::array<ArmMemoryBus::BankMapping, 2U> mappings{{
        {batchA.data(), batchA.size(), 0x1000U, false},
        {batchB.data(), batchB.size(), 0x1004U, true}
    }};
    assert(!batch.mapBanksAtomically(mappings, 2U));
    assert(!batch.read8(0x1000U, v8));
    assert(!batch.read8(0x1004U, v8));
    assert(!batch.mapBanksAtomically(mappings, 3U));
    mappings[1].base = 0x2000U;
    assert(batch.mapBanksAtomically(mappings, 2U));
    assert(batch.read8(0x1000U, v8));
    assert(!batch.write8(0x1000U, 1U));
    assert(batch.write8(0x2000U, 42U));
    assert(batchB[0] == 42U);
    assert(!batch.mapBanksAtomically(mappings, 2U));
    assert(batch.read8(0x2000U, v8) && v8 == 42U);

    // A batch must not publish a valid first bank if the second aliases
    // its host backing, even when guest addresses do not overlap.
    std::array<std::uint8_t, 16U> atomicBacking{};
    ArmMemoryBus aliasBatch(nullptr, 0U);
    std::array<ArmMemoryBus::BankMapping, 2U> aliasMappings{{
        {atomicBacking.data(), 8U, 0x1000U, false},
        {atomicBacking.data() + 4U, 8U, 0x2000U, true}
    }};
    assert(aliasBatch.mapBanksAtomically(aliasMappings, 0U));
    assert(!aliasBatch.mapBanksAtomically(aliasMappings, 2U));
    assert(!aliasBatch.read8(0x1000U, v8));
    assert(!aliasBatch.read8(0x2000U, v8));
    aliasMappings[1].data = atomicBacking.data() + 8U;
    assert(aliasBatch.mapBanksAtomically(aliasMappings, 2U));
    assert(aliasBatch.read8(0x1000U, v8));
    assert(!aliasBatch.write8(0x1000U, 1U));
    assert(aliasBatch.write8(0x2000U, 7U));
    assert(atomicBacking[8U] == 7U);

    // ARM9 and ARM11 may use distinct bus views over the same shared RAM.
    // A write through one view must be visible through the other, while the
    // second CPU's read-only mapping must still reject writes.
    std::array<std::uint8_t, 16U> sharedRam{};
    constexpr std::uint32_t sharedBase = 0x08000000U;
    ArmMemoryBus arm9Shared(sharedRam.data(), sharedRam.size(), nullptr,
                            0U, sharedBase, true, true);
    ArmMemoryBus arm11Shared(sharedRam.data(), sharedRam.size(), nullptr,
                             0U, sharedBase, false, true);
    assert(arm9Shared.write32(sharedBase + 4U, 0x3D5A91C7U));
    assert(arm11Shared.read32(sharedBase + 4U, v32) && v32 == 0x3D5A91C7U);
    assert(!arm11Shared.write32(sharedBase + 4U, 0xFFFFFFFFU));
    assert(arm9Shared.read32(sharedBase + 4U, v32) && v32 == 0x3D5A91C7U);
    assert(sharedRam[4U] == 0xC7U && sharedRam[7U] == 0x3DU);

    std::cout << "ARM bounded memory bus tests passed\n";
    return 0;
}
