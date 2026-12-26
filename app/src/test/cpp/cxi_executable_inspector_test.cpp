#include "cxi_image_preparation.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>

using namespace cyber3ds;

static void putLe32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

int main() {
    // Synthetic, already-readable NCCH/CXI partition. This validates metadata
    // plumbing only; it is not a commercial game image or a decryption test.
    std::array<std::uint8_t, 0xA00U> bytes{};
    bytes[0x100] = 'N';
    bytes[0x101] = 'C';
    bytes[0x102] = 'C';
    bytes[0x103] = 'H';
    putLe32(bytes.data() + 0x104U, 5U);   // 0xA00-byte content
    putLe32(bytes.data() + 0x180U, 0x400U); // fixed ExHeader structures
    putLe32(bytes.data() + 0x1A0U, 3U);   // ExeFS starts at 0x600
    putLe32(bytes.data() + 0x1A4U, 2U);   // ExeFS size 0x400

    // ExeFS header at 0x600; .code payload follows its 0x200-byte header.
    std::memcpy(bytes.data() + 0x600U, ".code", 5U);
    putLe32(bytes.data() + 0x608U, 0U);
    putLe32(bytes.data() + 0x60CU, 4U);
    bytes[0x800U] = 0x11U;
    bytes[0x801U] = 0x22U;
    bytes[0x802U] = 0x33U;
    bytes[0x803U] = 0x44U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader partition(source, 0U, bytes.size());
    CxiExecutableViews views{};
    assert(inspectReadableCxiExecutable(partition, views) ==
           CxiExecutableStatus::kValid);
    assert(views.sections.hasExeFs);
    assert(views.code.valid());
    assert(views.code.sizeBytes() == 4U);
    std::array<std::uint8_t, 4U> code{};
    assert(views.code.read(0U, code.data(), code.size()));
    assert((code == std::array<std::uint8_t, 4U>{0x11U, 0x22U, 0x33U, 0x44U}));

    // Failed inspection must not overwrite a previously published result.
    const std::uint64_t preservedBase = views.code.baseOffset();
    BoundedReader truncated(source, 0U, 0x100U);
    assert(inspectReadableCxiExecutable(truncated, views) ==
           CxiExecutableStatus::kHeaderReadFailure);
    assert(views.code.valid());
    assert(views.code.baseOffset() == preservedBase);

    // End-to-end staging of a synthetic, already-readable executable.
    putLe32(bytes.data() + 0x210U, 0x00100000U);
    putLe32(bytes.data() + 0x214U, 1U);
    putLe32(bytes.data() + 0x218U, 4U);
    putLe32(bytes.data() + 0x21CU, 0x1000U);
    std::array<std::uint8_t, 4U> scratch{};
    std::array<std::uint8_t, 4U> destination{};
    CxiPreparationResult prepared{};
    assert(prepareReadableCxiImage(partition, scratch.data(), scratch.size(),
                                  destination.data(), destination.size(), prepared) ==
           CxiPreparationStatus::kPrepared);
    assert((destination == std::array<std::uint8_t, 4U>{0x11U, 0x22U, 0x33U, 0x44U}));
    const auto saved = destination;
    const auto savedAddress = prepared.plan.segments[0].virtualAddress;
    assert(prepareReadableCxiImage(truncated, scratch.data(), scratch.size(),
                                  destination.data(), destination.size(), prepared) ==
           CxiPreparationStatus::kInspectionFailed);
    assert(destination == saved && prepared.plan.segments[0].virtualAddress == savedAddress);
    assert(prepareReadableCxiImage(partition, scratch.data(), 1U,
                                  destination.data(), destination.size(), prepared) ==
           CxiPreparationStatus::kLoadingFailed);
    assert(destination == saved && prepared.plan.segments[0].virtualAddress == savedAddress);
    bytes[0x20DU] = 1U; // compressed code is not supported yet
    assert(prepareReadableCxiImage(partition, scratch.data(), scratch.size(),
                                  destination.data(), destination.size(), prepared) ==
           CxiPreparationStatus::kPlanningFailed);
    assert(destination == saved && prepared.plan.segments[0].virtualAddress == savedAddress);

    return 0;
}
