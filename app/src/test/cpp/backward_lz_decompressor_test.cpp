#include "backward_lz_decompressor.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

static void putLe32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

int main() {
    // Three literals seed a repeated-byte back-reference stream. The 8-byte
    // footer declares 71 extra bytes, producing 93 bytes in total.
    std::array<std::uint8_t, 22U> compressed{};
    compressed[13] = 0x1FU; // 3 literals followed by 5 references
    compressed[12] = 'A';
    compressed[11] = 'A';
    compressed[10] = 'A';
    for (std::size_t p : {8U, 6U, 4U, 2U, 0U}) {
        compressed[p] = 0x00U;
        compressed[p + 1U] = 0xF0U; // length 18, distance 2
    }
    putLe32(compressed.data() + 14U, 0x08000016U);
    putLe32(compressed.data() + 18U, 71U);

    std::size_t expanded = 0U;
    assert(backwardLzExpandedSize(compressed.data(), compressed.size(), expanded) ==
           BackwardLzStatus::kDecompressed);
    assert(expanded == 93U);

    std::array<std::uint8_t, 93U> output{};
    std::size_t actual = 0U;
    assert(decompressBackwardLz(compressed.data(), compressed.size(),
                                output.data(), output.size(), actual) ==
           BackwardLzStatus::kDecompressed);
    assert(actual == output.size());
    for (const auto value : output) assert(value == 'A');

    // In-place decoding is supported for bounded scratch buffers.
    auto inPlace = compressed;
    std::array<std::uint8_t, 93U> inPlaceBuffer{};
    for (std::size_t i = 0U; i < inPlace.size(); ++i)
        inPlaceBuffer[i] = inPlace[i];
    assert(decompressBackwardLz(inPlaceBuffer.data(), compressed.size(),
                                inPlaceBuffer.data(), inPlaceBuffer.size(), actual) ==
           BackwardLzStatus::kDecompressed);
    for (const auto value : inPlaceBuffer) assert(value == 'A');

    // Partial overlap in either direction is rejected before any writes.
    std::array<std::uint8_t, 128U> overlapForward{};
    for (std::size_t i = 0U; i < compressed.size(); ++i)
        overlapForward[i] = compressed[i];
    const auto overlapForwardBefore = overlapForward;
    actual = 55U;
    assert(decompressBackwardLz(overlapForward.data(), compressed.size(),
                                overlapForward.data() + 8U, 120U, actual) ==
           BackwardLzStatus::kOverlappingBuffers);
    assert(actual == 55U);
    assert(overlapForward == overlapForwardBefore);

    std::array<std::uint8_t, 128U> overlapBackward{};
    for (std::size_t i = 0U; i < compressed.size(); ++i)
        overlapBackward[i + 8U] = compressed[i];
    const auto overlapBackwardBefore = overlapBackward;
    actual = 66U;
    assert(decompressBackwardLz(overlapBackward.data() + 8U, compressed.size(),
                                overlapBackward.data(), 120U, actual) ==
           BackwardLzStatus::kOverlappingBuffers);
    assert(actual == 66U);
    assert(overlapBackward == overlapBackwardBefore);

    std::array<std::uint8_t, 92U> tooSmall{};
    actual = 77U;
    assert(decompressBackwardLz(compressed.data(), compressed.size(),
                                tooSmall.data(), tooSmall.size(), actual) ==
           BackwardLzStatus::kInsufficientOutput);
    assert(actual == 77U);

    auto malformed = compressed;
    putLe32(malformed.data() + 14U, 0x080000FFU);
    assert(decompressBackwardLz(malformed.data(), malformed.size(),
                                output.data(), output.size(), actual) ==
           BackwardLzStatus::kInvalidFooter);

    assert(backwardLzExpandedSize(nullptr, 0U, expanded) ==
           BackwardLzStatus::kInvalidInput);
    assert(backwardLzExpandedSize(compressed.data(), 7U, expanded) ==
           BackwardLzStatus::kTruncated);
    return 0;
}
