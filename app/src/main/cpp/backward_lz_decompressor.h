#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace cyber3ds {

enum class BackwardLzStatus : std::uint8_t {
    kDecompressed, kInvalidInput, kTruncated, kInvalidFooter,
    kSizeOverflow, kInsufficientOutput, kCorruptStream,
    kOverlappingBuffers
};

inline std::uint32_t readBackwardLzLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

// Returns the expanded size encoded in the final four bytes of a 3DS
// compressed ExeFS .code stream. No allocation is performed.
inline BackwardLzStatus backwardLzExpandedSize(
        const std::uint8_t* input, std::size_t inputSize,
        std::size_t& expandedSize) noexcept {
    if (input == nullptr) return BackwardLzStatus::kInvalidInput;
    if (inputSize < 8U) return BackwardLzStatus::kTruncated;
    const std::uint32_t extra = readBackwardLzLe32(input + inputSize - 4U);
    if (extra > std::numeric_limits<std::size_t>::max() - inputSize)
        return BackwardLzStatus::kSizeOverflow;
    expandedSize = inputSize + static_cast<std::size_t>(extra);
    return BackwardLzStatus::kDecompressed;
}

// Decodes the backward LZ stream used by compressed 3DS ExeFS .code files.
// The output may alias the input: the compressed bytes are first preserved at
// the start, then expanded from the end toward the beginning.
inline BackwardLzStatus decompressBackwardLz(
        const std::uint8_t* input, std::size_t inputSize,
        std::uint8_t* output, std::size_t outputCapacity,
        std::size_t& outputSize) noexcept {
    if (input == nullptr || output == nullptr)
        return BackwardLzStatus::kInvalidInput;
    if (inputSize < 8U) return BackwardLzStatus::kTruncated;

    const std::uint32_t extra = readBackwardLzLe32(input + inputSize - 4U);
    if (extra > std::numeric_limits<std::size_t>::max() - inputSize)
        return BackwardLzStatus::kSizeOverflow;
    const std::size_t expandedSize = inputSize + static_cast<std::size_t>(extra);
    if (expandedSize > outputCapacity)
        return BackwardLzStatus::kInsufficientOutput;

    // Exact in-place decoding is supported. Any partial overlap is rejected:
    // moving the compressed bytes could otherwise overwrite bytes that the
    // decoder still needs to read from the original input range.
    const std::uintptr_t inputAddress = reinterpret_cast<std::uintptr_t>(input);
    const std::uintptr_t outputAddress = reinterpret_cast<std::uintptr_t>(output);
    if (inputAddress != outputAddress) {
        const bool overlaps = outputAddress > inputAddress
            ? outputAddress - inputAddress < inputSize
            : inputAddress - outputAddress < expandedSize;
        if (overlaps) return BackwardLzStatus::kOverlappingBuffers;
    }

    const std::uint32_t bounds = readBackwardLzLe32(input + inputSize - 8U);
    const std::size_t top = static_cast<std::size_t>(bounds >> 24U);
    const std::size_t bottom = static_cast<std::size_t>(bounds & 0x00FFFFFFU);
    if (top < 8U || top > inputSize || bottom < top || bottom > inputSize)
        return BackwardLzStatus::kInvalidFooter;

    const std::size_t stop = inputSize - bottom;
    std::size_t index = inputSize - top;
    if (index < stop) return BackwardLzStatus::kInvalidFooter;

    if (output != input) std::memmove(output, input, inputSize);
    if (expandedSize > inputSize)
        std::memset(output + inputSize, 0, expandedSize - inputSize);

    std::size_t out = expandedSize;
    while (index > stop) {
        if (index == 0U) return BackwardLzStatus::kCorruptStream;
        const std::uint8_t control = input[--index];
        std::uint8_t flags = control;
        for (unsigned bit = 0U; bit < 8U && index > stop; ++bit, flags <<= 1U) {
            if (out == stop) return BackwardLzStatus::kCorruptStream;
            if ((flags & 0x80U) == 0U) {
                if (index <= stop || out <= stop)
                    return BackwardLzStatus::kCorruptStream;
                output[--out] = input[--index];
                continue;
            }

            if (index < stop + 2U || out - stop < 3U)
                return BackwardLzStatus::kCorruptStream;
            index -= 2U;
            const std::uint32_t pair =
                static_cast<std::uint32_t>(input[index]) |
                (static_cast<std::uint32_t>(input[index + 1U]) << 8U);
            const std::size_t count = static_cast<std::size_t>((pair >> 12U) + 3U);
            const std::size_t distance =
                static_cast<std::size_t>(pair & 0x0FFFU) + 2U;
            if (count > out - stop) return BackwardLzStatus::kCorruptStream;
            for (std::size_t n = 0U; n < count; ++n) {
                --out;
                if (distance > expandedSize - 1U - out)
                    return BackwardLzStatus::kCorruptStream;
                output[out] = output[out + distance];
            }
        }
    }
    if (out != stop) return BackwardLzStatus::kCorruptStream;
    outputSize = expandedSize;
    return BackwardLzStatus::kDecompressed;
}

} // namespace cyber3ds
