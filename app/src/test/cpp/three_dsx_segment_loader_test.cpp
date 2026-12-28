#include "three_dsx_segment_loader.h"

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
    for (unsigned i = 0; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

static std::vector<std::uint8_t> makeFile() {
    // Header + three relocation headers + code + rodata + initialized data.
    std::vector<std::uint8_t> b(32U + 24U + 4U + 3U + 3U, 0U);
    b[0] = '3'; b[1] = 'D'; b[2] = 'S'; b[3] = 'X';
    put16(b, 4U, 32U);
    put16(b, 6U, 8U);
    put32(b, 16U, 4U); // code
    put32(b, 20U, 3U); // rodata
    put32(b, 24U, 5U); // initialized data plus BSS
    put32(b, 28U, 2U); // BSS tail
    const std::size_t payload = 56U;
    b[payload + 0U] = 0x11U; b[payload + 1U] = 0x12U;
    b[payload + 2U] = 0x13U; b[payload + 3U] = 0x14U;
    b[payload + 4U] = 0x21U; b[payload + 5U] = 0x22U;
    b[payload + 6U] = 0x23U;
    b[payload + 7U] = 0x31U; b[payload + 8U] = 0x32U;
    b[payload + 9U] = 0x33U;
    return b;
}

int main() {
    const auto file = makeFile();
    std::array<std::uint8_t, 4> code{};
    std::array<std::uint8_t, 3> rodata{};
    std::array<std::uint8_t, 5> data{};
    ThreeDsxInfo info{};
    ThreeDsxSegmentBuffers buffers{
        code.data(), code.size(), rodata.data(), rodata.size(), data.data(), data.size()
    };

    assert(loadThreeDsxSegments(file.data(), file.size(), buffers, &info) ==
           ThreeDsxLoadStatus::kLoaded);
    assert((code == std::array<std::uint8_t, 4>{0x11U, 0x12U, 0x13U, 0x14U}));
    assert((rodata == std::array<std::uint8_t, 3>{0x21U, 0x22U, 0x23U}));
    assert(data[0] == 0x31U && data[1] == 0x32U && data[2] == 0x33U);
    assert(data[3] == 0U && data[4] == 0U);
    assert(info.codeSize == 4U && info.readOnlySize == 3U && info.bssSize == 2U);

    std::array<std::uint8_t, 4> untouchedCode{};
    std::array<std::uint8_t, 3> untouchedRo{};
    std::array<std::uint8_t, 5> untouchedData{};
    untouchedCode.fill(0xA5U);
    untouchedRo.fill(0xA5U);
    untouchedData.fill(0xA5U);
    ThreeDsxSegmentBuffers tooSmall{
        untouchedCode.data(), untouchedCode.size() - 1U,
        untouchedRo.data(), untouchedRo.size(),
        untouchedData.data(), untouchedData.size()
    };
    assert(loadThreeDsxSegments(file.data(), file.size(), tooSmall) ==
           ThreeDsxLoadStatus::kInsufficientCapacity);
    assert(untouchedCode[0] == 0xA5U && untouchedRo[0] == 0xA5U &&
           untouchedData[0] == 0xA5U);

    ThreeDsxSegmentBuffers missingBssCapacity{
        code.data(), code.size(), rodata.data(), rodata.size(), data.data(), 4U
    };
    const auto dataBeforeShortBss = data;
    assert(loadThreeDsxSegments(file.data(), file.size(), missingBssCapacity) ==
           ThreeDsxLoadStatus::kInsufficientCapacity);
    assert(data == dataBeforeShortBss);

    ThreeDsxSegmentBuffers missingOutput{
        nullptr, 0U, rodata.data(), rodata.size(), data.data(), data.size()
    };
    assert(loadThreeDsxSegments(file.data(), file.size(), missingOutput) ==
           ThreeDsxLoadStatus::kInvalidOutputBuffer);

    assert(loadThreeDsxSegments(file.data(), file.size() - 1U, buffers) ==
           ThreeDsxLoadStatus::kInvalidFile);
    assert(loadThreeDsxSegments(nullptr, 0U, buffers) ==
           ThreeDsxLoadStatus::kInvalidFile);

    // Reject aliased outputs before modifying any destination.
    std::array<std::uint8_t, 12> shared{};
    shared.fill(0xA5U);
    const auto sharedBefore = shared;
    ThreeDsxSegmentBuffers overlapping{
        shared.data(), 4U, shared.data() + 3U, 3U,
        shared.data() + 6U, 5U
    };
    assert(loadThreeDsxSegments(file.data(), file.size(), overlapping) ==
           ThreeDsxLoadStatus::kInvalidOutputBuffer);
    assert(shared == sharedBefore);

    // The input must not alias a destination either.
    auto aliasedFile = makeFile();
    const auto fileBefore = aliasedFile;
    ThreeDsxSegmentBuffers sourceAlias{
        aliasedFile.data() + 56U, 4U, rodata.data(), rodata.size(),
        data.data(), data.size()
    };
    const auto roBefore = rodata;
    const auto dataBefore = data;
    assert(loadThreeDsxSegments(aliasedFile.data(), aliasedFile.size(), sourceAlias) ==
           ThreeDsxLoadStatus::kInvalidOutputBuffer);
    assert(aliasedFile == fileBefore && rodata == roBefore && data == dataBefore);

    // Adjacent, non-overlapping destinations are valid.
    std::array<std::uint8_t, 12> adjacent{};
    adjacent.fill(0xA5U);
    ThreeDsxSegmentBuffers adjacentBuffers{
        adjacent.data(), 4U, adjacent.data() + 4U, 3U,
        adjacent.data() + 7U, 5U
    };
    assert(loadThreeDsxSegments(file.data(), file.size(), adjacentBuffers) ==
           ThreeDsxLoadStatus::kLoaded);
    assert(adjacent[0] == 0x11U && adjacent[3] == 0x14U);
    assert(adjacent[4] == 0x21U && adjacent[6] == 0x23U);
    assert(adjacent[7] == 0x31U && adjacent[9] == 0x33U);
    assert(adjacent[10] == 0U && adjacent[11] == 0U);
    return 0;
}
