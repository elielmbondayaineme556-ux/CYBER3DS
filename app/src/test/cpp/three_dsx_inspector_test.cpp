#include "three_dsx_inspector.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

using namespace cyber3ds;

static void put16(std::vector<std::uint8_t>& b, std::size_t p, std::uint16_t v) {
    b[p] = static_cast<std::uint8_t>(v);
    b[p + 1U] = static_cast<std::uint8_t>(v >> 8U);
}
static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0; i < 4U; ++i) b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}
static std::vector<std::uint8_t> validFile() {
    std::vector<std::uint8_t> b(32U + 24U + 8U, 0U);
    b[0] = '3'; b[1] = 'D'; b[2] = 'S'; b[3] = 'X';
    put16(b, 4U, 32U); put16(b, 6U, 8U);
    put32(b, 16U, 4U); // code
    put32(b, 24U, 4U); // data, no BSS
    return b;
}

int main() {
    ThreeDsxInfo info{};
    assert(inspectThreeDsx(nullptr, 0U, info) == ThreeDsxStatus::kInvalidBuffer);
    std::array<std::uint8_t, 8> shortFile{};
    assert(inspectThreeDsx(shortFile.data(), shortFile.size(), info) ==
           ThreeDsxStatus::kTruncatedHeader);

    auto file = validFile();
    assert(inspectThreeDsx(file.data(), file.size(), info) == ThreeDsxStatus::kValid);
    assert(info.codeSize == 4U && info.dataSize == 4U);
    assert(info.segmentPayloadOffset == 56U);
    assert(info.relocationTablesOffset == 64U);
    assert(info.minimumFileSize == file.size());
    assert(info.totalRelocationEntries == 0U);

    auto headerOnly = validFile();
    headerOnly.resize(32U);
    assert(inspectThreeDsx(headerOnly.data(), headerOnly.size(), info) ==
           ThreeDsxStatus::kTruncatedRelocationHeaders);

    auto partialRelocationHeaders = validFile();
    partialRelocationHeaders.resize(32U + 23U);
    assert(inspectThreeDsx(partialRelocationHeaders.data(), partialRelocationHeaders.size(), info) ==
           ThreeDsxStatus::kTruncatedRelocationHeaders);

    auto badMagic = file; badMagic[0] = 'X';
    assert(inspectThreeDsx(badMagic.data(), badMagic.size(), info) == ThreeDsxStatus::kBadMagic);

    auto badHeader = file; put16(badHeader, 4U, 20U);
    assert(inspectThreeDsx(badHeader.data(), badHeader.size(), info) == ThreeDsxStatus::kInvalidHeaderSize);

    auto badReloc = file; put16(badReloc, 6U, 6U);
    assert(inspectThreeDsx(badReloc.data(), badReloc.size(), info) == ThreeDsxStatus::kInvalidRelocationHeaderSize);

    // BSS is allocated in memory and is not part of the file payload.
    auto largerBss = file; put32(largerBss, 24U, 9U); put32(largerBss, 28U, 5U);
    assert(inspectThreeDsx(largerBss.data(), largerBss.size(), info) ==
           ThreeDsxStatus::kValid);
    assert(info.dataSize == 4U && info.bssSize == 5U);
    auto invalidBss = file; put32(invalidBss, 28U, 5U);
    assert(inspectThreeDsx(invalidBss.data(), invalidBss.size(), info) == ThreeDsxStatus::kInvalidSegmentSizes);

    auto withReloc = file;
    put32(withReloc, 32U, 1U); // one relocation in code segment
    withReloc.push_back(0U); withReloc.push_back(0U);
    withReloc.push_back(0U); withReloc.push_back(0U);
    assert(inspectThreeDsx(withReloc.data(), withReloc.size(), info) == ThreeDsxStatus::kValid);
    assert(info.totalRelocationEntries == 1U);

    withReloc.pop_back();
    assert(inspectThreeDsx(withReloc.data(), withReloc.size(), info) ==
           ThreeDsxStatus::kTruncatedRelocations);

    auto badExtended = validFile();
    badExtended.resize(44U + 24U + 8U, 0U);
    put16(badExtended, 4U, 44U);
    put32(badExtended, 32U, 1000U); // SMDH offset outside file
    put32(badExtended, 36U, 10U);
    assert(inspectThreeDsx(badExtended.data(), badExtended.size(), info) ==
           ThreeDsxStatus::kInvalidExtendedHeader);

    auto metadataBeforePayload = validFile();
    metadataBeforePayload.resize(44U + 24U + 8U, 0U);
    put16(metadataBeforePayload, 4U, 44U);
    put32(metadataBeforePayload, 32U, 60U);
    put32(metadataBeforePayload, 36U, 4U);
    assert(inspectThreeDsx(metadataBeforePayload.data(), metadataBeforePayload.size(), info) ==
           ThreeDsxStatus::kInvalidExtendedHeader);

    auto validExtended = validFile();
    validExtended.resize(44U + 24U + 8U + 8U, 0U);
    put16(validExtended, 4U, 44U);
    put32(validExtended, 32U, 76U);
    put32(validExtended, 36U, 4U);
    put32(validExtended, 40U, 80U);
    assert(inspectThreeDsx(validExtended.data(), validExtended.size(), info) ==
           ThreeDsxStatus::kValid);
    assert(info.minimumFileSize == 76U);

    auto overlappingMetadata = validExtended;
    put32(overlappingMetadata, 40U, 78U);
    assert(inspectThreeDsx(overlappingMetadata.data(), overlappingMetadata.size(), info) ==
           ThreeDsxStatus::kInvalidExtendedHeader);

    // Synthetic container with the same segment sizes as a real-world 3DSX.
    // No guest code or external assets are included.
    std::vector<std::uint8_t> large(4528596U + 14016U, 0U);
    large[0] = '3'; large[1] = 'D'; large[2] = 'S'; large[3] = 'X';
    put16(large, 4U, 44U); put16(large, 6U, 8U);
    put32(large, 16U, 2795468U); put32(large, 20U, 1659628U);
    put32(large, 24U, 2876528U); put32(large, 28U, 2864628U);
    put32(large, 32U, 4528596U); put32(large, 36U, 14016U);
    put32(large, 40U, 4542612U); // end of file, no RomFS payload required by inspector
    const std::uint32_t counts[] = {8446U, 45U, 5896U, 961U, 35U, 0U};
    for (unsigned i = 0U; i < 6U; ++i) put32(large, 44U + i * 4U, counts[i]);
    assert(inspectThreeDsx(large.data(), large.size(), info) == ThreeDsxStatus::kValid);
    assert(info.dataSize == 11900U && info.bssSize == 2864628U);
    assert(info.minimumFileSize == 4528596U);

    return 0;
}
