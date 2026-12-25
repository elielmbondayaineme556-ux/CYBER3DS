#include "cia_inspector.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

using namespace cyber3ds;

static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}
static void put64(std::vector<std::uint8_t>& b, std::size_t p, std::uint64_t v) {
    for (unsigned i = 0; i < 8U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

int main() {
    CiaInfo info{};
    assert(inspectCia(nullptr, 0U, info) == CiaStatus::kInvalidBuffer);
    std::vector<std::uint8_t> shortFile(0x100U, 0U);
    assert(inspectCia(shortFile.data(), shortFile.size(), info) ==
           CiaStatus::kTruncatedHeader);

    // CIA section boundaries are aligned to 0x40-byte boundaries.
    // The fixed header (including the content index) occupies 0x2020 bytes.
    std::vector<std::uint8_t> cia(0x2141U, 0U);
    put32(cia, 0U, 0x2020U);
    put32(cia, 8U, 1U);
    put32(cia, 0xCU, 1U);
    put32(cia, 0x10U, 1U);
    put32(cia, 0x14U, 1U);
    put64(cia, 0x18U, 1U);
    cia[0x20U] = 1U;
    assert(inspectCia(cia.data(), cia.size(), info) == CiaStatus::kValid);
    assert(info.presentContentCount == 1U);
    assert(info.certificateOffsetBytes == 0x2040U);
    assert(info.ticketOffsetBytes == 0x2080U);
    assert(info.tmdOffsetBytes == 0x20C0U);
    assert(info.contentOffsetBytes == 0x2100U);
    assert(info.metaOffsetBytes == 0x2140U);
    assert(info.minimumFileSizeBytes == 0x2141U);

    auto missingIndex = cia;
    missingIndex[0x20U] = 0U;
    assert(inspectCia(missingIndex.data(), missingIndex.size(), info) ==
           CiaStatus::kInvalidContentIndex);

    auto truncated = cia;
    truncated.resize(0x2140U);
    assert(inspectCia(truncated.data(), truncated.size(), info) ==
           CiaStatus::kTruncatedSection);

    auto invalidHeader = cia;
    put32(invalidHeader, 0U, 0x1000U);
    assert(inspectCia(invalidHeader.data(), invalidHeader.size(), info) ==
           CiaStatus::kInvalidHeaderSize);

    auto overflow = cia;
    put32(overflow, 8U, std::numeric_limits<std::uint32_t>::max());
    put32(overflow, 0xCU, std::numeric_limits<std::uint32_t>::max());
    put32(overflow, 0x10U, std::numeric_limits<std::uint32_t>::max());
    put64(overflow, 0x18U, std::numeric_limits<std::uint64_t>::max());
    assert(inspectCia(overflow.data(), overflow.size(), info) ==
           CiaStatus::kSizeOverflow);
    return 0;
}
